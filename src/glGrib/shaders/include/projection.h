#include "projection/kind.h"
#include "formulas.h"

uniform int proj = 0;
uniform bool isflat = true;

uniform bool apply_coordm = false;
uniform mat3 COORDM;

// Plane projections : map coordinates are expressed in Earth radii (see View.cc)
uniform float proj_lonc  = 0.0;     // Central meridian (radians, projection frame)
uniform int   proj_wrap  = 0;       // 0 : X in [-pi,pi[, 1 : X in [0,2pi[
uniform float proj_shift = 0.0;     // Shift added to X
uniform vec4  proj_par   = vec4 (0.0); // Parameters of the projection (formulas.h)
uniform float proj_xmin  = -1.0e+6; // Range of X drawn by the current pass (longitude from the central meridian)
uniform float proj_xmax  = +1.0e+6;
uniform float proj_cut   = 1.4137;  // Primitives within this distance of the cut are dropped
uniform float proj_ymax  = 3.1313;  // Cylindrical : max |Y|; other maps with a cut : max latitude
uniform float proj_dmin  = 0.1340;  // Polar : min 1 +/- z (excludes the opposite pole)
uniform float proj_ndc   = 1.0;     // Normalized device units per Earth radius at the centre of the view
uniform vec2  proj_ndc2map = vec2 (1.0, 0.0); // X offset on the map = dot (proj_ndc2map, offset in normalized device units)

float proj_X = 0.0; // Maps with a cut : longitude from the central meridian of the last point given 
                    // to compMapPos, before proj_shift (this is X on cylindrical maps)
float proj_dlon = 0.0; // The same in [-pi,pi[, whatever the pass

// Maps where X is the longitude
bool projIsCylindrical ()
{
  return (proj == LATLON) || (proj == MERCATOR);
}

// Maps cut along the meridian opposite to the central one, drawn in several passes
bool projIsCut ()
{
  return (proj >= MERCATOR) && (proj <= LAMBERT);
}

vec3 posFromLonLat (vec2 vertexLonLat)
{
  float lon = vertexLonLat.x, lat = vertexLonLat.y;
  if (abs (lat) > pi)
    return vec3 (0.0f, 0.0f, 0.0f);
  float coslon = cos (lon), sinlon = sin (lon);
  float coslat = cos (lat), sinlat = sin (lat);
  return vec3 (coslon * coslat, sinlon * coslat, sinlat);
}

vec3 compNormedPos (vec3 vertexPos)
{
  float x = vertexPos.x;
  float y = vertexPos.y;
  float z = vertexPos.z;
  float r = 1. / sqrt (x * x + y * y + z * z);
  return vec3 (x * r, y * r, z * r);
}

// Position in the frame of the projection (after the optional rotation)
vec3 frameFromNormedPos (vec3 normedPos)
{
  return apply_coordm ? COORDM * normedPos : normedPos;
}

// For shaders which do not always call compProjedPos
void noClip ()
{
  gl_ClipDistance[0] = 1.0; gl_ClipDistance[1] = 1.0;
  gl_ClipDistance[2] = 1.0; gl_ClipDistance[3] = 1.0;
}

// Maps with a cut : position on the map; dlon : longitude from the central meridian
vec2 cutMap (float dlon, float lat)
{
  if (proj == LATLON)
    return vec2 (dlon, lat);
  if (proj == MERCATOR)
    return vec2 (dlon, mercatorY (clamp (lat, -mercatorLatMax, +mercatorLatMax)));
  if (proj == MOLLWEIDE)
    return vec2 (dlon * mollweideFactor (lat), mollweideY (lat));
  if (proj == ROBINSON)
    return vec2 (dlon * robinsonFactor (lat), robinsonY (lat));
  if (proj == COLLIGNON)
    return vec2 (dlon * collignonFactor (lat), collignonY (lat));
  if (proj == BONNE)
    return bonneMap (dlon, lat, proj_par);
  return lambertConicMap (dlon, lat, proj_par);
}

// Maps with a cut which are not cylindrical : labels and points are drawn whole, by the pass which
// draws their anchor, the last point given to compMapPos. On the limit of two passes (90 degrees from 
// the central meridian), both clip distances would be positive : pass 0 draws it, and only it
void clipAnchor ()
{
  if ((! projIsCut ()) || projIsCylindrical ())
    return;
  // The same computation in all the passes : their own longitudes differ by a rounding error
  const bool inPass0 = abs (proj_dlon) <= 0.5 * pi;
  if (proj_wrap == 0)
    {
      gl_ClipDistance[1] = inPass0 ? 1.0 : -1.0;
      gl_ClipDistance[2] = gl_ClipDistance[1];
    }
  else if (proj_xmin < 0.75 * pi)
    gl_ClipDistance[1] = inPass0 ? -1.0 : 1.0;
  else
    gl_ClipDistance[2] = inPass0 ? -1.0 : 1.0;
}

