#pragma once

#include "glGrib/Options.h"

#include <ncGroup.h>

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace netCDF { class NcFile; }

namespace glGrib
{

// Points and lines of text files : geopoints (Metview, Magics), tables (CSV), JSON and GeoJSON
namespace TextData
{

// Geometries of a GeoJSON file and their properties
class feature_t
{
public:
  typedef enum { POINTS, LINES, POLYGONS } kind_t;
  typedef std::vector<std::pair<double,double>> part_t;     // Longitude, latitude (degrees)
  kind_t kind = POINTS;
  std::vector<part_t> parts;                                // Points : one part
  std::vector<std::pair<std::string,std::string>> properties;
  int track = 0;                                            // Rank of the feature or, when 
                                                            // collections are nested, of its collection
};

std::vector<feature_t> readGeoJSON (const std::string & path);

// Lines of a GeoJSON file (lines and outlines of polygons) or of a table (longitudes and latitudes ; 
// an empty line or a line starting with > ends a line) ; selector : SQL condition on the properties
void readLines (const OptionsLines &, std::vector<float> *, std::vector<unsigned int> *,
                const std::string & selector, bool geojson);

// Observations : a netCDF file, or a text file turned into a netCDF dataset in memory, so
// that everything else (selection, winds, tracks, reports) works in the same way
class Observations
{
public:
  explicit Observations (const std::string & path);
  ~Observations ();
  Observations (const Observations &) = delete;
  Observations & operator= (const Observations &) = delete;
  const netCDF::NcGroup & get () const { return group; }
  bool isText () const { return id >= 0; }
private:
  std::unique_ptr<netCDF::NcFile> file;
  int id = -1;                                              // Dataset in memory
  netCDF::NcGroup group;
};

}

}
