// glgrib-bufr2nc : convert BUFR observations into a CF netCDF file (featureType point),
// readable by glgrib --geopoints
//
// Every message is decoded with ecCodes ; the values of a preset (a set of keys chosen
// for a type of observations) or of keys given on the command line are written as
// variables of one dimension obs (one entry per observation : a subset, a level of a
// sounding) and possibly channel (radiances), with time, lat, lon, a vertical coordinate
// and a station identifier.
//
// Messages are decoded in parallel by processes (-j, default : one per core), which scale
// with any ecCodes, and/or OpenMP threads (-t) : threads need an ecCodes built with thread
// support, and only scale without the global locks removed by ecmwf/eccodes#811.

#include <eccodes.h>
#include <netcdf.h>
#include <omp.h>

#include <fcntl.h>
#include <getopt.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{

const char * POD = R"POD(
=encoding utf8

=head1 NAME

glgrib-bufr2nc - convert BUFR observations into a CF netCDF file for glgrib

=head1 SYNOPSIS

  glgrib-bufr2nc [options] -o OUT.nc IN.bufr [IN.bufr ...]

  glgrib-bufr2nc -o synop.nc synop.bufr
  glgrib-bufr2nc -p temp -o temp.nc temp.bufr
  glgrib-bufr2nc -p point -K -k airTemperature -k '#2#windSpeed' -o t.nc synop.bufr
  glgrib-bufr2nc --list-keys synop.bufr
  glgrib-bufr2nc -D mf-definitions -o airep.nc airep.bufr
  glgrib-bufr2nc -D mf-definitions -a flagDeQualiteSurParametre -o temp.nc temp.bufr
  glgrib --geopoints[0].on --geopoints[0].path synop.nc --geopoints[0].lon lon
         --geopoints[0].lat lat --geopoints[0].val airTemperature

=head1 DESCRIPTION

Decodes every BUFR message of the input files with ecCodes and writes the observations
into a netCDF-4 file that follows the CF conventions for discrete sampling geometries,
with the attribute C<featureType> set to C<point>: every observation (a subset of a message, or a level of
a sounding) is an entry of the dimension C<obs>, with the coordinates

=over 4

=item C<time> : seconds since 1970-01-01 00:00:00 UTC

=item C<lat>, C<lon> : degrees

=item C<z> : vertical coordinate, when the preset has one (pressure of the levels of
a sounding or of an AMV, flight level of an aircraft, height of a GPS radio occultation,
depth or water pressure of an ocean profile)

=item C<station> : station identifier (WMO block and station numbers, ship or buoy
identifier, aircraft registration, station name), when the preset has one

=back

and one variable per key, named after the ecCodes key, with its units (from the BUFR
tables) and its CF standard name when there is one. Radiances have a second dimension,
C<channel>, with the channel numbers in the variable C<channel>. Missing values are
C<_FillValue>. Observations without position, or without any value, are not written.

The keys come from a I<preset>, chosen from the first message (the first preset of its
data category whose required keys it has), or with B<-p>; messages of another data
category, or without the required keys of the preset, are skipped. B<-k> adds keys,
B<-K> keeps only the keys given with B<-k>.

=head1 PRESETS

=over 4

=item B<surface> (data categories 0, 1 and 31): SYNOP, ships, buoys. Temperature, dew
point and wind are also read under their older keys (C<airTemperatureAt2M>,
C<dewpointTemperatureAt2M>, C<windDirectionAt10M>, C<windSpeedAt10M>, of the WMO tables
used by Météo-France SYNOP and SHIP messages) when the newer ones are absent; they are
written under the newer names. B<--list-presets> shows these alternatives as C<key|older>.

=item B<ocean> (data category 31, messages with C<depthBelowWaterSurface> or
C<waterPressure>): ocean profiles (TESAC, BATHY, Argo floats), one observation per depth.
C<z> is the depth, or the water pressure (Argo), with C<positive = "down">. There are at
most as many levels as values of C<oceanographicWaterTemperature>: in Argo messages, the
pressures of the biogeochemical profiles that follow are not levels of the temperature and
salinity.

=item B<waves> (data category 31, messages with a wave height): wave observations
(WAVEOB). C<significantWaveHeightNote1>, C<spectralPeakPeriod> and
C<directionOfDominantWaveNote2> of the WMO tables used by Météo-France are read as
C<significantWaveHeight>, C<spectralPeakWavePeriod> and
C<directionFromWhichDominantWavesAreComing>.

=item B<gnss> (data category 0, subcategory 14): ground-based GNSS

=item B<temp> (data category 2): soundings, one observation per level

=item B<aircraft> (data category 4): AIREP, AMDAR, ACARS

=item B<amv> (data category 5): atmospheric motion vectors

=item B<scatterometer> (data category 12): ASCAT, scatterometer winds

=item B<gpsro> (data category 3, subcategory 50): GPS radio occultations,
refractivity at each height

=item B<radiance> (data categories 3 and 21): brightness temperatures, one
variable with a channel dimension. The channel numbers are C<channelNumber>, or, in
ATOVS messages, C<tovsOrAtovsOrAvhrrInstrumentationChannelNumber> (code table
0 02 150), converted to the channel numbers of the instrument (AMSU-A 1 to 15, MHS 1 to 5,
...); the attribute C<comment> of C<channel> names the instrument. IASI messages have no
brightness temperatures but scaled radiances (C<scaledIasiRadiance>, C<scaledRadiance>
from master table version 31): the radiance of a channel is its scaled radiance times
10^-I<f>, I<f> being the C<channelScaleFactor> of the band (C<startChannel>, C<endChannel>)
of the channel, and the brightness temperature is computed from it with the Planck
function, at the wavenumber 645 + 0.25 (I<channel> - 1) cm-1. The channels are those of
the first message; messages with other channels are skipped.

=item B<point>: no keys (use B<-k>), any data category

=back

B<--list-presets> prints the keys of every preset.

=head1 OPTIONS

=over 4

=item B<-o>, B<--output> I<FILE>

Output netCDF file (required).

=item B<-p>, B<--preset> I<NAME>

Preset; by default, the preset of the data category of the first message.

=item B<-k>, B<--key> I<[NAME=]KEY>

Add a variable: the ecCodes key I<KEY>, possibly with a rank (C<#2#windSpeed>: the
second occurrence in each subset), written as I<NAME> (default: the key without rank).
For the B<temp> and B<gpsro> presets, the key is read at each level; for B<radiance>,
at each channel when it has one value per channel.

=item B<-K>, B<--keys-only>

Write only the keys given with B<-k>.

=item B<-a>, B<--attribute> I<ATTR>

For every variable I<X>, also write the attribute I<ATTR> of its key (the ecCodes key
C<X-E<gt>ATTR>) as the variable I<X>C<_>I<ATTR>, with the same dimensions; I<X> names it in
its attribute C<ancillary_variables> (CF). May be repeated. Attributes are the quality
information that follows the values in a message (operator 2 22 000 and a data present
bitmap): C<-a percentConfidence> gives the confidence of AMVs (C<-a
percentConfidence-E<gt>percentConfidence> the next quality block), and, for Météo-France
messages, C<-a flagDeQualiteSurParametre> the quality flag of every value (code table
0 33 192). The variable has the units of the attribute, and for code and flag tables the
attribute C<comment> names the table; the meanings of the values are not written. In
uncompressed messages with several subsets, ecCodes attaches all the attributes to the
first subset: the attributes of the other subsets are missing.

=item B<-c>, B<--category> I<N>

Only decode messages of data category I<N> (may be repeated).

=item B<-j>, B<--processes> I<N>

Number of processes (default: the number of cores): the messages are split into I<N>
slices, decoded by I<N> processes, each with B<-t> threads. Processes decode faster
with any ecCodes.

=item B<-t>, B<--threads> I<N>

Number of OpenMP threads in each process (default 1). Threads need an ecCodes built
with thread support (ENABLE_ECCODES_THREADS or ENABLE_ECCODES_OMP_THREADS): if ecCodes
reports that it has none, one thread is used. They only decode faster with an ecCodes
that includes ecmwf/eccodes#811 (otherwise, locks serialise them).

=item B<--list-presets>

Print the presets and their keys.

=item B<--list-keys>

Print the keys of the first message (of the categories given with B<-c>), with
their number of occurrences in a subset and their units, and exit.

=item B<-D>, B<--definitions> I<DIR>

Look for ecCodes definitions in I<DIR> first, then in the ecCodes definitions path
(C<ECCODES_DEFINITION_PATH> or the default). May be repeated. This is how local tables
are given: see L</LOCAL TABLES>.

=item B<-v>, B<--verbose>

Print the errors of ecCodes (messages that cannot be decoded, for instance
because local tables are missing).

=item B<-h>, B<--help>

Print this help.

=back

=head1 LOCAL TABLES

Messages that use the local descriptors of a centre (elements or sequences of class 48 and
above, or of number 192 and above) can only be decoded with the local tables of that
centre. They are counted as "not decoded" (B<-v> prints why). ecCodes ships the local
tables of a few centres only; the others must be given with B<-D>, as a directory of
ecCodes definitions:

  DIR/bufr/tables/0/local/LOCAL_VERSION/CENTRE/SUBCENTRE/element.table
  DIR/bufr/tables/0/local/LOCAL_VERSION/CENTRE/SUBCENTRE/sequence.def

