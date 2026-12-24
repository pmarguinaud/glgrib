#!/usr/bin/env perl

use strict;
use warnings;

use FileHandle;
use File::Temp qw (tempdir);
use Getopt::Long;
use POSIX qw (floor);
use Time::Local qw (timegm);

# Synthetic observations in CF netCDF files (as glgrib-bufr2nc writes them), for the tests of
# --geopoints : surface stations with three reports and a quality flag, soundings, a swath of
# brightness temperatures with three channels. The values are made up (smooth functions of the
# position), so that the files can be distributed with glgrib.

my $dir = 'share/glgrib/testdata/geopoints';

&GetOptions
(
  'dir=s' => \$dir,
) or die ("Usage: $0 [--dir DIR]\n");

# Reproducible pseudo-random numbers
my $seed = 12345;

sub rnd
{
  $seed = ($seed * 1103515245 + 12345) % 2147483648;
  return $seed / 2147483648;
}

sub fmt
{
  my ($v) = @_;
  return '_' unless (defined ($v));
  return sprintf ('%.2f', $v);
}

sub list
{
  my ($v, $f) = @_;
  $f //= \&fmt;
  my @l = map { $f->($_) } (@$v);
  my @line;
  while (my @w = splice (@l, 0, 10))
    {
      push (@line, '    ' . join (', ', @w));
    }
  return join (",\n", @line);
}

sub ncgen
{
  my ($cdl, $file) = @_;
  my $tmp = &tempdir (CLEANUP => 1);
  my $fh = 'FileHandle'->new (">$tmp/x.cdl") or die ("Cannot write $tmp/x.cdl: $!");
  $fh->print ($cdl);
  $fh->close ();
  system ('ncgen', '-k', 'nc4', '-o', $file, "$tmp/x.cdl")
    and die ("ncgen failed for $file");
  print "$file\n";
}

my $t0 = &timegm (0, 0, 6, 26, 1, 2023);   # 2023-02-26 06:00 UTC

# Temperature of a position (K), at the surface and at a pressure (Pa)
sub temperature
{
  my ($lon, $lat, $p) = @_;
  my $t = 288.0 - 0.6 * ($lat - 35.0) + 3.0 * sin ($lon / 5.0) + 2.0 * cos ($lat / 3.0);
  $t -= 6.5e-3 * 7000.0 * log (100000.0 / $p) if (defined ($p));
  return $t;
}

# Wind (direction where it comes from, degrees ; speed, m/s) from its components
sub wind
{
  my ($u, $v) = @_;
  my $ff = sqrt ($u * $u + $v * $v);
  my $dd = atan2 (- $u, - $v) * 180.0 / 3.14159265358979;
  $dd += 360.0 if ($dd < 0.0);
  return ($dd, $ff);
}

# Surface wind : a cyclone centred at 55N 5E, in a westerly flow
sub surfaceWind
{
  my ($lon, $lat) = @_;
  my $dx = ($lon - 5.0) * cos ($lat * 3.14159265358979 / 180.0);
  my $dy = $lat - 55.0;
  my $r = sqrt ($dx * $dx + $dy * $dy) + 1.0e-6;
  my $s = 22.0 * ($r / 6.0) * exp (1.0 - $r / 6.0);
  return &wind (6.0 - $s * $dy / $r, $s * $dx / $r);
}

# Wind aloft : a jet stream at 47N, strongest at 250 hPa
sub upperWind
{
  my ($lon, $lat, $p) = @_;
  my $l = log ($p / 25000.0);
  my $u = 5.0 + 55.0 * exp (- (($lat - 47.0) / 6.0) ** 2) * exp (- 2.0 * $l * $l);
  my $v = 12.0 * sin ($lon / 8.0) * exp (- $l * $l);
  return &wind ($u, $v);
}

