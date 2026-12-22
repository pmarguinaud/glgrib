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
              const std::vector<float> &, const std::vector<float> &, const std::vector<float> &);
  void render (const View &, const OptionsLight &) const;
  void setupVertexAttributes () const;
  bool isReady () const { return ready; }
  float getMaxSpeed () const { return nmax; }
private:
  OptionsGeoPoints opts;
  bool ready = false;
  // Every wind : position (degrees), speed, direction (where the wind goes, degrees from east)
  std::vector<float> lon, lat, n, d, h;
  float nmax = 0.0f;
  // Winds drawn : lon, lat (radians) ; speed, direction packed as by FieldVector ; computed
  // again when the view changes
  void thin (const View &) const;
  mutable glm::mat4 thinMVP = glm::mat4 (0.0f);
  mutable int thinWidth = -1, thinHeight = -1;
  mutable int nkept = 0;
  mutable OpenGLBufferPtr<float> buffer_ll, buffer_n, buffer_d, buffer_h;
  mutable OpenGLVertexArray<GeoWinds> VAID;
  friend class OpenGLVertexArray<GeoWinds>;
};

// Tracks : segments joining the observations of each station (program TRACK)
class GeoTracks
{
public:
  GeoTracks () : VAID (this) { }
  // Segments : 8 floats each (longitude, latitude in radians, height in Earth radii, value ; twice)
  void setup (const OptionsGeoPoints &, const std::vector<float> &);
  void render (const View &, const Palette &, bool) const;
  void setupVertexAttributes () const;
  bool isReady () const { return nseg > 0; }
  int getNumberOfSegments () const { return nseg; }
private:
  OptionsGeoPoints opts;
  int nseg = 0;
  OpenGLBufferPtr<float> buffer;
  OpenGLVertexArray<GeoTracks> VAID;
  friend class OpenGLVertexArray<GeoTracks>;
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
  bool useColorBar () const { return points; }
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
  OptionsGeoPoints opts;
  int time = 0;
  std::string title;
  std::shared_ptr<Points> rejectedPoints;  // qc : rejected observations, one colour
  bool points = true;                      // val given : coloured points
  GeoWinds winds;
  GeoTracks tracks;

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