B<glgrib-bufrdc2eccodes> writes such a directory from the BUFRDC text tables of a centre
(the format of the tables of programs built with BUFRDC), for instance those of
Météo-France:

  glgrib-bufrdc2eccodes -i .../bufrtables -c 85 -o mf-definitions
  glgrib-bufr2nc -D mf-definitions -o airep.nc airep.bufr

=head1 SEE ALSO

L<glgrib(1)>, L<glgrib-bufrdc2eccodes(1)>, the CF conventions, chapter 9 (discrete sampling geometries).

=cut
)POD";

const float FILL = NC_FILL_FLOAT;

std::string history;
bool verbose = false;

void fatal (const std::string & message)
{
  fprintf (stderr, "glgrib-bufr2nc: %s\n", message.c_str ());
  exit (1);
}

// Keys separated by commas

std::vector<std::string> splitKeys (const std::string & keys)
{
  std::vector<std::string> v;
  size_t a = 0;
  while (a < keys.size ())
    {
      size_t b = keys.find (',', a);
      if (b == std::string::npos)
        b = keys.size ();
      if (b > a)
        v.push_back (keys.substr (a, b - a));
      a = b + 1;
    }
  return v;
}

// ATOVS channels (code table 0 02 150) ; IASI scaled radiances (0 14 046, its name before and after master 41)
const char * TOVS_CHANNEL = "tovsOrAtovsOrAvhrrInstrumentationChannelNumber";
const char * IASI_RADIANCE = "scaledIasiRadiance,scaledRadiance";

// Presets

enum class Geometry
{
  POINT,     // one observation per subset
  LEVELS,    // one observation per level (soundings)
  CHANNELS   // one observation per subset, some variables per channel
};

struct VarDef
{
  std::string name;   // netCDF name
  std::string key;    // ecCodes key without rank
  int offset;         // first occurrence (0-based) in a subset
  int stride;         // LEVELS : every stride-th occurrence
  bool perChannel;    // CHANNELS : one value per channel
  std::vector<std::string> alternatives;  // other keys of the same quantity, used when key is absent
  std::string attribute;  // -a : the attribute of the key (KEY->attribute), not the key
  int parent;             // -a : index of the variable of the key (-1 : none)
};

VarDef var (const std::string & key, int rank = 1, int stride = 1)
{
  return VarDef {key, key, rank - 1, stride, false, {}, "", -1};
}

// A key, or when it is absent the first present of other keys (older names of the WMO tables)
VarDef var (const std::string & key, const std::vector<std::string> & alternatives)
{
  return VarDef {key, key, 0, 1, false, alternatives, "", -1};
}

VarDef channelVar (const std::string & key)
{
  return VarDef {key, key, 0, 1, true, {}, "", -1};
}

struct Preset
{
  std::string name;
  std::string description;
  Geometry geometry;
  std::vector<long> categories;  // dataCategory ; empty : any
  long subcategory;              // internationalDataSubCategory ; -1 : any
  bool station;                  // write the station identifier
  std::vector<VarDef> vertical;  // z : candidates, the first present is used
  std::string latDisplacement, lonDisplacement, timeOffset;  // LEVELS
  std::string levelKey;          // LEVELS : at most as many levels as occurrences of this key, when present
  std::string channel;           // CHANNELS : channel numbers, keys separated by commas (the first present)
  std::string required;          // messages without any of these keys (separated by commas) are skipped
  std::vector<VarDef> vars;
};

std::vector<Preset> presets ()
{
  std::vector<Preset> p;

  // gnss before surface : same data category
  p.push_back (Preset {"gnss", "ground-based GNSS (zenith delays, water vapour)",
               Geometry::POINT, {0}, 14, true, {}, "", "", "", "", "", "",
               {var ("precipitableWater"), var ("componentOfZenithPathDelayDueToWaterVapour"),
                var ("airTemperature"), var ("nonCoordinatePressure"), var ("relativeHumidity")}});

  // ocean and waves before surface : same data category 31
  p.push_back (Preset {"ocean", "ocean profiles (TESAC, BATHY, Argo floats), one observation per depth",
               Geometry::LEVELS, {31}, -1, true, {var ("depthBelowWaterSurface"), var ("waterPressure")},
               "", "", "", "oceanographicWaterTemperature", "", "depthBelowWaterSurface,waterPressure",
               {var ("oceanographicWaterTemperature"), var ("salinity"), var ("totalWaterDepth")}});

  p.push_back (Preset {"waves", "wave observations (WAVEOB)",
               Geometry::POINT, {31}, -1, true, {}, "", "", "", "", "",
               "significantWaveHeight,significantWaveHeightNote1,maximumWaveHeight",
               {var ("significantWaveHeight", {"significantWaveHeightNote1"}), var ("maximumWaveHeight"),
                var ("averageWavePeriod"), var ("spectralPeakWavePeriod", {"spectralPeakPeriod"}),
                var ("directionFromWhichDominantWavesAreComing", {"directionOfDominantWaveNote2"}),
                var ("totalWaterDepth")}});

  p.push_back (Preset {"surface", "SYNOP, ships, buoys",
               Geometry::POINT, {0, 1, 31}, -1, true, {}, "", "", "", "", "", "",
               {var ("airTemperature", {"airTemperatureAt2M"}),
                var ("dewpointTemperature", {"dewpointTemperatureAt2M"}), var ("relativeHumidity"),
                var ("pressureReducedToMeanSeaLevel"), var ("nonCoordinatePressure"),
                var ("windDirection", {"windDirectionAt10M"}), var ("windSpeed", {"windSpeedAt10M"}),
                var ("maximumWindGustSpeed"),
                var ("horizontalVisibility"), var ("cloudCoverTotal"), var ("totalSnowDepth"),
                var ("presentWeather"), var ("3HourPressureChange"), var ("characteristicOfPressureTendency"),
                var ("seaSurfaceTemperature"), var ("oceanographicWaterTemperature"),
                var ("significantWaveHeight"), var ("heightOfStationGroundAboveMeanSeaLevel")}});

  p.push_back (Preset {"temp", "soundings, one observation per level",
               Geometry::LEVELS, {2}, -1, true, {var ("pressure"), var ("height")},
               "latitudeDisplacement", "longitudeDisplacement", "timePeriod", "", "", "",
               {var ("airTemperature"), var ("dewpointTemperature"), var ("windDirection"),
                var ("windSpeed"), var ("nonCoordinateGeopotentialHeight")}});

  p.push_back (Preset {"aircraft", "AIREP, AMDAR, ACARS",
               Geometry::POINT, {4}, -1, true, {var ("flightLevel"), var ("height")}, "", "", "", "", "", "",
               {var ("airTemperature"), var ("windDirection"), var ("windSpeed"),
                var ("nonCoordinatePressure"), var ("mixingRatio"), var ("relativeHumidity"),
                var ("degreeOfTurbulence")}});

  p.push_back (Preset {"amv", "atmospheric motion vectors",
               Geometry::POINT, {5}, -1, false, {var ("pressure")}, "", "", "", "", "", "",
               {var ("windDirection"), var ("windSpeed"), var ("airTemperature"),
                var ("satelliteIdentifier"), var ("satelliteZenithAngle")}});

  p.push_back (Preset {"scatterometer", "scatterometers (ASCAT ...)",
               Geometry::POINT, {12}, -1, false, {}, "", "", "", "", "", "",
               {var ("windSpeedAt10M"), var ("windDirectionAt10M"),
                var ("modelWindSpeedAt10M"), var ("modelWindDirectionAt10M"),
                var ("surfaceSoilMoisture"), var ("backscatter"), var ("satelliteIdentifier")}});

  p.push_back (Preset {"gpsro", "GPS radio occultations, refractivity at each height",
               Geometry::LEVELS, {3}, 50, false, {var ("height")}, "", "", "", "", "", "atmosphericRefractivity",
               {var ("atmosphericRefractivity", 1, 2), var ("satelliteIdentifier")}});

  p.push_back (Preset {"radiance", "brightness temperatures (microwave, infrared)",
               Geometry::CHANNELS, {3, 21}, -1, false, {}, "", "", "", "",
               "channelNumber," + std::string (TOVS_CHANNEL), "brightnessTemperature," + std::string (IASI_RADIANCE),
               {channelVar ("brightnessTemperature"), var ("satelliteIdentifier"),
                var ("satelliteZenithAngle"), var ("solarZenithAngle"), var ("fieldOfViewNumber")}});

  p.push_back (Preset {"point", "no keys (use -k), any data category",
               Geometry::POINT, {}, -1, true, {}, "", "", "", "", "", "", {}});

  return p;
}

// CF standard names and units of the keys of the presets

struct KeyInfo
{
  const char * standardName;
  const char * units;
};