# Surface stations : three reports (05:00, 06:00, 06:30), some missing ; flag 0 (good),
# 1 (doubtful), 2 (wrong : the value is off by 12 K)
{
  my (@time, @lat, @lon, @station, @t, @flag, @dd, @ff);
  my $id = 0;
  for (my $lat = 36.0; $lat <= 64.0; $lat += 1.25)
    {
      for (my $lon = -10.0; $lon <= 30.0; $lon += 1.25)
        {
          my $y = $lat + 0.8 * (&rnd () - 0.5);
          my $x = $lon + 0.8 * (&rnd () - 0.5);
          my $name = sprintf ('%05d', 10000 + $id++);
          for my $dt (-3600, 0, 1800)
            {
              next if (&rnd () < 0.15);
              my $v = &temperature ($x, $y) + $dt / 3600.0;
              my $r = &rnd ();
              my $f = $r < 0.05 ? 2 : ($r < 0.10 ? 1 : 0);
              $v += 12.0 if ($f == 2);
              push (@time, $t0 + $dt);
              push (@lat, $y);
              push (@lon, $x);
              push (@station, "\"$name\"");
              push (@t, $v);
              push (@flag, $f);
              my ($d, $s) = &surfaceWind ($x, $y);
              push (@dd, $d);
              push (@ff, $s);
            }
        }
    }
  my $n = scalar (@t);
  my $times = &list (\@time, sub { $_[0] });
  my $lats = &list (\@lat);
  my $lons = &list (\@lon);
  my $stations = &list (\@station, sub { $_[0] });
  my $ts = &list (\@t);
  my $flags = &list (\@flag, sub { $_[0] });
  my $dds = &list (\@dd);
  my $ffs = &list (\@ff);
  &ncgen (<< "CDL", "$dir/obs-surface.nc");
netcdf obs {
dimensions:
	obs = $n ;
variables:
	double time(obs) ;
		time:standard_name = "time" ;
		time:units = "seconds since 1970-01-01 00:00:00" ;
	float lat(obs) ;
		lat:standard_name = "latitude" ;
		lat:units = "degrees_north" ;
	float lon(obs) ;
		lon:standard_name = "longitude" ;
		lon:units = "degrees_east" ;
	string station(obs) ;
		station:long_name = "station identifier" ;
	float airTemperature(obs) ;
		airTemperature:long_name = "airTemperature" ;
		airTemperature:standard_name = "air_temperature" ;
		airTemperature:units = "K" ;
		airTemperature:coordinates = "time lat lon" ;
		airTemperature:ancillary_variables = "airTemperature_flag" ;
		airTemperature:_FillValue = 9.96921e+36f ;
	float airTemperature_flag(obs) ;
		airTemperature_flag:long_name = "airTemperature->flag" ;
		airTemperature_flag:units = "1" ;
		airTemperature_flag:comment = "synthetic quality flag: 0 good, 1 doubtful, 2 wrong" ;
		airTemperature_flag:_FillValue = 9.96921e+36f ;
	float windDirection(obs) ;
		windDirection:long_name = "windDirection" ;
		windDirection:standard_name = "wind_from_direction" ;
		windDirection:units = "degree" ;
		windDirection:coordinates = "time lat lon" ;
		windDirection:_FillValue = 9.96921e+36f ;
	float windSpeed(obs) ;
		windSpeed:long_name = "windSpeed" ;
		windSpeed:standard_name = "wind_speed" ;
		windSpeed:units = "m s-1" ;
		windSpeed:coordinates = "time lat lon" ;
		windSpeed:_FillValue = 9.96921e+36f ;

// global attributes:
		:Conventions = "CF-1.8" ;
		:featureType = "point" ;
		:title = "Synthetic surface observations (glgrib tests)" ;
data:
 time =
$times ;
 lat =
$lats ;
 lon =
$lons ;
 station =
$stations ;
 airTemperature =
$ts ;
 airTemperature_flag =
$flags ;
 windDirection =
$dds ;
 windSpeed =
$ffs ;
}
CDL
}

# Soundings : ten pressure levels
{
  my (@time, @lat, @lon, @station, @z, @t, @dd, @ff);
  my @p = (100000, 92500, 85000, 70000, 50000, 40000, 30000, 25000, 20000, 10000);
  my $id = 0;
  for (my $lat = 37.0; $lat <= 63.0; $lat += 4.0)
    {
      for (my $lon = -8.0; $lon <= 28.0; $lon += 4.5)
        {
          my $y = $lat + 1.5 * (&rnd () - 0.5);
          my $x = $lon + 1.5 * (&rnd () - 0.5);
          my $name = sprintf ('%05d', 20000 + $id++);
          for my $p (@p)
            {
              push (@time, $t0);
              push (@lat, $y);
              push (@lon, $x);
              push (@station, "\"$name\"");
              push (@z, $p);
              push (@t, &temperature ($x, $y, $p));
              my ($d, $s) = &upperWind ($x, $y, $p);
              push (@dd, $d);
              push (@ff, $s);
            }
        }
    }
  my $n = scalar (@t);
  my $times = &list (\@time, sub { $_[0] });
  my $lats = &list (\@lat);
  my $lons = &list (\@lon);
  my $stations = &list (\@station, sub { $_[0] });
  my $zs = &list (\@z, sub { $_[0] });
  my $ts = &list (\@t);
  my $dds = &list (\@dd);
  my $ffs = &list (\@ff);
  &ncgen (<< "CDL", "$dir/obs-temp.nc");
netcdf obs {
dimensions:
	obs = $n ;
variables:
	double time(obs) ;
		time:standard_name = "time" ;
		time:units = "seconds since 1970-01-01 00:00:00" ;
	float lat(obs) ;
		lat:standard_name = "latitude" ;
		lat:units = "degrees_north" ;
	float lon(obs) ;
		lon:standard_name = "longitude" ;
		lon:units = "degrees_east" ;
	float z(obs) ;
		z:long_name = "pressure" ;
		z:standard_name = "air_pressure" ;
		z:units = "Pa" ;
		z:axis = "Z" ;
		z:positive = "down" ;
	string station(obs) ;
		station:long_name = "station identifier" ;
	float airTemperature(obs) ;
		airTemperature:long_name = "airTemperature" ;
		airTemperature:standard_name = "air_temperature" ;
		airTemperature:units = "K" ;
		airTemperature:coordinates = "time lat lon z" ;
		airTemperature:_FillValue = 9.96921e+36f ;
	float windDirection(obs) ;
		windDirection:long_name = "windDirection" ;
		windDirection:standard_name = "wind_from_direction" ;
		windDirection:units = "degree" ;
		windDirection:coordinates = "time lat lon z" ;
		windDirection:_FillValue = 9.96921e+36f ;
	float windSpeed(obs) ;
		windSpeed:long_name = "windSpeed" ;
		windSpeed:standard_name = "wind_speed" ;
		windSpeed:units = "m s-1" ;
		windSpeed:coordinates = "time lat lon z" ;
		windSpeed:_FillValue = 9.96921e+36f ;

// global attributes:
		:Conventions = "CF-1.8" ;
		:featureType = "point" ;
		:title = "Synthetic soundings (glgrib tests)" ;
data:
 time =
$times ;
 lat =
$lats ;
 lon =
$lons ;
 z =
$zs ;
 station =
$stations ;
 airTemperature =
$ts ;
 windDirection =
$dds ;
 windSpeed =
$ffs ;
}
CDL
}

