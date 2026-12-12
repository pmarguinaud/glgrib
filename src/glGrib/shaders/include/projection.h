#include "projection/kind.h"

uniform int proj = 0;
uniform bool isflat = true;
const float pi = 3.1415926;

uniform bool apply_coordm = false;
uniform mat3 COORDM;

// Plane projections : map coordinates are expressed in Earth radii (see View.cc)
uniform float proj_lonc  = 0.0;     // Central meridian (radians, projection frame)
uniform int   proj_wrap  = 0;       // 0 : X in [-pi,pi[, 1 : X in [0,2pi[
uniform float proj_shift = 0.0;     // Shift added to X
uniform float proj_xmin  = -1.0e+6; // Range of X drawn by the current pass
uniform float proj_xmax  = +1.0e+6;
uniform float proj_cut   = 1.4137;  // Primitives within this distance of the cut are dropped
uniform float proj_ymax  = 3.1313;  // Cylindrical : max |Y|
uniform float proj_dmin  = 0.1340;  // Polar : min 1 +/- z (excludes the opposite pole)
uniform float proj_ndc   = 1.0;     // Normalized device units per Earth radius at the centre of the view
uniform vec2  proj_ndc2map = vec2 (1.0, 0.0); // X offset on the map = dot (proj_ndc2map, offset in normalized device units)

float proj_X = 0.0; // Cylindrical : X of the last point given to compMapPos, before proj_shift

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

// Plane projections : returns (0, X, Y) and sets the clip distances
vec3 compMapPos (vec3 p)
{
  float X, Y;
  float c0 = 1.0, c1 = 1.0, c2 = 1.0, c3 = 1.0;

  if ((proj == LATLON) || (proj == MERCATOR))
    {
      float lat = asin (clamp (p.z, -1.0, +1.0));
      float dlon = atan (p.y, p.x) - proj_lonc;

      if (proj_wrap == 0)
        {
          X = mod (dlon + pi, 2.0 * pi) - pi;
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

      if (proj == LATLON)
        {
          Y = lat;
        }
      else
        {
          lat = clamp (lat, -1.5690, +1.5690);
          Y = log (tan (pi / 4.0 + lat / 2.0));
        }
      c3 = proj_ymax - abs (Y);
    }
  else
    {
      // Stereographic, scale 1 at the pole; the central meridian points
      // downwards from the pole
      float s = (proj == POLAR_NORTH) ? +1.0 : -1.0;
      float cosc = cos (proj_lonc), sinc = sin (proj_lonc);
      float pm = + p.x * cosc + p.y * sinc;
      float pe = - p.x * sinc + p.y * cosc;
      float d = 1.0 + s * p.z;
      c0 = d - proj_dmin;
      d = max (d, 1.0e-6);
      X = s * 2.0 * pe / d;
      Y =   - 2.0 * pm / d;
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
void clipAtOffset (vec2 offset)
{
  if ((proj != LATLON) && (proj != MERCATOR))
    return;
  float X = proj_X + dot (proj_ndc2map, offset);
  if (proj_wrap == 0)
    gl_ClipDistance[0] = (pi - abs (X)) - proj_cut;
  else
    gl_ClipDistance[0] = min (X, 2.0 * pi - X) - proj_cut;
  bool edgeMin = abs (proj_xmin - pi) < 1.0e-3;
  bool edgeMax = abs (proj_xmax - pi) < 1.0e-3;
  gl_ClipDistance[1] = (edgeMin ? proj_X : X) - proj_xmin;
  gl_ClipDistance[2] = proj_xmax - (edgeMax ? proj_X : X);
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