const KeyInfo * keyInfo (const std::string & key)
{
  static const std::map<std::string,KeyInfo> info =
  {
    {"airTemperature",                   {"air_temperature",                        "K"}},
    {"dewpointTemperature",              {"dew_point_temperature",                  "K"}},
    {"relativeHumidity",                 {"relative_humidity",                      "%"}},
    {"mixingRatio",                      {"humidity_mixing_ratio",                  "kg/kg"}},
    {"specificHumidity",                 {"specific_humidity",                      "kg/kg"}},
    {"pressureReducedToMeanSeaLevel",    {"air_pressure_at_mean_sea_level",         "Pa"}},
    {"nonCoordinatePressure",            {"air_pressure",                           "Pa"}},
    {"windDirection",                    {"wind_from_direction",                    "degree"}},
    {"windSpeed",                        {"wind_speed",                             "m s-1"}},
    {"windDirectionAt10M",               {"wind_from_direction",                    "degree"}},
    {"windSpeedAt10M",                   {"wind_speed",                             "m s-1"}},
    {"modelWindDirectionAt10M",          {"",                                       "degree"}},
    {"modelWindSpeedAt10M",              {"",                                       "m s-1"}},
    {"maximumWindGustSpeed",             {"wind_speed_of_gust",                     "m s-1"}},
    {"horizontalVisibility",             {"visibility_in_air",                      "m"}},
    {"cloudCoverTotal",                  {"cloud_area_fraction",                    "%"}},
    {"totalSnowDepth",                   {"surface_snow_thickness",                 "m"}},
    {"presentWeather",                   {"",                                       "1"}},
    {"3HourPressureChange",              {"",                                       "Pa"}},
    {"characteristicOfPressureTendency", {"",                                       "1"}},
    {"seaSurfaceTemperature",            {"sea_surface_temperature",                "K"}},
    {"oceanographicWaterTemperature",    {"sea_water_temperature",                  "K"}},
    {"significantWaveHeight",            {"sea_surface_wave_significant_height",    "m"}},
    {"maximumWaveHeight",                {"sea_surface_wave_maximum_height",        "m"}},
    {"averageWavePeriod",                {"sea_surface_wave_mean_period",           "s"}},
    {"spectralPeakWavePeriod",           {"sea_surface_wave_period_at_variance_spectral_density_maximum", "s"}},
    {"directionFromWhichDominantWavesAreComing", {"sea_surface_wave_from_direction", "degree"}},
    {"salinity",                         {"sea_water_salinity",                     "1e-3"}},
    {"totalWaterDepth",                  {"sea_floor_depth_below_sea_surface",      "m"}},
    {"depthBelowWaterSurface",           {"depth",                                  "m"}},
    {"waterPressure",                    {"sea_water_pressure",                     "Pa"}},
    {"nonCoordinateGeopotentialHeight",  {"geopotential_height",                    "m"}},
    {"precipitableWater",                {"atmosphere_mass_content_of_water_vapor", "kg m-2"}},
    {"componentOfZenithPathDelayDueToWaterVapour", {"",                             "m"}},
    {"brightnessTemperature",            {"brightness_temperature",                 "K"}},
    {"satelliteZenithAngle",             {"sensor_zenith_angle",                    "degree"}},
    {"solarZenithAngle",                 {"solar_zenith_angle",                     "degree"}},
    {"heightOfStationGroundAboveMeanSeaLevel", {"surface_altitude",                 "m"}},
    {"surfaceSoilMoisture",              {"",                                       "%"}},
    {"backscatter",                      {"",                                       "dB"}},
    {"atmosphericRefractivity",          {"",                                       "1"}},
    {"flightLevel",                      {"",                                       "m"}},
    {"degreeOfTurbulence",               {"",                                       "1"}},
    {"satelliteIdentifier",              {"",                                       "1"}},
    {"fieldOfViewNumber",                {"",                                       "1"}},
  };
  auto it = info.find (key);
  return it == info.end () ? nullptr : &it->second;
}

std::string standardName (const std::string & key, const std::string & preset)
{
  if ((key == "nonCoordinatePressure") && ((preset == "surface") || (preset == "gnss")))
    return "surface_air_pressure";
  const KeyInfo * k = keyInfo (key);
  return k ? k->standardName : "";
}

// BUFR units into UDUNITS

std::string cfUnits (const std::string & units)
{
  if (units == "deg")
    return "degree";
  if (units == "m/s")
    return "m s-1";
  if (units == "gpm")
    return "m";
  if (units == "N units")
    return "1";
  if ((units == "0/00") || (units == "Part per thousand"))
    return "1e-3";
  if ((units == "CODE TABLE") || (units == "FLAG TABLE") || (units == "Code table") || (units == "Flag table")
   || (units == "Numeric") || (units == "CCITT IA5"))
    return "1";
  return units;
}

// A decoded message

class Message
{
public:
  Message (codes_handle * _h) : h (_h)
  {
    long n = 0, c = 0;
    codes_get_long (h, "numberOfSubsets", &n);
    codes_get_long (h, "compressedData", &c);
    nsub = n;
    compressed = c != 0;
  }

  // Number of occurrences of a key in a subset (0 if absent)
  int count (const std::string & key) const
  {
    if (compressed)
      {
        // Highest rank that exists
        auto exists = [&] (int r) { size_t n; return codes_get_size (h, rank (r, key).c_str (), &n) == 0; };
        if (! exists (1))
          return 0;
        int lo = 1, hi = 2;
        while (exists (hi))
          {
            lo = hi;
            hi *= 2;
          }
        while (hi - lo > 1)
          {
            int mid = (lo + hi) / 2;
            if (exists (mid)) lo = mid; else hi = mid;
          }
        return lo;
      }
    size_t n = 0;
    if (codes_get_size (h, key.c_str (), &n) != 0)
      return 0;
    // Uncompressed : the occurrences of all subsets, subset after subset
    return (n % nsub) == 0 ? n / nsub : 0;
  }

  // n occurrences (offset, offset + stride, ...) of a key in every subset :
  // result[s * n + i] ; NaN when missing
  std::vector<double> values (const std::string & key, int offset, int stride, int n) const
  {
    std::vector<double> v (nsub * n, NAN);
    if (compressed)
      {
        // Each rank : one value per subset, or one value for all subsets
        std::vector<double> w (nsub);
        for (int i = 0; i < n; i++)
          {
            size_t size = nsub;
            if (codes_get_double_array (h, rank (offset + stride * i + 1, key).c_str (), w.data (), &size) != 0)
              continue;
            for (size_t s = 0; s < nsub; s++)
              v[s * n + i] = size == nsub ? w[s] : (size == 1 ? w[0] : NAN);
          }
      }
    else
      {
        size_t size = 0;
        if ((codes_get_size (h, key.c_str (), &size) != 0) || (size == 0) || (size % nsub))
          return missing (v);
        std::vector<double> w (size);
        if (codes_get_double_array (h, key.c_str (), w.data (), &size) != 0)
          return missing (v);
        size_t m = size / nsub;
        for (size_t s = 0; s < nsub; s++)
          for (int i = 0; i < n; i++)
            {
              size_t j = offset + stride * i;
              if (j < m)
                v[s * n + i] = w[s * m + j];
            }
      }
    return missing (v);
  }

  // The attribute attr (KEY->attr) of n occurrences of a key, as values () ; ecCodes only gives the
  // attributes of a ranked key (#r#KEY->attr). In uncompressed messages, the ranks run on through the
  // subsets
  std::vector<double> attribute (const std::string & key, const std::string & attr, int offset, int stride, int n) const
  {
    std::vector<double> v (nsub * n, NAN);
    if (compressed)
      {
        std::vector<double> w (nsub);
        for (int i = 0; i < n; i++)
          {
            size_t size = nsub;
            std::string k = rank (offset + stride * i + 1, key) + "->" + attr;
            if (codes_get_double_array (h, k.c_str (), w.data (), &size) != 0)
              continue;
            for (size_t s = 0; s < nsub; s++)
              v[s * n + i] = size == nsub ? w[s] : (size == 1 ? w[0] : NAN);
          }
      }
    else
      {
        int m = count (key);
        for (size_t s = 0; s < nsub; s++)
          for (int i = 0; i < n; i++)
            {
              int j = offset + stride * i;
              double x;
              if ((j < m) && (codes_get_double (h, (rank (s * m + j + 1, key) + "->" + attr).c_str (), &x) == 0))
                v[s * n + i] = x;
            }
      }
    return missing (v);
  }

  // First occurrence of a string key in every subset ("" when missing)
  std::vector<std::string> strings (const std::string & key) const
  {
    std::vector<std::string> v (nsub);
    std::string k = compressed ? rank (1, key) : key;
    size_t size = 0;
    if ((codes_get_size (h, k.c_str (), &size) != 0) || (size == 0))
      return v;
    std::vector<char *> w (size, nullptr);
    if (codes_get_string_array (h, k.c_str (), w.data (), &size) == 0)
      {
        size_t m = compressed ? 1 : size / nsub;
        for (size_t s = 0; s < nsub; s++)
          {
            size_t j = compressed ? (size == nsub ? s : 0) : s * m;
            if ((m > 0) && (j < size) && w[j])
              v[s] = clean (w[j]);
          }
      }
    for (auto p : w)
      free (p);
    return v;
  }

  codes_handle * h;
  size_t nsub;
  bool compressed;

private:
  static std::string rank (int r, const std::string & key)
  {
    return "#" + std::to_string (r) + "#" + key;
  }

  static std::vector<double> & missing (std::vector<double> & v)
  {
    for (auto & x : v)
      if (x == CODES_MISSING_DOUBLE)
        x = NAN;
    return v;
  }

  // Printable characters, without leading and trailing blanks ; missing strings are all 0xff
  static std::string clean (const char * s)
  {
    std::string t;
    for (; *s; s++)
      if ((*s >= 32) && (*s < 127))
        t += *s;
    size_t a = t.find_first_not_of (' '), b = t.find_last_not_of (' ');
    return a == std::string::npos ? "" : t.substr (a, b - a + 1);
  }
};