# A swath : 30 fields of view across, every 50 km along a track ; brightness temperatures of
# channels 1, 5 and 8
{
  my (@time, @lat, @lon, @bt);
  my @channel = (1, 5, 8);
  my $r = 6371.229;
  for my $i (0 .. 99)
    {
      # Track from 30N 20W to the north-east
      my $lat0 = 30.0 + $i * 50.0 / $r * 180.0 / 3.14159265 * 0.8;
      my $lon0 = -20.0 + $i * 50.0 / $r * 180.0 / 3.14159265 * 0.6 / cos ($lat0 * 3.14159265 / 180.0);
      for my $j (-15 .. 14)
        {
          my $d = ($j + 0.5) * 50.0 / $r * 180.0 / 3.14159265;
          my $y = $lat0 - 0.6 * $d;
          my $x = $lon0 + 0.8 * $d / cos ($y * 3.14159265 / 180.0);
          push (@time, $t0 + $i * 7);
          push (@lat, $y);
          push (@lon, $x);
          my $t = &temperature ($x, $y);
          push (@bt, $t - 5.0, $t - 30.0 + 0.5 * $j, $t - 55.0 + 4.0 * sin ($i / 10.0));
        }
    }
  my $n = scalar (@time);
  my $times = &list (\@time, sub { $_[0] });
  my $lats = &list (\@lat);
  my $lons = &list (\@lon);
  my $bts = &list (\@bt);
  my $channels = join (', ', @channel);
  &ncgen (<< "CDL", "$dir/obs-radiance.nc");
netcdf obs {
dimensions:
	obs = $n ;
	channel = 3 ;
variables:
	double time(obs) ;
		time:standard_name = "time" ;
		time:units = "seconds since 1970-01-01 00:00:00" ;
	float lat(obs) ;
		lat:standard_name = "latitude" ;
		lat:units = "degrees_north" ;
	float lon(obs) ;
		lon:standard_name = "longitude" ;
		lon:units = "degrees_east" ;
	int channel(channel) ;
		channel:long_name = "channel number" ;
	float brightnessTemperature(obs, channel) ;
		brightnessTemperature:long_name = "brightnessTemperature" ;
		brightnessTemperature:standard_name = "brightness_temperature" ;
		brightnessTemperature:units = "K" ;
		brightnessTemperature:coordinates = "time lat lon" ;
		brightnessTemperature:_FillValue = 9.96921e+36f ;

// global attributes:
		:Conventions = "CF-1.8" ;
		:featureType = "point" ;
		:title = "Synthetic swath of brightness temperatures (glgrib tests)" ;
data:
 time =
$times ;
 lat =
$lats ;
 lon =
$lons ;
 channel = $channels ;
 brightnessTemperature =
$bts ;
}
CDL
}

# Ocean profiles : seven depths ; times in hours (another CF time unit), depth positive down
{
  my (@time, @lat, @lon, @station, @z, @t, @s);
  my @d = (0, 10, 50, 100, 200, 500, 1000);
  my $id = 0;
  for (my $lat = 30.0; $lat <= 60.0; $lat += 2.5)
    {
      for (my $lon = -40.0; $lon <= -8.0; $lon += 3.0)
        {
          next if (&rnd () < 0.3);
          my $y = $lat + 2.0 * (&rnd () - 0.5);
          my $x = $lon + 2.0 * (&rnd () - 0.5);
          my $name = sprintf ('%07d', 6900000 + $id++);
          my $sst = 273.15 + 26.0 - 0.6 * ($y - 30.0) + 1.5 * sin ($x / 4.0);
          for my $d (@d)
            {
              push (@time, ($t0 - &timegm (0, 0, 0, 1, 0, 2023)) / 3600.0 + int (24 * &rnd ()) - 12);
              push (@lat, $y);
              push (@lon, $x);
              push (@station, "\"$name\"");
              push (@z, $d);
              push (@t, 277.15 + ($sst - 277.15) * exp (- $d / 300.0));
              push (@s, 35.0 + 0.8 * exp (- $d / 500.0) * cos ($y / 5.0));
            }
        }
    }
  my $n = scalar (@t);
  my $times = &list (\@time, sub { $_[0] });
  my $lats = &list (\@lat);
  my $lons = &list (\@lon);
  my $stations = &list (\@station, sub { $_[0] });
  my $zs = &list (\@z, sub { $_[0] });
  my $ts = &list (\@t);
  my $ss = &list (\@s);
  &ncgen (<< "CDL", "$dir/obs-ocean.nc");
netcdf obs {
dimensions:
	obs = $n ;
variables:
	double time(obs) ;
		time:standard_name = "time" ;
		time:units = "hours since 2023-01-01 00:00:00" ;
	float lat(obs) ;
		lat:standard_name = "latitude" ;
		lat:units = "degrees_north" ;
	float lon(obs) ;
		lon:standard_name = "longitude" ;
		lon:units = "degrees_east" ;
	float z(obs) ;
		z:long_name = "depthBelowWaterSurface" ;
		z:standard_name = "depth" ;
		z:units = "m" ;
		z:axis = "Z" ;
		z:positive = "down" ;
	string station(obs) ;
		station:long_name = "station identifier" ;
	float oceanographicWaterTemperature(obs) ;
		oceanographicWaterTemperature:long_name = "oceanographicWaterTemperature" ;
		oceanographicWaterTemperature:standard_name = "sea_water_temperature" ;
		oceanographicWaterTemperature:units = "K" ;
		oceanographicWaterTemperature:coordinates = "time lat lon z" ;
		oceanographicWaterTemperature:_FillValue = 9.96921e+36f ;
	float salinity(obs) ;
		salinity:long_name = "salinity" ;
		salinity:standard_name = "sea_water_salinity" ;
		salinity:units = "1e-3" ;
		salinity:coordinates = "time lat lon z" ;
		salinity:_FillValue = 9.96921e+36f ;

// global attributes:
		:Conventions = "CF-1.8" ;
		:featureType = "point" ;
		:title = "Synthetic ocean profiles (glgrib tests)" ;
data:
 time =
$times ;
 lat =
$lats ;
 lon =
$lons ;
 z =
$zs ;
 station =
$stations ;
 oceanographicWaterTemperature =
$ts ;
 salinity =
$ss ;
}
CDL
}

