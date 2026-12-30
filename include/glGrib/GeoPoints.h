#pragma once

#include "glGrib/Points.h"
#include "glGrib/View.h"
#include "glGrib/Options.h"
#include "glGrib/String.h"
#include "glGrib/Field.h"
#include <string>
#include <vector>
#include <memory>
#include <string>
#include <vector>
#include "glGrib/String.h"


namespace glGrib
{

// Wind at the observations : arrows or barbs (program VECTOR), thinned on the screen
class GeoWinds
{
public:
  GeoWinds () : VAID (this) { }
  void setup (const OptionsGeoPoints &, const std::vector<float> &, const std::vector<float> &,
              const std::vector<float> &, const std::vector<float> &, const std::vector<float> &,
              const std::vector<float> &);
  void render (const View &, const OptionsLight &) const;
  void setupVertexAttributes () const;
  bool isReady () const { return ready; }
  // Winds coloured by their speed, or by the variable wind.color.var
  bool usePalette () const;
  const Palette & getPalette () const { return palette; }
  float getMaxSpeed () const { return nmax; }
  // Station plots : the winds drawn are those of the stations drawn (mask : one flag per
  // observation, set again when the view changes), instead of the thinning of the winds
  void setMask (const std::vector<char> * m) { mask = m; }
private:
  OptionsGeoPoints opts;
  bool ready = false;
  // Every wind : position (degrees), speed, direction (where the wind goes, degrees from east)
  std::vector<float> lon, lat, n, d, h;
  std::vector<float> c;                    // Value of the colour (wind.color.var), or nothing
  float cmin = 0.0f, cmax = 0.0f;
  Palette palette;
  std::vector<int> idx;                    // Observation of each wind
  const std::vector<char> * mask = nullptr;
  float nmax = 0.0f;
  // Winds drawn : lon, lat (radians) ; speed, direction packed as by FieldVector ; computed
  // again when the view changes
  void thin (const View &) const;
  mutable glm::mat4 thinMVP = glm::mat4 (0.0f);
  mutable int thinWidth = -1, thinHeight = -1;
  mutable int nkept = 0;
  mutable OpenGLBufferPtr<float> buffer_ll, buffer_n, buffer_d, buffer_h, buffer_c;
  // Filled arrow heads of FieldVector, kinds 1 and 2
  OpenGLElements elements {{2, 1, 6, 2, 3, 4}, {0, 2, 1}};
  mutable OpenGLVertexArray<GeoWinds> VAID;
  friend class OpenGLVertexArray<GeoWinds>;
};

// Station plots : values around each station, the cloud cover in a circle (program STATION) ;
// stations closer than station.thin pixels to a station drawn are left out, again when the
// view changes
class GeoStations
{
public:
  GeoStations () : VAID (this) { }
  // Elements written around the station
  enum { TEMPERATURE, DEWPOINT, WEATHER, PRESSURE, TENDENCY, VISIBILITY, CHARACTERISTIC, NELEMENTS };
  // Candidates : one flag per observation ; text : the strings of each element (one per
  // observation) ; octas : the cloud cover (0 to 8 ; 9 : sky obscured ; -1 : missing)
  void setup (const OptionsGeoPoints &, const std::vector<float> &, const std::vector<float> &,
              const std::vector<char> &, const std::vector<std::vector<std::string>> &,
              const std::vector<float> &);
  // Stations drawn in this view (one flag per observation)
  const std::vector<char> & thin (const View &) const;
  void render (const View &, const OptionsLight &) const;
  void setupVertexAttributes () const;
  bool isReady () const { return ready; }
  int getNumberOfStations () const { return nkept; }
  const std::vector<char> & getKept () const { return kept; }
private:
  OptionsGeoPoints opts;
  bool ready = false;
  std::vector<float> lon, lat, octas;
  std::vector<char> candidate;
  std::vector<std::vector<std::string>> text;
  mutable std::vector<char> kept;
  mutable glm::mat4 thinMVP = glm::mat4 (0.0f);
  mutable int thinWidth = -1, thinHeight = -1;
  mutable int nkept = 0;
  mutable OpenGLBufferPtr<float> buffer;
  mutable std::vector<std::shared_ptr<String3D<0,0>>> labels;
  OpenGLElements elements {{0, 1, 2, 2, 3, 0}};
  mutable OpenGLVertexArray<GeoStations> VAID;
  friend class OpenGLVertexArray<GeoStations>;
};

// Tracks : segments joining the observations of each station (program TRACK)
class GeoTracks
{
public:
  GeoTracks () : VAID (this) { }
  // Segments : 8 floats each (longitude, latitude in radians, height in Earth radii, value ; twice)
  void setup (const OptionsGeoPoints &, const std::vector<float> &);
  void render (const View &, const OptionsLight &, const Palette &, bool) const;
  void setupVertexAttributes () const;
  bool isReady () const { return nseg > 0; }
  int getNumberOfSegments () const { return nseg; }
private:
  OptionsGeoPoints opts;
  int nseg = 0;
  OpenGLBufferPtr<float> buffer;
  OpenGLElements elements {{0, 1, 2, 2, 3, 0}};
  OpenGLVertexArray<GeoTracks> VAID;
  friend class OpenGLVertexArray<GeoTracks>;
};

// Symbols and texts at the observations. Those in the window, on the visible side of the Earth,
// are chosen again when the view changes
class GeoLabels
{
public:
  // Observations with a symbol or a text : longitude, latitude (degrees), height (Earth radii,
  // or nothing), symbol (a character of the symbol font, or empty), text (or empty)
  void setup (const OptionsGeoPoints &, const std::vector<float> &, const std::vector<float> &,
              const std::vector<float> &, const std::vector<std::string> &, const std::vector<std::string> &);
  void render (const View &) const;
  bool isReady () const { return ready; }
private:
  void choose (const View &) const;
  // Half size of what is drawn at the observation (pixels)
  float getRadius (const View &) const;
  OptionsGeoPoints opts;
  bool ready = false;
  std::vector<glm::vec3> xyz;              // On the unit sphere
  std::vector<float> hgt;
  std::vector<std::string> symbol, text;
  // View of the labels
  mutable struct
  {
    bool done = false;
    glm::mat4 MVP = glm::mat4 (0.0f);
    int width = -1, height = -1;
    float radius = 0.0f;
    bool plane = false;
    std::vector<int> index;
  } chosen;
  mutable bool warned = false;
  mutable std::vector<std::shared_ptr<String3D<0,0>>> labels;
};

class GeoPoints : public Points
{
public:
  void render (const View &, const OptionsLight &) const;
  // Fields of the scene : omb.on interpolates one of them at the observations
  void setup (const OptionsGeoPoints &, const std::vector<Field *> & = std::vector<Field *> ());
  void update ();
  const OptionsGeoPoints & getOptions () const { return opts; }
  float getScale () const override { return opts.points.scale; }
  bool useColorBar () const { return usePointsPalette () || (winds.isReady () && winds.usePalette ()); }
  // Palette of the colour bar : that of the points, or that of the winds drawn without points
  const Palette & getColorBarPalette () const { return usePointsPalette () ? getPalette () : winds.getPalette (); }
  // Values with the colours of this palette, or nothing for the winds
  BufferPtr<float> getColorBarValues () const { return usePointsPalette () ? getPointValues () : BufferPtr<float> (); }
  // Name, units, channel and level of the values
  const std::string & getTitle () const { return title; }
  // Picking : the observation drawn nearest to a position on the screen (pixels), within
  // pick.distance ; the report shows every variable of the observation. pickAt returns a
  // short line for the window title, and shows the report on the screen
  int pick (const View &, float, float) const;
  std::vector<std::string> report (int) const;
  std::string pickAt (const View &, float, float) const;
  std::string pickLatLon (const View &, float, float) const;
  void clearPick () const;
  const Object2D * getPickPanel () const { return pickPanel.get (); }
  GeoPoints * clone () const
  {
    GeoPoints * geopoint = new GeoPoints ();
    *geopoint = *this;
    return geopoint;
  }
private:
  bool usePointsPalette () const { return points && (! opts.symbol.on); }
  OptionsGeoPoints opts;
  int time = 0;
  std::string title;
  std::shared_ptr<Points> rejectedPoints;  // qc : rejected observations, one colour
  bool points = true;                      // val given : coloured points
  GeoWinds winds;
  GeoTracks tracks;
  GeoStations stations;
  GeoLabels labels;

  // Picking : observations drawn (index in the file, position, height)
  std::vector<int> pickObs;
  std::vector<float> pickLon, pickLat, pickHgt;
  std::vector<bool> pickRejected;
  std::vector<float> ombModel;             // omb.on : the field at each observation (file order)
  std::string ombName;                     // Name of the field
  std::string lonName, latName;
  void setPicked (int) const;
  mutable int picked = -1;
  mutable std::shared_ptr<String2D<0,0>> pickPanel;
  mutable std::shared_ptr<Points> pickMarker;
  mutable glm::mat4 pickMVP = glm::mat4 (0.0f);
  // Columns of the file (read on the first report)
  struct column_t
  {
    std::string name, units;
    int kind = 0;                        // 0 : numbers, 1 : strings, 2 : times
    int m = 1;                           // Values per observation
    std::vector<float> v;
    std::vector<std::string> s;
    std::vector<double> t;
    std::vector<std::string> labels;     // Coordinate of the second dimension
    std::string dim;                     // Name of the second dimension
  };
  mutable std::vector<column_t> columns;
};


}