// Seconds since 1970-01-01 00:00:00 UTC (days from civil, proleptic Gregorian)

double epochSeconds (double year, double month, double day, double hour, double minute, double second)
{
  if (std::isnan (year) || std::isnan (month) || std::isnan (day) || std::isnan (hour))
    return NAN;
  long y = (long)year, m = (long)month, d = (long)day;
  y -= m <= 2;
  long era = (y >= 0 ? y : y - 399) / 400;
  long yoe = y - era * 400;
  long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  long days = era * 146097 + doe - 719468;
  return days * 86400.0 + hour * 3600.0 + (std::isnan (minute) ? 0 : minute) * 60.0
       + (std::isnan (second) ? 0 : second);
}

// What is written : resolved from the preset, the options and the first messages

struct Layout
{
  const Preset * preset = nullptr;
  std::vector<VarDef> vars;
  std::vector<std::string> units;       // per variable
  std::vector<std::string> comments;    // per variable : code table of the values
  std::vector<int> channels;            // channel numbers
  std::string channelKey;               // key of the channel numbers
  std::string channelComment;           // where the channel numbers come from
  std::string radianceKey;              // IASI : scaled radiances, brightness temperatures computed
  VarDef z;                             // vertical coordinate (key empty : none)
  std::string zUnits;
  std::vector<long> categories;         // from -c

  size_t width (size_t v) const
  {
    return vars[v].perChannel ? channels.size () : 1;
  }
};

// Channels

// Instrument channel of a channel of code table 0 02 150 (TOVS, ATOVS, AVHRR), and the instrument
int tovsChannel (int code, std::string & instrument)
{
  static const struct { int first, last; const char * name; } table[] =
  {
    {1, 20, "HIRS"}, {21, 24, "MSU"}, {25, 27, "SSU"}, {28, 42, "AMSU-A"}, {43, 47, "AMSU-B/MHS"},
  };
  for (const auto & t : table)
    if ((code >= t.first) && (code <= t.last))
      {
        instrument = t.name;
        return code - t.first + 1;
      }
  instrument.clear ();
  return code;
}

// Name of the first per-channel variable of a preset (the measured quantity)
std::string channelValueKey (const Preset & p)
{
  for (const auto & d : p.vars)
    if (d.perChannel)
      return d.key;
  return "";
}

// Number of channels of a message : the channel numbers, at most as many as the values
int channelCount (const Layout & lay, const Message & m)
{
  int n = m.count (lay.channelKey);
  std::string value = lay.radianceKey.empty () ? channelValueKey (*lay.preset) : lay.radianceKey;
  int v = value.empty () ? 0 : m.count (value);
  return v > 0 ? std::min (n, v) : n;
}

// Channel numbers of the first subset (-1 : missing)
std::vector<int> channelNumbers (const Layout & lay, const Message & m, int nchan, std::string * instrument = nullptr)
{
  auto ch = m.values (lay.channelKey, 0, 1, nchan);
  std::vector<int> v (nchan);
  for (int k = 0; k < nchan; k++)
    {
      v[k] = std::isnan (ch[k]) ? -1 : (int)ch[k];
      if ((lay.channelKey == TOVS_CHANNEL) && (v[k] >= 0))
        {
          std::string name;
          v[k] = tovsChannel (v[k], name);
          if (instrument && (k == 0))
            *instrument = name;
        }
    }
  return v;
}

// IASI brightness temperatures, values[s * nchan + k] : the radiance of a channel is its scaled
// radiance times 10^-f, f being the scale factor of the band of the channel (startChannel, endChannel,
// channelScaleFactor, before the radiances) ; channel c has the wavenumber 645 + 0.25 (c - 1) cm-1
std::vector<double> iasiBrightnessTemperature (const Layout & lay, const Message & m, int nchan)
{
  size_t nsub = m.nsub;
  std::vector<double> t (nsub * nchan, NAN);

  // Ranks of the bands
  struct Band { int start, end, factor; };
  std::vector<Band> bands;
  codes_bufr_keys_iterator * it = codes_bufr_keys_iterator_new (m.h, 0);
  int rstart = 0, rend = 0;
  std::string prev;
  while (codes_bufr_keys_iterator_next (it))
    {
      std::string name = codes_bufr_keys_iterator_get_name (it);
      if (name.find ("->") != std::string::npos)
        continue;
      int r = 1;
      if ((name.size () > 2) && (name[0] == '#'))
        {
          size_t q = name.find ('#', 1);
          r = atoi (name.substr (1, q - 1).c_str ());
          name = name.substr (q + 1);
        }
      if (name == lay.radianceKey)
        break;
      if (name == "startChannel")
        rstart = r;
      else if (name == "endChannel")
        rend = r;
      else if ((name == "channelScaleFactor") && (prev == "endChannel"))
        bands.push_back (Band {rstart, rend, r});
      prev = name;
    }
  codes_bufr_keys_iterator_delete (it);

  std::vector<std::vector<double>> start, end, factor;
  for (const auto & b : bands)
    {
      start.push_back (m.values ("startChannel", b.start - 1, 1, 1));
      end.push_back (m.values ("endChannel", b.end - 1, 1, 1));
      factor.push_back (m.values ("channelScaleFactor", b.factor - 1, 1, 1));
    }

  auto ch = m.values (lay.channelKey, 0, 1, nchan);
  auto rad = m.values (lay.radianceKey, 0, 1, nchan);
  const double c1 = 1.191042972e-16, c2 = 1.438776877e-2;  // 2 h c^2 (W m2 sr-1), h c / k (m K)
  for (size_t s = 0; s < nsub; s++)
    for (int k = 0; k < nchan; k++)
      {
        double c = ch[s * nchan + k], r = rad[s * nchan + k];
        if (std::isnan (c) || std::isnan (r))
          continue;
        for (size_t b = 0; b < bands.size (); b++)
          if ((c >= start[b][s]) && (c <= end[b][s]) && (! std::isnan (factor[b][s])))
            {
              double radiance = r * pow (10.0, -factor[b][s]);   // W m-2 sr-1 m
              double nu = 100.0 * (645.0 + 0.25 * (c - 1));      // m-1
              if (radiance > 0)
                t[s * nchan + k] = c2 * nu / log (1.0 + c1 * nu * nu * nu / radiance);
              break;
            }
      }
  return t;
}

// Observations decoded from some messages

struct Chunk
{
  size_t n = 0;
  std::vector<double> time;
  std::vector<float> lat, lon, z;
  std::vector<std::string> station;
  std::vector<std::vector<float>> vars;

  // Statistics
  long messages = 0, decoded = 0, skipped = 0, failed = 0;

  void init (const Layout & lay)
  {
    vars.resize (lay.vars.size ());
  }

  void append (const Chunk & c)
  {
    n += c.n;
    time.insert (time.end (), c.time.begin (), c.time.end ());
    lat.insert (lat.end (), c.lat.begin (), c.lat.end ());
    lon.insert (lon.end (), c.lon.begin (), c.lon.end ());
    z.insert (z.end (), c.z.begin (), c.z.end ());
    station.insert (station.end (), c.station.begin (), c.station.end ());
    for (size_t v = 0; v < vars.size (); v++)
      vars[v].insert (vars[v].end (), c.vars[v].begin (), c.vars[v].end ());
    messages += c.messages;
    decoded += c.decoded;
    skipped += c.skipped;
    failed += c.failed;
  }

  // Serialisation, between processes

  void write (FILE * fp) const
  {
    auto put = [fp] (const void * p, size_t size)
    {
      if ((size > 0) && (fwrite (p, size, 1, fp) != 1))
        fatal ("cannot write temporary file");
    };
    long head[6] = {(long)n, messages, decoded, skipped, failed, (long)z.size ()};
    put (head, sizeof (head));
    put (time.data (), n * sizeof (double));
    put (lat.data (), n * sizeof (float));
    put (lon.data (), n * sizeof (float));
    put (z.data (), z.size () * sizeof (float));
    uint64_t ns = station.size ();
    put (&ns, sizeof (ns));
    for (const auto & s : station)
      {
        uint32_t l = s.size ();
        put (&l, sizeof (l));
        put (s.data (), l);
      }
    for (const auto & v : vars)
      put (v.data (), v.size () * sizeof (float));
  }

  void read (FILE * fp, const Layout & lay)
  {
    auto get = [fp] (void * p, size_t size)
    {
      if ((size > 0) && (fread (p, size, 1, fp) != 1))
        fatal ("cannot read temporary file");
    };
    long head[6];
    get (head, sizeof (head));
    n = head[0]; messages = head[1]; decoded = head[2]; skipped = head[3]; failed = head[4];
    time.resize (n); lat.resize (n); lon.resize (n); z.resize (head[5]);
    get (time.data (), n * sizeof (double));
    get (lat.data (), n * sizeof (float));
    get (lon.data (), n * sizeof (float));
    get (z.data (), z.size () * sizeof (float));
    uint64_t ns;
    get (&ns, sizeof (ns));
    station.resize (ns);
    for (auto & s : station)
      {
        uint32_t l;
        get (&l, sizeof (l));
        s.resize (l);
        get (&s[0], l);
      }
    vars.resize (lay.vars.size ());
    for (size_t v = 0; v < vars.size (); v++)
      {
        vars[v].resize (n * lay.width (v));
        get (vars[v].data (), vars[v].size () * sizeof (float));
      }
  }
};

// Messages of the input files

struct MessageRef
{
  const unsigned char * data;
  size_t length;
};