# Tracks (B5) : drifting radiosondes, aircraft, drifting buoys, radio occultations

# Wind aloft (u, v ; m/s) at a pressure, as upperWind
sub upperUV
{
  my ($lon, $lat, $p) = @_;
  my $l = log ($p / 25000.0);
  my $u = 5.0 + 55.0 * exp (- (($lat - 47.0) / 6.0) ** 2) * exp (- 2.0 * $l * $l);
  my $v = 12.0 * sin ($lon / 8.0) * exp (- $l * $l);
  return ($u, $v);
}

# Standard atmosphere : pressure (Pa) of a height (m)
sub pressureOfHeight
{
  my ($h) = @_;
  return 101325.0 * (1.0 - $h / 44330.77) ** (1.0 / 0.190263);
}

# Temperature (K) at a height (m) : 6.5 K/km up to 11 km, constant up to 20 km, then +1 K/km
sub temperatureAt
{
  my ($lon, $lat, $h) = @_;
  my $t = &temperature ($lon, $lat) - 6.5e-3 * ($h < 11000.0 ? $h : 11000.0);
  $t += 1.0e-3 * ($h - 20000.0) if ($h > 20000.0);
  return $t;
}

# A file of observations : variables (name, type, values, attributes), one dimension obs
sub obsFile
{
  my ($file, $title, @var) = @_;
  my $n = scalar (@{ $var[0][2] });
  my ($decl, $data) = ('', '');
  for my $v (@var)
    {
      my ($name, $type, $values, $attr) = @$v;
      # CDL : a name starting with a digit is escaped
      $name = "\\$name" if ($name =~ m/^\d/o);
      $decl .= "\t$type $name(obs) ;\n";
      for my $a (@$attr)
        {
          my ($k, $x) = @$a;
          $decl .= "\t\t$name:$k = " . ($x =~ m/^[-+0-9.e]+f?$/o ? $x : "\"$x\"") . " ;\n";
        }
      my $f = ($type eq 'string') ? sub { "\"$_[0]\"" } : (($type eq 'double') ? sub { $_[0] } : undef);
      $f = sub { $_[0] // '_' } if ($type eq 'int');
      $data .= " $name =\n" . &list ($values, $f) . " ;\n";
    }
  &ncgen (<< "CDL", $file);
netcdf obs {
dimensions:
	obs = $n ;
variables:
$decl
// global attributes:
		:Conventions = "CF-1.8" ;
		:featureType = "point" ;
		:title = "$title" ;
data:
$data}
CDL
}

my @time_attr = (['standard_name', 'time'], ['units', 'seconds since 1970-01-01 00:00:00'], ['calendar', 'standard']);
my @lat_attr = (['standard_name', 'latitude'], ['units', 'degrees_north']);
my @lon_attr = (['standard_name', 'longitude'], ['units', 'degrees_east']);
my @fill = (['_FillValue', '9.96921e+36f']);

# Radiosondes : launched at 11:00, rising at 5 m/s, drifting with the wind ; one report every
# 30 s up to 20 hPa (the time and the position of each level, as BUFR 3 09 052)
{
  my (@time, @lat, @lon, @station, @z, @t, @dd, @ff);
  my $id = 0;
  for (my $lat = 39.0; $lat <= 63.0; $lat += 8.0)
    {
      for (my $lon = -6.0; $lon <= 26.0; $lon += 8.0)
        {
          my ($x, $y) = ($lon, $lat);
          my $name = sprintf ('%05d', 30000 + $id++);
          for (my $s = 0; ; $s += 30)
            {
              my $h = 100.0 + 5.0 * $s;
              my $p = &pressureOfHeight ($h);
              last if ($p < 2000.0);
              push (@time, $t0 + 5 * 3600 + $s);
              push (@lat, $y);
              push (@lon, $x);
              push (@station, $name);
              push (@z, sprintf ('%.0f', $p));
              push (@t, &temperatureAt ($x, $y, $h));
              my ($u, $v) = &upperUV ($x, $y, $p);
              my ($d, $f) = &wind ($u, $v);
              push (@dd, $d);
              push (@ff, $f);
              $x += 30.0 * $u / (111200.0 * cos ($y * 3.14159265358979 / 180.0));
              $y += 30.0 * $v / 111200.0;
            }
        }
    }
  &obsFile
  (
    "$dir/obs-sonde.nc", 'Synthetic drifting radiosondes (glgrib tests)',
    ['time', 'double', \@time, \@time_attr],
    ['lat', 'float', \@lat, \@lat_attr],
    ['lon', 'float', \@lon, \@lon_attr],
    ['z', 'float', \@z, [['long_name', 'pressure'], ['standard_name', 'air_pressure'], ['units', 'Pa'], ['axis', 'Z'], ['positive', 'down']]],
    ['station', 'string', \@station, [['long_name', 'station identifier']]],
    ['airTemperature', 'float', \@t, [['long_name', 'airTemperature'], ['standard_name', 'air_temperature'], ['units', 'K'], ['coordinates', 'time lat lon z'], @fill]],
    ['windDirection', 'float', \@dd, [['long_name', 'windDirection'], ['standard_name', 'wind_from_direction'], ['units', 'degree'], @fill]],
    ['windSpeed', 'float', \@ff, [['long_name', 'windSpeed'], ['standard_name', 'wind_speed'], ['units', 'm s-1'], @fill]],
  );
}

# Aircraft : twelve flights between airports, cruising at 11 km, 230 m/s ; one report a minute
{
  my %airport =
  (
    LFPG => [2.55, 49.01], EGLL => [-0.45, 51.47], EDDF => [8.57, 50.03], LEMD => [-3.57, 40.47],
    LIRF => [12.25, 41.80], EHAM => [4.76, 52.31], ESSA => [17.92, 59.65], LGAV => [23.94, 37.94],
    LPPT => [-9.13, 38.77], EPWA => [20.97, 52.17], LTFM => [28.81, 40.98], ENGM => [11.10, 60.19],
  );
  my @flight = qw (LFPG-LGAV EGLL-LTFM LEMD-ESSA LPPT-EPWA EHAM-LIRF ENGM-LEMD EDDF-LPPT LIRF-EGLL
                   LGAV-EHAM ESSA-LFPG EPWA-LEMD LTFM-ENGM);
  my (@time, @lat, @lon, @id, @h, @t, @dd, @ff);
  my $k = 0;
  for my $f (@flight)
    {
      my ($a, $b) = map { $airport{$_} } split (m/-/o, $f);
      my $c = cos (($a->[1] + $b->[1]) * 3.14159265358979 / 360.0);
      my $dist = 111200.0 * sqrt ((($b->[0] - $a->[0]) * $c) ** 2 + ($b->[1] - $a->[1]) ** 2);
      my $duration = $dist / 230.0;
      my $name = sprintf ('MF%03d', ++$k);
      for (my $s = 0; $s <= $duration; $s += 60)
        {
          my $r = $s / $duration;
          my $x = $a->[0] + $r * ($b->[0] - $a->[0]);
          my $y = $a->[1] + $r * ($b->[1] - $a->[1]);
          my $edge = 230.0 * ($s < $duration - $s ? $s : $duration - $s);
          my $alt = 11000.0 * ($edge < 200000.0 ? $edge / 200000.0 : 1.0);
          push (@time, $t0 - 3600 + 420 * $k + $s);
          push (@lat, $y);
          push (@lon, $x);
          push (@id, $name);
          push (@h, sprintf ('%.0f', $alt));
          push (@t, &temperatureAt ($x, $y, $alt));
          my ($d, $v) = &wind (&upperUV ($x, $y, &pressureOfHeight ($alt)));
          push (@dd, $d);
          push (@ff, $v);
        }
    }
  &obsFile
  (
    "$dir/obs-aircraft.nc", 'Synthetic aircraft reports (glgrib tests)',
    ['time', 'double', \@time, \@time_attr],
    ['lat', 'float', \@lat, \@lat_attr],
    ['lon', 'float', \@lon, \@lon_attr],
    ['z', 'float', \@h, [['long_name', 'flightLevel'], ['standard_name', 'altitude'], ['units', 'm'], ['axis', 'Z'], ['positive', 'up']]],
    ['flight', 'string', \@id, [['long_name', 'aircraft flight number']]],
    ['airTemperature', 'float', \@t, [['long_name', 'airTemperature'], ['standard_name', 'air_temperature'], ['units', 'K'], ['coordinates', 'time lat lon z'], @fill]],
    ['windDirection', 'float', \@dd, [['long_name', 'windDirection'], ['standard_name', 'wind_from_direction'], ['units', 'degree'], @fill]],
    ['windSpeed', 'float', \@ff, [['long_name', 'windSpeed'], ['standard_name', 'wind_speed'], ['units', 'm s-1'], @fill]],
  );
}

# Drifting buoys : twenty days, a report every six hours ; a mean drift and eddies of 60 km ;
# buoy 6200003 silent for four days
{
  my (@time, @lat, @lon, @station, @sst);
  my $id = 0;
  for (my $lat = 40.0; $lat <= 56.0; $lat += 8.0)
    {
      for (my $lon = -40.0; $lon <= -16.0; $lon += 6.0)
        {
          my $name = sprintf ('%07d', 6200000 + $id++);
          my $phi = 0.7 * $id;
          my $period = (3.0 + 0.4 * ($id % 4)) * 86400.0;
          for (my $s = 0; $s <= 20 * 86400; $s += 6 * 3600)
            {
              next if (($name eq '6200003') && ($s > 8 * 86400) && ($s < 12 * 86400));
              my $w = 2.0 * 3.14159265358979 * $s / $period;
              my $dx = 0.12 * $s + 30000.0 * (cos ($w + $phi) - cos ($phi));
              my $dy = 0.04 * $s + 30000.0 * (sin ($w + $phi) - sin ($phi));
              my $y = $lat + $dy / 111200.0;
              my $x = $lon + $dx / (111200.0 * cos ($y * 3.14159265358979 / 180.0));
              push (@time, $t0 - 20 * 86400 + $s);
              push (@lat, $y);
              push (@lon, $x);
              push (@station, $name);
              push (@sst, 273.15 + 26.0 - 0.6 * ($y - 30.0) + 1.5 * sin ($x / 4.0) + 0.5 * sin ($s / 86400.0));
            }
        }
    }
  &obsFile
  (
    "$dir/obs-buoy.nc", 'Synthetic drifting buoys (glgrib tests)',
    ['time', 'double', \@time, \@time_attr],
    ['lat', 'float', \@lat, \@lat_attr],
    ['lon', 'float', \@lon, \@lon_attr],
    ['station', 'string', \@station, [['long_name', 'station identifier']]],
    ['seaSurfaceTemperature', 'float', \@sst, [['long_name', 'seaSurfaceTemperature'], ['standard_name', 'sea_surface_temperature'], ['units', 'K'], ['coordinates', 'time lat lon'], @fill]],
  );
}

# Radio occultations : the tangent point moves by about 300 km from 0 to 40 km ; temperature
# every 500 m
{
  my (@time, @lat, @lon, @station, @h, @t);
  for my $k (0 .. 11)
    {
      my $y0 = 36.0 + 2.2 * $k;
      my $x0 = -10.0 + 3.1 * $k;
      my $az = 0.9 * $k;
      my $name = sprintf ('RO%02d', $k + 1);
      for (my $alt = 0.0; $alt <= 40000.0; $alt += 500.0)
        {
          my $r = $alt / 40000.0;
          my $y = $y0 + 2.7 * $r * cos ($az);
          my $x = $x0 + 2.7 * $r * sin ($az) / cos ($y * 3.14159265358979 / 180.0);
          push (@time, $t0 + 600 * $k + $r * 120);
          push (@lat, $y);
          push (@lon, $x);
          push (@station, $name);
          push (@h, $alt);
          push (@t, &temperatureAt ($x, $y, $alt));
        }
    }
  &obsFile
  (
    "$dir/obs-gnssro.nc", 'Synthetic radio occultations (glgrib tests)',
    ['time', 'double', \@time, \@time_attr],
    ['lat', 'float', \@lat, \@lat_attr],
    ['lon', 'float', \@lon, \@lon_attr],
    ['z', 'float', \@h, [['long_name', 'height'], ['standard_name', 'height'], ['units', 'm'], ['axis', 'Z'], ['positive', 'up']]],
    ['station', 'string', \@station, [['long_name', 'occultation identifier']]],
    ['airTemperature', 'float', \@t, [['long_name', 'airTemperature'], ['standard_name', 'air_temperature'], ['units', 'K'], ['coordinates', 'time lat lon z'], @fill]],
  );
}

# Model fields (B6, observation minus model) : GRIB2 on a 0.5 degree grid over Europe, valid at
# 06:00 ; the truth of the observations minus a bias, so that O - B shows the bias (and the
# observations 12 K too warm)
sub gribField
{
  my ($file, $sample, $set, $f) = @_;
  my @v;
  for (my $lat = 70.0; $lat >= 30.0 - 1e-6; $lat -= 0.5)
    {
      for (my $lon = -20.0; $lon <= 40.0 + 1e-6; $lon += 0.5)
        {
          push (@v, sprintf ('%.3f', $f->($lon, $lat)));
        }
    }
  my $values = join (",\n", map { join (', ', @v[$_ * 11 .. $_ * 11 + 10]) } (0 .. scalar (@v) / 11 - 1));
  my $tmp = &tempdir (CLEANUP => 1);
  my $fh = 'FileHandle'->new (">$tmp/rules") or die ("Cannot write $tmp/rules: $!");
  $fh->print (<< "RULES");
set dataDate = 20230226;
set dataTime = 600;
$set
set Ni = 121;
set Nj = 81;
set latitudeOfFirstGridPointInDegrees = 70;
set longitudeOfFirstGridPointInDegrees = -20;
set latitudeOfLastGridPointInDegrees = 30;
set longitudeOfLastGridPointInDegrees = 40;
set iDirectionIncrementInDegrees = 0.5;
set jDirectionIncrementInDegrees = 0.5;
set packingType = "grid_simple";
set bitsPerValue = 16;
set values = {
$values
};
write "$file";
RULES
  $fh->close ();
  my $samples = `codes_info -s`;
  chomp ($samples);
  system ('grib_filter', "$tmp/rules", "$samples/$sample") and die ("grib_filter failed for $file");
  print "$file\n";
}

# Bias of the model at the surface (K) : too cold in the north west, too warm in the south east
sub surfaceBias
{
  my ($lon, $lat) = @_;
  return 2.0 * sin (($lon - 5.0) / 7.0) * cos (($lat - 50.0) / 5.0);
}

&gribField
(
  "$dir/model-t2m.grib2", 'regular_ll_sfc_grib2.tmpl',
  'set shortName = "2t";',
  sub { &temperature ($_[0], $_[1]) - &surfaceBias ($_[0], $_[1]) },
);

&gribField
(
  "$dir/model-t500.grib2", 'regular_ll_pl_grib2.tmpl',
  "set shortName = \"t\";\nset typeOfLevel = \"isobaricInhPa\";\nset level = 500;",
  sub { &temperature ($_[0], $_[1], 50000.0) - 1.2 * cos ($_[0] / 8.0) },
);

# SYNOP reports for station plots (B4) : one report at 06:00 from stations every 1.5 degrees ;
# a low at 55N 5E moving east (pressure falling ahead of it), rain and snow near its centre,
# showers behind it, a high over the Balkans with clear skies, fog and haze, thunderstorms
# in the south
sub mslp
{
  my ($lon, $lat) = @_;
  my $dx = ($lon - 5.0) * cos ($lat * 3.14159265358979 / 180.0);
  my $dy = $lat - 55.0;
  my $r2 = $dx * $dx + $dy * $dy;
  return 101300.0 - 2800.0 * exp (- $r2 / 49.0) + 1400.0 * exp (- (($lon - 25.0) ** 2 + ($lat - 42.0) ** 2) / 80.0);
}

{
  my (@time, @lat, @lon, @station, @t, @td, @p, @dp, @dd, @ff, @ww, @n, @vis, @a);
  my $id = 0;
  for (my $lat = 36.0; $lat <= 64.0; $lat += 1.5)
    {
      for (my $lon = -10.0; $lon <= 30.0; $lon += 1.5)
        {
          my $y = $lat + 0.9 * (&rnd () - 0.5);
          my $x = $lon + 0.9 * (&rnd () - 0.5);
          next if (&rnd () < 0.1);
          push (@time, $t0);
          push (@lat, $y);
          push (@lon, $x);
          push (@station, sprintf ('%05d', 50000 + $id++));

          my $dx = ($x - 5.0) * cos ($y * 3.14159265358979 / 180.0);
          my $dy = $y - 55.0;
          my $r = sqrt ($dx * $dx + $dy * $dy);
          my $high = exp (- (($x - 25.0) ** 2 + ($y - 42.0) ** 2) / 80.0);
          my $temp = &temperature ($x, $y);
          my $cold = $temp < 275.0;

          # Weather, cloud cover (octas), dew point spread, visibility
          my ($w, $o, $spread, $v);
          my $u = &rnd ();
          if ($r < 3.0)
            {
              ($w, $o, $spread, $v) = ($cold ? ($u < 0.5 ? 73 : 75) : ($u < 0.5 ? 63 : 65), 8, 0.5, 1500.0 + 3000.0 * &rnd ());
            }
          elsif (($r < 7.0) && ($dx > 0.0) && ($dy > -2.0))
            {
              ($w, $o, $spread, $v) = ($cold ? 71 : 61, 7 + int (2.0 * &rnd ()), 1.0, 4000.0 + 6000.0 * &rnd ());
            }
          elsif (($r < 7.0) && ($dx > 0.0))
            {
              ($w, $o, $spread, $v) = ($u < 0.6 ? 51 : 2, 7, 1.0, 3000.0 + 4000.0 * &rnd ());
            }
          elsif (($r < 9.0) && ($dx <= 0.0))
            {
              ($w, $o, $spread, $v) = ($u < 0.5 ? ($cold ? 85 : ($u < 0.25 ? 80 : 81)) : 2, 3 + int (4.0 * &rnd ()), 3.0, 20000.0 + 20000.0 * &rnd ());
            }
          elsif ($high > 0.4)
            {
              if ($u < 0.15)
                {
                  ($w, $o, $spread, $v) = (45, 9, 0.2, 150.0 + 250.0 * &rnd ());
                }
              elsif ($u < 0.3)
                {
                  ($w, $o, $spread, $v) = (10, 1, 1.5, 2000.0 + 2000.0 * &rnd ());
                }
              elsif ($u < 0.4)
                {
                  ($w, $o, $spread, $v) = (5, 0, 6.0, 6000.0 + 3000.0 * &rnd ());
                }
              else
                {
                  ($w, $o, $spread, $v) = (0, int (2.0 * &rnd ()), 8.0, 30000.0 + 20000.0 * &rnd ());
                }
            }
          elsif (($y < 44.0) && ($u < 0.12))
            {
              ($w, $o, $spread, $v) = (95, 6 + int (3.0 * &rnd ()), 2.0, 5000.0 + 5000.0 * &rnd ());
            }
          else
            {
              ($w, $o, $spread, $v) = (int (3.0 * &rnd ()), 2 + int (4.0 * &rnd ()), 3.0 + 3.0 * &rnd (), 15000.0 + 25000.0 * &rnd ());
            }

          push (@t, $temp + 0.5 * (&rnd () - 0.5));
          push (@td, $temp - $spread - 0.5 * &rnd ());
          push (@ww, $w);
          push (@n, (&rnd () < 0.04) ? undef : (($o == 9) ? 113 : sprintf ('%.0f', 12.5 * $o)));
          push (@vis, sprintf ('%.0f', $v));

          # Pressure (some stations without), its change in 3 hours : the low came from the west
          my $pr = &mslp ($x, $y) + 30.0 * (&rnd () - 0.5);
          push (@p, (&rnd () < 0.05) ? undef : $pr);
          push (@dp, $pr - &mslp ($x + 1.2, $y));

          # Characteristic of the tendency (code table 0200) : rising (1, 2, 3), steady (4),
          # falling (6, 7, 8), from the change and the station number (no random number, so that
          # the other values do not change)
          my $k = $id % 3;
          push (@a, $dp[-1] > 50.0 ? (1, 2, 3)[$k] : ($dp[-1] < -50.0 ? (6, 7, 8)[$k] : 4));

          # Wind, calm at some stations of the high
          my ($d, $f) = &surfaceWind ($x, $y);
          $f *= 0.4 if ($high > 0.4);
          $f = 0.0 if (($high > 0.4) && (&rnd () < 0.3));
          push (@dd, $d + 20.0 * (&rnd () - 0.5));
          push (@ff, $f);
        }
    }

  &obsFile
  (
    "$dir/obs-synop.nc", 'synthetic SYNOP reports for station plots',
    ['time', 'double', \@time, \@time_attr],
    ['lat', 'float', \@lat, \@lat_attr],
    ['lon', 'float', \@lon, \@lon_attr],
    ['station', 'string', \@station, [['long_name', 'station identifier'], ['cf_role', 'timeseries_id']]],
    ['airTemperature', 'float', \@t, [['standard_name', 'air_temperature'], ['units', 'K'], @fill]],
    ['dewpointTemperature', 'float', \@td, [['standard_name', 'dew_point_temperature'], ['units', 'K'], @fill]],
    ['pressureReducedToMeanSeaLevel', 'float', \@p, [['standard_name', 'air_pressure_at_mean_sea_level'], ['units', 'Pa'], @fill]],
    ['3HourPressureChange', 'float', \@dp, [['standard_name', 'tendency_of_air_pressure'], ['long_name', 'pressure change in 3 hours'], ['units', 'Pa'], @fill]],
    ['characteristicOfPressureTendency', 'int', \@a, [['long_name', 'characteristic of pressure tendency (WMO code table 0200)'], ['_FillValue', '-2147483647']]],
    ['windDirection', 'float', \@dd, [['standard_name', 'wind_from_direction'], ['units', 'degree'], @fill]],
    ['windSpeed', 'float', \@ff, [['standard_name', 'wind_speed'], ['units', 'm s-1'], @fill]],
    ['presentWeather', 'int', \@ww, [['long_name', 'present weather (WMO code table 4677)'], ['_FillValue', '-2147483647']]],
    ['cloudCoverTotal', 'float', \@n, [['standard_name', 'cloud_area_fraction'], ['units', '%'], @fill]],
    ['horizontalVisibility', 'float', \@vis, [['standard_name', 'visibility_in_air'], ['units', 'm'], @fill]],
  );
}

# Model pressure at mean sea level, valid at 06:00, for the station plots
&gribField
(
  "$dir/model-mslp.grib2", 'regular_ll_sfc_grib2.tmpl',
  "set shortName = \"msl\";",
  sub { &mslp ($_[0], $_[1]) },
);

# The present weather symbols : codes 0 to 99 on a grid of 10 x 10 stations (code 10 * i + j
# in row i, column j), cloud cover 0 to 8 and obscured, the 9 characteristics of the tendency
{
  my (@time, @lat, @lon, @station, @ww, @n, @a, @dp);
  for my $i (0 .. 9)
    {
      for my $j (0 .. 9)
        {
          push (@time, $t0);
          push (@lat, 50.0 - 2.0 * $i);
          push (@lon, 2.5 * $j);
          push (@station, sprintf ('%05d', 60000 + 10 * $i + $j));
          push (@ww, 10 * $i + $j);
          push (@n, ($j == 9) ? 113 : sprintf ('%.0f', 12.5 * $j));
          push (@a, $j % 9);
          push (@dp, 10 * $j);
        }
    }

  &obsFile
  (
    "$dir/obs-ww.nc", 'present weather codes 0 to 99, one station each',
    ['time', 'double', \@time, \@time_attr],
    ['lat', 'float', \@lat, \@lat_attr],
    ['lon', 'float', \@lon, \@lon_attr],
    ['station', 'string', \@station, [['long_name', 'station identifier'], ['cf_role', 'timeseries_id']]],
    ['presentWeather', 'int', \@ww, [['long_name', 'present weather (WMO code table 4677)'], ['_FillValue', '-2147483647']]],
    ['code', 'float', \@ww, [['long_name', 'present weather code (the label)'], @fill]],
    ['cloudCoverTotal', 'float', \@n, [['standard_name', 'cloud_area_fraction'], ['units', '%'], @fill]],
    ['3HourPressureChange', 'float', \@dp, [['standard_name', 'tendency_of_air_pressure'], ['units', 'Pa'], @fill]],
    ['characteristicOfPressureTendency', 'int', \@a, [['long_name', 'characteristic of pressure tendency (WMO code table 0200)'], ['_FillValue', '-2147483647']]],
  );
}