// Position on the map of a point close to the last one given to compMapPos, whose proj_X was X0 : 
// on the same side of the cut. The clip distances do not change
vec2 mapPosNear (vec3 vertexPos, float X0)
{
  vec3 p = frameFromNormedPos (applySchmidt (compNormedPos (vertexPos)));
  if (proj == LAMBERT_AZIMUTHAL)
    return lambertAzimuthalMap (p, proj_lonc, proj_par);
  if (! projIsCut ())
    return polarMap (p, proj_lonc, (proj == POLAR_NORTH) ? +1.0 : -1.0);
  float X = X0 + mod (lonOfPos (p) - proj_lonc - X0 + pi, 2.0 * pi) - pi;
  return cutMap (X + proj_shift, latOfPos (p));
}

// Plane projections : returns (0, X, Y) and sets the clip distances
vec3 compMapPos (vec3 p)
{
  float X, Y;
  float c0 = 1.0, c1 = 1.0, c2 = 1.0, c3 = 1.0;

  if (projIsCut ())
    {
      float lat = latOfPos (p);
      float dlon = lonOfPos (p) - proj_lonc;

      proj_dlon = mod (dlon + pi, 2.0 * pi) - pi;

      if (proj_wrap == 0)
        {
          X = proj_dlon;
          c0 = (pi - abs (X)) - proj_cut;
        }
      else
        {
          X = mod (dlon, 2.0 * pi);
          c0 = min (X, 2.0 * pi - X) - proj_cut;
        }

      c1 = X - proj_xmin;
      c2 = proj_xmax - X;
      proj_X = X;
      X = X + proj_shift;

      vec2 XY = cutMap (X, lat);
      X = XY.x;
      Y = XY.y;

      if (proj == LAMBERT)
        c3 = (1.0 + proj_par.w * p.z) - proj_dmin;
      else
        c3 = proj_ymax - abs (projIsCylindrical () ? Y : lat);
    }
  else if (proj == LAMBERT_AZIMUTHAL)
    {
      c0 = (1.0 + lambertAzimuthalCos (p, proj_lonc, proj_par)) - proj_dmin;
      vec2 XY = lambertAzimuthalMap (p, proj_lonc, proj_par);
      X = XY.x;
      Y = XY.y;
    }
  else
    {
      float s = (proj == POLAR_NORTH) ? +1.0 : -1.0;
      c0 = (1.0 + s * p.z) - proj_dmin;
      vec2 XY = polarMap (p, proj_lonc, s);
      X = XY.x;
      Y = XY.y;
    }

  gl_ClipDistance[0] = c0; gl_ClipDistance[1] = c1;
  gl_ClipDistance[2] = c2; gl_ClipDistance[3] = c3;

  return vec3 (0.0, X, Y);
}

// Cylindrical projections : clip distances of a vertex drawn at an offset (normalized device
// units) from the last point given to compMapPos (letters of labels, points). Each pass then
// draws exactly the part of the object which lies in its range of X, so a pass can be skipped
// when its range is outside the window (View::isPassNeeded). At the edge of the map (X = pi),
// objects stay whole and are clipped by their anchor, as before
void clipAtX (float X, bool keepWhole)
{
  // Other maps : objects are drawn whole, by the pass which draws their anchor
  if (! projIsCylindrical ())
    return;
  if (proj_wrap == 0)
    gl_ClipDistance[0] = (pi - abs (X)) - proj_cut;
  else
    gl_ClipDistance[0] = min (X, 2.0 * pi - X) - proj_cut;
  bool edgeMin = keepWhole && (abs (proj_xmin - pi) < 1.0e-3);
  bool edgeMax = keepWhole && (abs (proj_xmax - pi) < 1.0e-3);
  gl_ClipDistance[1] = (edgeMin ? proj_X : X) - proj_xmin;
  gl_ClipDistance[2] = proj_xmax - (edgeMax ? proj_X : X);
}

void clipAtOffset (vec2 offset)
{
  clipAtX (proj_X + dot (proj_ndc2map, offset), true);
}

vec3 compProjedPos (vec3 vertexPos, vec3 normedPos)
{
  vec3 pos;
  normedPos = applySchmidt (normedPos);
  if (proj == XYZ)
    {
      if (isflat)
        pos = applySchmidt (normedPos);
      else
        pos = applySchmidt (vertexPos);
    }
  else
    {
      pos = compMapPos (frameFromNormedPos (normedPos));
    }
  return pos;
}