std::vector<MessageRef> indexMessages (const std::vector<std::string> & files)
{
  std::vector<MessageRef> index;
  for (const auto & file : files)
    {
      int fd = open (file.c_str (), O_RDONLY);
      if (fd < 0)
        fatal ("cannot open " + file + ": " + strerror (errno));
      struct stat st;
      fstat (fd, &st);
      size_t size = st.st_size;
      if (size == 0)
        {
          close (fd);
          continue;
        }
      // Kept mapped until the end of the program
      auto buf = (const unsigned char *)mmap (nullptr, size, PROT_READ, MAP_PRIVATE, fd, 0);
      close (fd);
      if (buf == MAP_FAILED)
        fatal ("cannot map " + file);
      // A message : "BUFR", its length on 3 bytes, ..., "7777"
      for (size_t p = 0; p + 8 <= size; )
        {
          if (memcmp (buf + p, "BUFR", 4))
            {
              p++;
              continue;
            }
          size_t len = (buf[p+4] << 16) | (buf[p+5] << 8) | buf[p+6];
          if ((len < 8) || (p + len > size) || memcmp (buf + p + len - 4, "7777", 4))
            {
              p++;
              continue;
            }
          index.push_back (MessageRef {buf + p, len});
          p += len;
        }
    }
  return index;
}

// Data category of a message, its preset

bool matches (const Preset & p, long category, long subcategory)
{
  if ((! p.categories.empty ()) && (std::find (p.categories.begin (), p.categories.end (), category) == p.categories.end ()))
    return false;
  return (p.subcategory < 0) || (p.subcategory == subcategory);
}

bool selected (const Layout & lay, long category, long subcategory)
{
  if (! lay.categories.empty ())
    return std::find (lay.categories.begin (), lay.categories.end (), category) != lay.categories.end ();
  return matches (*lay.preset, category, subcategory);
}

void categoryOf (codes_handle * h, long & category, long & subcategory)
{
  category = -1;
  subcategory = -1;
  codes_get_long (h, "dataCategory", &category);
  codes_get_long (h, "internationalDataSubCategory", &subcategory);
}

// A message has one of the keys (separated by commas) ; true if there is no key
bool hasAny (const Message & m, const std::string & keys)
{
  auto v = splitKeys (keys);
  return v.empty () || std::any_of (v.begin (), v.end (), [&] (const std::string & k) { return m.count (k) > 0; });
}

// The key of a variable in a message : its key, or the first alternative present
const std::string & presentKey (const Message & m, const VarDef & d)
{
  if (d.alternatives.empty () || (m.count (d.key) > 0))
    return d.key;
  for (const auto & k : d.alternatives)
    if (m.count (k) > 0)
      return k;
  return d.key;
}

// Decode one message, add its observations to c

void decode (const Layout & lay, const MessageRef & ref, Chunk & c)
{
  c.messages++;

  codes_handle * h = codes_handle_new_from_message (nullptr, ref.data, ref.length);
  if (h == nullptr)
    {
      c.failed++;
      return;
    }

  long category, subcategory;
  categoryOf (h, category, subcategory);
  if (! selected (lay, category, subcategory))
    {
      c.skipped++;
      codes_handle_delete (h);
      return;
    }

  codes_set_long (h, "skipExtraKeyAttributes", 1);
  if (codes_set_long (h, "unpack", 1) != 0)
    {
      c.failed++;
      codes_handle_delete (h);
      return;
    }

  Message m (h);
  const Preset & p = *lay.preset;
  size_t nsub = m.nsub;

  if (! hasAny (m, p.required))
    {
      c.skipped++;
      codes_handle_delete (h);
      return;
    }

  // Per subset
  auto lat0 = m.values ("latitude", 0, 1, 1);
  auto lon0 = m.values ("longitude", 0, 1, 1);
  auto year = m.values ("year", 0, 1, 1), month = m.values ("month", 0, 1, 1), day = m.values ("day", 0, 1, 1),
       hour = m.values ("hour", 0, 1, 1), minute = m.values ("minute", 0, 1, 1), second = m.values ("second", 0, 1, 1);
  std::vector<double> time0 (nsub);
  for (size_t s = 0; s < nsub; s++)
    time0[s] = epochSeconds (year[s], month[s], day[s], hour[s], minute[s], second[s]);

  std::vector<std::string> station;
  if (p.station)
    {
      station.resize (nsub);
      auto block = m.values ("blockNumber", 0, 1, 1), number = m.values ("stationNumber", 0, 1, 1);
      auto marine = m.values ("marineObservingPlatformIdentifier", 0, 1, 1);
      auto buoy = m.values ("buoyOrPlatformIdentifier", 0, 1, 1);
      for (size_t s = 0; s < nsub; s++)
        if ((! std::isnan (block[s])) && (! std::isnan (number[s])))
          {
            char id[16];
            snprintf (id, sizeof (id), "%02d%03d", (int)block[s], (int)number[s]);
            station[s] = id;
          }
        else if (! std::isnan (marine[s]))
          station[s] = std::to_string ((long)marine[s]);
        else if (! std::isnan (buoy[s]))
          station[s] = std::to_string ((long)buoy[s]);
      for (const char * key : {"shipOrMobileLandStationIdentifier", "aircraftRegistrationNumberOrOtherIdentification",
                               "aircraftFlightNumber", "stationOrSiteName"})
        {
          if (std::none_of (station.begin (), station.end (), [] (const std::string & x) { return x.empty (); }))
            break;
          auto id = m.strings (key);
          for (size_t s = 0; s < nsub; s++)
            if (station[s].empty ())
              station[s] = id[s];
        }
    }

  // Number of levels and values of the variables, values[v][(s * nlev + l) * width + k]
  size_t nlev = 1;
  std::vector<double> z, dlat, dlon, dtime;

  if (p.geometry == Geometry::LEVELS)
    {
      if (! lay.z.key.empty ())
        nlev = m.count (lay.z.key) / lay.z.stride;
      if ((! p.levelKey.empty ()) && (m.count (p.levelKey) > 0))
        nlev = std::min (nlev, (size_t)m.count (p.levelKey));
      if (nlev == 0)
        {
          c.skipped++;
          codes_handle_delete (h);
          return;
        }
      z = m.values (lay.z.key, lay.z.offset, lay.z.stride, nlev);
      // Displacements and time offsets, when there is one per level
      auto perLevel = [&] (const std::string & key) -> std::vector<double>
      {
        if ((! key.empty ()) && (m.count (key) == (int)(nlev * lay.z.stride)))
          return m.values (key, 0, lay.z.stride, nlev);
        return std::vector<double> ();
      };
      dlat = perLevel (p.latDisplacement);
      dlon = perLevel (p.lonDisplacement);
      dtime = perLevel (p.timeOffset);
    }
  else if (! lay.z.key.empty ())
    {
      z = m.values (lay.z.key, lay.z.offset, 1, 1);
    }

  if ((p.geometry == Geometry::CHANNELS)
   && ((channelCount (lay, m) != (int)lay.channels.size ())
    || (channelNumbers (lay, m, lay.channels.size ()) != lay.channels)))
    {
      // Another instrument, or another channel selection
      c.skipped++;
      codes_handle_delete (h);
      return;
    }

  std::vector<std::vector<double>> values (lay.vars.size ());
  for (size_t v = 0; v < lay.vars.size (); v++)
    {
      const VarDef & d = lay.vars[v];
      const std::string & key = presentKey (m, d);
      if (! d.attribute.empty ())
        {
          // As its variable : per channel, per level, or per subset
          const VarDef & q = lay.vars[d.parent];
          if (q.perChannel)
            values[v] = m.attribute (key, d.attribute, 0, 1, lay.channels.size ());
          else if ((p.geometry == Geometry::LEVELS) && ((size_t)m.count (key) >= q.offset + q.stride * (nlev - 1) + 1))
            values[v] = m.attribute (key, d.attribute, q.offset, q.stride, nlev);
          else if (p.geometry == Geometry::LEVELS)
            {
              auto w = m.attribute (key, d.attribute, q.offset, 1, 1);
              values[v].resize (nsub * nlev);
              for (size_t s = 0; s < nsub; s++)
                std::fill (values[v].begin () + s * nlev, values[v].begin () + (s + 1) * nlev, w[s]);
            }
          else
            values[v] = m.attribute (key, d.attribute, q.offset, 1, 1);
        }
      else if (d.perChannel && (! lay.radianceKey.empty ()) && (d.key == channelValueKey (p)))
        values[v] = iasiBrightnessTemperature (lay, m, lay.channels.size ());
      else if (d.perChannel)
        values[v] = m.values (key, 0, 1, lay.channels.size ());
      else if (p.geometry == Geometry::LEVELS)
        {
          // Per level if the key has as many occurrences as there are levels, otherwise per subset
          int count = m.count (key);
          if ((size_t)count >= d.offset + d.stride * (nlev - 1) + 1)
            values[v] = m.values (key, d.offset, d.stride, nlev);
          else
            {
              auto w = m.values (key, d.offset, 1, 1);
              values[v].resize (nsub * nlev);
              for (size_t s = 0; s < nsub; s++)
                std::fill (values[v].begin () + s * nlev, values[v].begin () + (s + 1) * nlev, w[s]);
            }
        }
      else
        values[v] = m.values (key, d.offset, 1, 1);
    }

  codes_handle_delete (h);
  c.decoded++;

  // Observations : subsets x levels
  for (size_t s = 0; s < nsub; s++)
    for (size_t l = 0; l < nlev; l++)
      {
        size_t o = s * nlev + l;
        double y = lat0[s], x = lon0[s], t = time0[s];
        if (! dlat.empty () && ! std::isnan (dlat[o])) y += dlat[o];
        if (! dlon.empty () && ! std::isnan (dlon[o])) x += dlon[o];
        if (! dtime.empty () && ! std::isnan (dtime[o])) t += dtime[o];
        if (std::isnan (y) || std::isnan (x))
          continue;
        if ((p.geometry == Geometry::LEVELS) && std::isnan (z[o]))
          continue;

        // At least one value
        bool any = false;
        for (size_t v = 0; (v < values.size ()) && (! any); v++)
          {
            if (! lay.vars[v].attribute.empty ())
              continue;
            size_t w = lay.width (v);
            for (size_t k = 0; k < w; k++)
              if (! std::isnan (values[v][o * w + k]))
                {
                  any = true;
                  break;
                }
          }
        if ((! any) && (! values.empty ()))
          continue;

        c.n++;
        c.time.push_back (t);
        c.lat.push_back (y);
        c.lon.push_back (x);
        if (! lay.z.key.empty ())
          c.z.push_back (std::isnan (z[o]) ? FILL : z[o]);
        if (p.station)
          c.station.push_back (station[s]);
        for (size_t v = 0; v < values.size (); v++)
          {
            size_t w = lay.width (v);
            for (size_t k = 0; k < w; k++)
              {
                double a = values[v][o * w + k];
                c.vars[v].push_back (std::isnan (a) ? FILL : a);
              }
          }
      }
}

// Decode messages [lo, hi) with OpenMP threads

Chunk decodeRange (const Layout & lay, const std::vector<MessageRef> & index, size_t lo, size_t hi)
{
  std::vector<Chunk> chunks (hi - lo);
  for (auto & c : chunks)
    c.init (lay);

#pragma omp parallel for schedule (dynamic, 1)
  for (size_t i = lo; i < hi; i++)
    decode (lay, index[i], chunks[i - lo]);

  Chunk all;
  all.init (lay);
  for (auto & c : chunks)
    {
      all.append (c);
      c = Chunk ();
    }
  return all;
}

// Decode with nproc processes, each on a slice of the messages, with OpenMP threads

Chunk decodeProcesses (const Layout & lay, const std::vector<MessageRef> & index, int nproc)
{
  const char * tmpdir = getenv ("TMPDIR");
  std::string dir = tmpdir ? tmpdir : "/tmp";

  std::vector<pid_t> pids (nproc);
  std::vector<std::string> paths (nproc);
  size_t n = index.size ();

  for (int k = 0; k < nproc; k++)
    {
      std::string path = dir + "/glgrib-bufr2nc.XXXXXX";
      int fd = mkstemp (&path[0]);
      if (fd < 0)
        fatal ("cannot create a temporary file in " + dir);
      close (fd);
      paths[k] = path;

      fflush (nullptr);
      pid_t pid = fork ();
      if (pid < 0)
        fatal ("fork failed");
      if (pid == 0)
        {
          Chunk c = decodeRange (lay, index, n * k / nproc, n * (k + 1) / nproc);
          FILE * fp = fopen (path.c_str (), "w");
          if (fp == nullptr)
            _exit (1);
          c.write (fp);
          _exit (fclose (fp) == 0 ? 0 : 1);
        }
      pids[k] = pid;
    }

  Chunk all;
  all.init (lay);
  bool ok = true;
  for (int k = 0; k < nproc; k++)
    {
      int status;
      waitpid (pids[k], &status, 0);
      ok = ok && WIFEXITED (status) && (WEXITSTATUS (status) == 0);
    }
  for (int k = 0; k < nproc; k++)
    {
      if (ok)
        {
          FILE * fp = fopen (paths[k].c_str (), "r");
          Chunk c;
          c.read (fp, lay);
          fclose (fp);
          all.append (c);
        }
      unlink (paths[k].c_str ());
    }
  if (! ok)
    fatal ("a decoding process failed");
  return all;
}

// The first messages : preset, units, channels

// Name of the variable of an attribute : X_ATTR (X_A_B for A->B)
std::string attributeName (const std::string & name, const std::string & attr)
{
  std::string a = attr;
  for (size_t i; (i = a.find ("->")) != std::string::npos; )
    a.replace (i, 2, "_");
  return name + "_" + a;
}

void resolveLayout (Layout & lay, const std::vector<Preset> & all, const std::string & presetName,
                    const std::vector<VarDef> & extra, bool keysOnly, const std::vector<std::string> & attributes,
                    const std::vector<MessageRef> & index)
{
  if (! presetName.empty ())
    for (const auto & p : all)
      if (p.name == presetName)
        lay.preset = &p;
  if ((! presetName.empty ()) && (lay.preset == nullptr))
    fatal ("unknown preset " + presetName + " (see --list-presets)");

  std::vector<VarDef> vars;
  std::vector<std::string> units;
  std::vector<bool> known;
  bool first = true;
  int probed = 0;
  long decodedCategory = -1, decodedSubcategory = -1;  // of the first message decoded, without preset

  for (const auto & ref : index)
    {
      codes_handle * h = codes_handle_new_from_message (nullptr, ref.data, ref.length);
      if (h == nullptr)
        continue;
      long category, subcategory;
      categoryOf (h, category, subcategory);

      if (((lay.preset != nullptr) && (! selected (lay, category, subcategory))) || (codes_set_long (h, "unpack", 1) != 0))
        {
          codes_handle_delete (h);
          continue;
        }

      Message m (h);

      if (lay.preset == nullptr)
        {
          // The first preset of the data category of this message that has its required keys
          for (const auto & p : all)
            if ((! p.categories.empty ()) && matches (p, category, subcategory) && hasAny (m, p.required)
             && (lay.categories.empty () || (std::find (lay.categories.begin (), lay.categories.end (), category) != lay.categories.end ())))
              {
                lay.preset = &p;
                break;
              }
          if (lay.preset == nullptr)
            {
              if (decodedCategory < 0)
                {
                  decodedCategory = category;
                  decodedSubcategory = subcategory;
                }
              codes_handle_delete (h);
              continue;
            }
        }

      const Preset & p = *lay.preset;

      if (! hasAny (m, p.required))
        {
          codes_handle_delete (h);
          continue;
        }

      if (first)
        {
          first = false;
          if (! keysOnly)
            vars = p.vars;
          vars.insert (vars.end (), extra.begin (), extra.end ());
          // Radiances : the first channel variable gives the channels
          if (p.geometry == Geometry::CHANNELS)
            {
              for (const auto & k : splitKeys (p.channel))
                if (m.count (k) > 0)
                  {
                    lay.channelKey = k;
                    break;
                  }
              // No measured values : IASI scaled radiances
              std::string value = channelValueKey (p);
              if ((! value.empty ()) && (m.count (value) == 0))
                for (const auto & k : splitKeys (IASI_RADIANCE))
                  if (m.count (k) > 0)
                    {
                      lay.radianceKey = k;
                      break;
                    }
              int nchan = lay.channelKey.empty () ? 0 : channelCount (lay, m);
              if (nchan == 0)
                fatal ("no channel numbers (" + p.channel + ") in the first message of preset " + p.name);
              std::string instrument;
              lay.channels = channelNumbers (lay, m, nchan, &instrument);
              if (! instrument.empty ())
                lay.channelComment = instrument + " channels (code table 0 02 150 : " + lay.channelKey + ")";
              if (! lay.radianceKey.empty ())
                lay.channelComment = "IASI channels ; brightness temperatures computed from " + lay.radianceKey
                                   + " (Planck function, wavenumber 645 + 0.25 (channel - 1) cm-1)";
              // Keys given with -k : per channel if they have as many occurrences as channels
              for (auto & d : vars)
                if ((! d.perChannel) && (m.count (d.key) == nchan) && (nchan > 1) && (d.offset == 0))
                  d.perChannel = true;
            }
          // -a : the attributes of every variable, as variables
          size_t nvar = vars.size ();
          for (size_t v = 0; v < nvar; v++)
            for (const auto & a : attributes)
              {
                VarDef d = vars[v];
                d.name = attributeName (vars[v].name, a);
                d.attribute = a;
                d.parent = v;
                vars.push_back (d);
              }
          units.resize (vars.size ());
          known.resize (vars.size ());
          lay.comments.resize (vars.size ());
        }

      // Vertical coordinate : the first candidate present
      if (lay.z.key.empty ())
        for (const auto & d : p.vertical)
          if (m.count (d.key) > 0)
            {
              lay.z = d;
              char u[128];
              size_t l = sizeof (u);
              if (codes_get_string (h, ("#1#" + d.key + "->units").c_str (), u, &l) == 0)
                lay.zUnits = cfUnits (u);
              break;
            }

      // Units of the variables present in this message
      for (size_t v = 0; v < vars.size (); v++)
        if (! known[v])
          {
            char u[128];
            size_t l = sizeof (u);
            std::string key = "#" + std::to_string (vars[v].offset + 1) + "#" + presentKey (m, vars[v])
                            + (vars[v].attribute.empty () ? "" : "->" + vars[v].attribute);
            if (codes_get_string (h, (key + "->units").c_str (), u, &l) == 0)
              {
                units[v] = cfUnits (u);
                known[v] = true;
                // Code and flag tables : the descriptor, for the meaning of the values
                char code[32];
                size_t lc = sizeof (code);
                if (((strcmp (u, "CODE TABLE") == 0) || (strcmp (u, "Code table") == 0)
                  || (strcmp (u, "FLAG TABLE") == 0) || (strcmp (u, "Flag table") == 0))
                 && (codes_get_string (h, (key + "->code").c_str (), code, &lc) == 0) && (strlen (code) == 6))
                  lay.comments[v] = std::string (tolower (u[0]) == 'f' ? "flag" : "code") + " table "
                                  + code[0] + " " + std::string (code + 1, 2) + " " + std::string (code + 3);
              }
          }

      codes_handle_delete (h);

      // Enough messages looked at
      if ((std::all_of (known.begin (), known.end (), [] (bool b) { return b; })
        && ((! lay.z.key.empty ()) || p.vertical.empty ())) || (++probed >= 50))
        break;
    }

  if ((lay.preset == nullptr) && (decodedCategory >= 0))
    fatal ("no preset for these messages (data category " + std::to_string (decodedCategory) + ", subcategory "
         + std::to_string (decodedSubcategory) + ", without the keys of the presets of that category): use -p and -k");
  if (lay.preset == nullptr)
    fatal ("no message can be decoded (-v prints why; local tables are given with -D)");
  if (first)
    fatal ("no message can be decoded for preset " + lay.preset->name + " (-v prints why; local tables are given with -D)");
  if ((lay.preset->geometry == Geometry::LEVELS) && lay.z.key.empty ())
    fatal ("no vertical coordinate for preset " + lay.preset->name);

  // Units of the variables not found in the first messages
  for (size_t v = 0; v < vars.size (); v++)
    if ((! known[v]) && vars[v].attribute.empty ())
      if (const KeyInfo * k = keyInfo (vars[v].key))
        units[v] = k->units;
  if (lay.zUnits.empty () && (! lay.z.key.empty ()))
    if (const KeyInfo * k = keyInfo (lay.z.key))
      lay.zUnits = k->units;

  // Variables never found are written anyway (all missing) : same file structure for every input
  lay.vars = vars;
  lay.units = units;
}

// netCDF output

void check (int err, const std::string & what)
{
  if (err != NC_NOERR)
    fatal ("netCDF: " + what + ": " + nc_strerror (err));
}

void putText (int nc, int var, const char * name, const std::string & value)
{
  if (! value.empty ())
    check (nc_put_att_text (nc, var, name, value.size (), value.c_str ()), name);
}

void writeNetCDF (const std::string & path, const Layout & lay, const Chunk & c)
{
  int nc;
  check (nc_create (path.c_str (), NC_CLOBBER | NC_NETCDF4, &nc), path);

  int dobs, dchan = -1;
  check (nc_def_dim (nc, "obs", c.n, &dobs), "obs");
  if (! lay.channels.empty ())
    check (nc_def_dim (nc, "channel", lay.channels.size (), &dchan), "channel");

  const Preset & p = *lay.preset;
  putText (nc, NC_GLOBAL, "Conventions", "CF-1.8");
  putText (nc, NC_GLOBAL, "featureType", "point");
  putText (nc, NC_GLOBAL, "title", "BUFR observations (" + p.name + ": " + p.description + ")");
  putText (nc, NC_GLOBAL, "source", "BUFR, decoded by ecCodes");
  putText (nc, NC_GLOBAL, "history", history);
  putText (nc, NC_GLOBAL, "bufr2nc_preset", p.name);

  auto deflate = [nc] (int var)
  {
    check (nc_def_var_deflate (nc, var, 1, 1, 1), "deflate");
  };

  std::string coordinates = "time lat lon";

  int vtime, vlat, vlon, vz = -1, vstation = -1, vchan = -1;
  check (nc_def_var (nc, "time", NC_DOUBLE, 1, &dobs, &vtime), "time");
  putText (nc, vtime, "standard_name", "time");
  putText (nc, vtime, "units", "seconds since 1970-01-01 00:00:00");
  putText (nc, vtime, "calendar", "standard");
  deflate (vtime);

  check (nc_def_var (nc, "lat", NC_FLOAT, 1, &dobs, &vlat), "lat");
  putText (nc, vlat, "standard_name", "latitude");
  putText (nc, vlat, "units", "degrees_north");
  deflate (vlat);

  check (nc_def_var (nc, "lon", NC_FLOAT, 1, &dobs, &vlon), "lon");
  putText (nc, vlon, "standard_name", "longitude");
  putText (nc, vlon, "units", "degrees_east");
  deflate (vlon);

  if (! lay.z.key.empty ())
    {
      check (nc_def_var (nc, "z", NC_FLOAT, 1, &dobs, &vz), "z");
      putText (nc, vz, "long_name", lay.z.key);
      putText (nc, vz, "units", lay.zUnits);
      putText (nc, vz, "axis", "Z");
      if (lay.z.key == "pressure")
        {
          putText (nc, vz, "standard_name", "air_pressure");
          putText (nc, vz, "positive", "down");
        }
      else if ((lay.z.key == "depthBelowWaterSurface") || (lay.z.key == "waterPressure"))
        {
          putText (nc, vz, "standard_name", lay.z.key == "waterPressure" ? "sea_water_pressure" : "depth");
          putText (nc, vz, "positive", "down");
        }
      else
        {
          putText (nc, vz, "standard_name", lay.z.key == "flightLevel" ? "altitude" : "height");
          putText (nc, vz, "positive", "up");
        }
      check (nc_put_att_float (nc, vz, "_FillValue", NC_FLOAT, 1, &FILL), "_FillValue");
      deflate (vz);
      coordinates += " z";
    }

  if (p.station)
    {
      check (nc_def_var (nc, "station", NC_STRING, 1, &dobs, &vstation), "station");
      putText (nc, vstation, "long_name", "station identifier");
    }

  if (dchan >= 0)
    {
      check (nc_def_var (nc, "channel", NC_INT, 1, &dchan, &vchan), "channel");
      putText (nc, vchan, "long_name", "channel number");
      putText (nc, vchan, "comment", lay.channelComment);
    }

  std::vector<int> ids (lay.vars.size ());
  for (size_t v = 0; v < lay.vars.size (); v++)
    {
      const VarDef & d = lay.vars[v];
      int dims[2] = {dobs, dchan};
      check (nc_def_var (nc, d.name.c_str (), NC_FLOAT, d.perChannel ? 2 : 1, dims, &ids[v]), d.name);
      std::string longName = d.offset > 0 ? "#" + std::to_string (d.offset + 1) + "#" + d.key : d.key;
      if (! d.attribute.empty ())
        longName += "->" + d.attribute;
      putText (nc, ids[v], "long_name", longName);
      if (d.attribute.empty ())
        putText (nc, ids[v], "standard_name", standardName (d.key, p.name));
      putText (nc, ids[v], "units", lay.units[v]);
      if (v < lay.comments.size ())
        putText (nc, ids[v], "comment", lay.comments[v]);
      // CF : the attributes of a variable are its ancillary variables
      std::string ancillary;
      for (const auto & a : lay.vars)
        if (a.parent == (int)v)
          ancillary += (ancillary.empty () ? "" : " ") + a.name;
      putText (nc, ids[v], "ancillary_variables", ancillary);
      putText (nc, ids[v], "coordinates", coordinates);
      check (nc_put_att_float (nc, ids[v], "_FillValue", NC_FLOAT, 1, &FILL), "_FillValue");
      deflate (ids[v]);
    }

  check (nc_enddef (nc), "enddef");

  if (c.n > 0)
    {
      check (nc_put_var_double (nc, vtime, c.time.data ()), "time");
      check (nc_put_var_float (nc, vlat, c.lat.data ()), "lat");
      check (nc_put_var_float (nc, vlon, c.lon.data ()), "lon");
      if (vz >= 0)
        check (nc_put_var_float (nc, vz, c.z.data ()), "z");
      if (vstation >= 0)
        {
          std::vector<const char *> s (c.n);
          for (size_t i = 0; i < c.n; i++)
            s[i] = c.station[i].c_str ();
          check (nc_put_var_string (nc, vstation, s.data ()), "station");
        }
      for (size_t v = 0; v < lay.vars.size (); v++)
        check (nc_put_var_float (nc, ids[v], c.vars[v].data ()), lay.vars[v].name);
    }
  if (vchan >= 0)
    check (nc_put_var_int (nc, vchan, lay.channels.data ()), "channel");

  check (nc_close (nc), path);
}

// --list-presets, --list-keys

void listPresets (const std::vector<Preset> & all)
{
  for (const auto & p : all)
    {
      std::string cat;
      for (long c : p.categories)
        cat += (cat.empty () ? "" : ",") + std::to_string (c);
      if (p.subcategory >= 0)
        cat += "/" + std::to_string (p.subcategory);
      printf ("%-14s categories %-8s %s\n", p.name.c_str (), cat.empty () ? "any" : cat.c_str (), p.description.c_str ());
      std::string line = "               ";
      if (! p.vertical.empty ())
        line += "z=" + p.vertical[0].key + (p.vertical.size () > 1 ? "|" + p.vertical[1].key : "") + " ";
      for (const auto & d : p.vars)
        {
          line += (d.offset > 0 ? "#" + std::to_string (d.offset + 1) + "#" : "") + d.key;
          for (const auto & a : d.alternatives)
            line += "|" + a;
          line += (d.stride > 1 ? "/" + std::to_string (d.stride) : "") + (d.perChannel ? "[channel]" : "") + " ";
        }
      printf ("%s\n", line.c_str ());
    }
}

void listKeys (const std::vector<MessageRef> & index, const std::vector<long> & categories)
{
  for (const auto & ref : index)
    {
      codes_handle * h = codes_handle_new_from_message (nullptr, ref.data, ref.length);
      if (h == nullptr)
        continue;
      long category, subcategory;
      categoryOf (h, category, subcategory);
      if (((! categories.empty ()) && (std::find (categories.begin (), categories.end (), category) == categories.end ()))
       || (codes_set_long (h, "unpack", 1) != 0))
        {
          codes_handle_delete (h);
          continue;
        }
      Message m (h);
      printf ("dataCategory=%ld internationalDataSubCategory=%ld numberOfSubsets=%zu compressed=%d\n",
              category, subcategory, m.nsub, m.compressed ? 1 : 0);

      // Data keys (after the descriptors), without rank, in order
      std::vector<std::string> keys;
      std::map<std::string,int> seen;
      bool data = false;
      codes_bufr_keys_iterator * it = codes_bufr_keys_iterator_new (h, 0);
      while (codes_bufr_keys_iterator_next (it))
        {
          std::string name = codes_bufr_keys_iterator_get_name (it);
          if (name == "unexpandedDescriptors")
            {
              data = true;
              continue;
            }
          if ((! data) || (name.find ("->") != std::string::npos))
            continue;
          if ((name[0] == '#') && (name.find ('#', 1) != std::string::npos))
            name = name.substr (name.find ('#', 1) + 1);
          if (seen[name]++ == 0)
            keys.push_back (name);
        }
      codes_bufr_keys_iterator_delete (it);

      for (const auto & key : keys)
        {
          char u[128] = "";
          size_t l = sizeof (u);
          codes_get_string (h, ("#1#" + key + "->units").c_str (), u, &l);
          printf ("  %-50s %6d  %s\n", key.c_str (), m.count (key), u);
        }
      codes_handle_delete (h);
      return;
    }
  fatal ("no message can be decoded (-v prints why; local tables are given with -D)");
}

void quietLog (const codes_context *, int, const char *)
{
}

// Put the directories dirs before the ecCodes definitions path
void setDefinitions (const std::vector<std::string> & dirs)
{
  codes_context * ctx = codes_context_get_default ();
  std::string path;
  for (const auto & d : dirs)
    {
      struct stat st;
      if ((stat (d.c_str (), &st) != 0) || (! S_ISDIR (st.st_mode)))
        fatal ("definitions directory not found: " + d);
      path += d + ":";
    }
  const char * cur = codes_definition_path (ctx);
  path += cur ? cur : "";
  codes_context_set_definitions_path (ctx, path.c_str ());
}

// Whether ecCodes is built with thread support ; unknown (true) before ecCodes 2.50
bool eccodesThreadSafe ()
{
#ifdef CODES_FEATURES_ENABLED
  char features[1024] = "";
  size_t length = sizeof (features);
  if (codes_get_features (features, &length, CODES_FEATURES_ENABLED) != 0)
    return true;
  return strstr (features, "ECCODES_THREADS") || strstr (features, "ECCODES_OMP_THREADS");
#else
  return true;
#endif
}

VarDef parseKey (const std::string & arg)
{
  // [NAME=][#RANK#]KEY
  std::string name, key = arg;
  size_t eq = arg.find ('=');
  if (eq != std::string::npos)
    {
      name = arg.substr (0, eq);
      key = arg.substr (eq + 1);
    }
  int rank = 1;
  if ((key.size () > 2) && (key[0] == '#'))
    {
      size_t end = key.find ('#', 1);
      if (end == std::string::npos)
        fatal ("bad key " + arg);
      rank = atoi (key.substr (1, end - 1).c_str ());
      key = key.substr (end + 1);
      if (rank < 1)
        fatal ("bad rank in " + arg);
    }
  if (name.empty ())
    name = rank > 1 ? key + "_" + std::to_string (rank) : key;
  return VarDef {name, key, rank - 1, 1, false, {}, "", -1};
}

void usage ()
{
  fprintf (stderr,
    "Usage: glgrib-bufr2nc [options] -o OUT.nc IN.bufr [IN.bufr ...]\n"
    "  -o, --output FILE      output netCDF file\n"
    "  -p, --preset NAME      preset (default: from the data category of the first message)\n"
    "  -k, --key [NAME=]KEY   add the key KEY (ecCodes name, possibly with a rank: #2#windSpeed)\n"
    "  -K, --keys-only        write only the keys given with -k\n"
    "  -a, --attribute ATTR   also write the attribute ATTR of every variable X (X->ATTR) as X_ATTR\n"
    "  -c, --category N       only messages of data category N\n"
    "  -j, --processes N      processes (default: number of cores)\n"
    "  -t, --threads N        OpenMP threads per process (default 1)\n"
    "      --list-presets     print the presets\n"
    "      --list-keys        print the keys of the first message\n"
    "  -D, --definitions DIR  look for ecCodes definitions (local tables) in DIR first\n"
    "  -v, --verbose          print the errors of ecCodes\n"
    "      --pod              print the manual (POD)\n");
}

}

int main (int argc, char * argv[])
{
  for (int i = 0; i < argc; i++)
    history += (i ? " " : "") + std::string (argv[i]);

  std::string output, presetName;
  std::vector<VarDef> extra;
  std::vector<std::string> definitions, attributes;
  bool keysOnly = false, listP = false, listK = false;
  int threads = 1, nproc = std::max (1L, sysconf (_SC_NPROCESSORS_ONLN));
  Layout lay;

  enum { LIST_PRESETS = 1000, LIST_KEYS, OPT_POD };
  static const struct option options[] =
  {
    {"output",       required_argument, nullptr, 'o'},
    {"preset",       required_argument, nullptr, 'p'},
    {"key",          required_argument, nullptr, 'k'},
    {"keys-only",    no_argument,       nullptr, 'K'},
    {"attribute",    required_argument, nullptr, 'a'},
    {"category",     required_argument, nullptr, 'c'},
    {"threads",      required_argument, nullptr, 't'},
    {"processes",    required_argument, nullptr, 'j'},
    {"list-presets", no_argument,       nullptr, LIST_PRESETS},
    {"list-keys",    no_argument,       nullptr, LIST_KEYS},
    {"definitions",  required_argument, nullptr, 'D'},
    {"verbose",      no_argument,       nullptr, 'v'},
    {"pod",          no_argument,       nullptr, OPT_POD},
    {"help",         no_argument,       nullptr, 'h'},
    {nullptr, 0, nullptr, 0},
  };

  int opt;
  while ((opt = getopt_long (argc, argv, "o:p:k:Ka:c:t:j:D:vh", options, nullptr)) != -1)
    switch (opt)
      {
        case 'o': output = optarg; break;
        case 'p': presetName = optarg; break;
        case 'k': extra.push_back (parseKey (optarg)); break;
        case 'K': keysOnly = true; break;
        case 'a': attributes.push_back (optarg); break;
        case 'c': lay.categories.push_back (atol (optarg)); break;
        case 't': threads = atoi (optarg); break;
        case 'j': nproc = std::max (1, atoi (optarg)); break;
        case 'D': definitions.push_back (optarg); break;
        case 'v': verbose = true; break;
        case LIST_PRESETS: listP = true; break;
        case LIST_KEYS: listK = true; break;
        case OPT_POD: printf ("%s", POD); return 0;
        case 'h': usage (); return 0;
        default: usage (); return 1;
      }

  auto all = presets ();

  if (listP)
    {
      listPresets (all);
      return 0;
    }

  std::vector<std::string> inputs (argv + optind, argv + argc);
  if (inputs.empty () || (output.empty () && ! listK))
    {
      usage ();
      return 1;
    }
  if (keysOnly && extra.empty ())
    fatal ("-K without -k");

  if (! definitions.empty ())
    setDefinitions (definitions);

  if (! verbose)
    codes_context_set_logging_proc (codes_context_get_default (), quietLog);
  if ((threads > 1) && (! eccodesThreadSafe ()))
    {
      fprintf (stderr, "glgrib-bufr2nc: ecCodes is built without thread support, using one thread per process\n");
      threads = 1;
    }
  omp_set_num_threads (std::max (1, threads));

  auto index = indexMessages (inputs);
  if (index.empty ())
    fatal ("no BUFR message found");

  if (listK)
    {
      listKeys (index, lay.categories);
      return 0;
    }

  resolveLayout (lay, all, presetName, extra, keysOnly, attributes, index);

  Chunk c = nproc > 1 ? decodeProcesses (lay, index, nproc) : decodeRange (lay, index, 0, index.size ());

  writeNetCDF (output, lay, c);

  printf ("%s: preset %s, %ld messages, %ld decoded, %ld skipped (other category or instrument), "
          "%ld not decoded, %zu observations\n",
          output.c_str (), lay.preset->name.c_str (), c.messages, c.decoded, c.skipped, c.failed, c.n);
  if ((c.failed > 0) && (! verbose))
    fprintf (stderr, "glgrib-bufr2nc: %ld messages not decoded: -v prints why; "
             "local tables are given with -D (see the manual)\n", c.failed);

  return 0;
}
