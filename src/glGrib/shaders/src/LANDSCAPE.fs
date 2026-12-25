
#include "version.h"

in 
#include "LANDSCAPE_VS.h"

in vec3 fragmentRelief;
in vec3 fragmentOffset;

out vec4 color;

const int LONLAT = 0;
const int WEBMERCATOR = 1;

uniform int texproj = 0;
uniform sampler2D tex;
uniform vec3 lightDir = vec3 (0., 1., 0.);
uniform vec3 lightCol = vec3 (1., 1., 1.);
uniform bool light = false;
uniform float frac = 0.1;
uniform vec4 color0 = vec4 (0.0f, 0.0f, 0.0f, 0.0f);
uniform bool colored = false;
uniform bool reliefLight = false; // Shading of the relief (GP11)

// LONLAT : position of the image (radians)
uniform float lonA = -3.1415926, lonB = +3.1415926, latA = -1.5707963, latB = +1.5707963;

// WEBMERCATOR : north-west corner of the tiles : cosine and sine of its longitude and latitude,
// rounding error of these angles, latitude ; corner (vertex shader) rotated to its meridian (x, y),
// z (corner) cos (lat0) - x sin (lat0) ; tiles per radian / number of tiles ; 2^L / number of tiles
uniform vec2 lon0cs = vec2 (1., 0.);
uniform vec2 lat0cs = vec2 (1., 0.);
uniform float lon0lo = 0., lat0lo = 0., lat0 = 0.;
uniform vec3 corner0 = vec3 (0., 0., 0.);
uniform float K0 = 0.;
uniform float kx = 1., ky = 1.;
uniform float wrapx = 1.;

#include "formulas.h"
#include "relief.h"

// Texture lookup with mipmaps. The coordinate s may jump by one (from 1 to 0) between
// two neighbouring pixels (date line); its derivatives are then taken on fract (s + 0.5),
// which is continuous there, so that the jump does not select the coarsest level
vec4 lookup (vec2 st)
{
  float s2 = fract (st.s + 0.5);
  vec2 dsx = vec2 (dFdx (st.s), dFdx (s2)), dsy = vec2 (dFdy (st.s), dFdy (s2));
  float dx = abs (dsx.x) < abs (dsx.y) ? dsx.x : dsx.y;
  float dy = abs (dsy.x) < abs (dsy.y) ? dsy.x : dsy.y;
  return textureGrad (tex, st, vec2 (dx, dFdx (st.t)), vec2 (dy, dFdy (st.t)));
}

vec4 getColorLONLAT (vec3 fragmentPos)
{
  // All lat/lon in radians
  float llon = atan (fragmentPos.y, fragmentPos.x);  
  float llat = latOfPos (fragmentPos);
  
  float llonA = lonA, llonB = lonB; 
  float llatA = latA, llatB = latB;
  
  while (llonB < llonA)
    {
      llonB = llonB + 2 * pi;
    }
  
  float s   = (llon - llonA)          / (llonB - llonA);
  float sp1 = (llon - llonA + 2 * pi) / (llonB - llonA);
  float sm1 = (llon - llonA - 2 * pi) / (llonB - llonA);
  float t   = (llat - llatA)          / (llatB - llatA);
  
  if ((0 <= sp1) && (sp1 <= 1))
    s = sp1;
  
  if ((0 <= sm1) && (sm1 <= 1))
    s = sm1;
  
  // Derivatives before discard
  vec4 col = lookup (vec2 (s, t));

  if ((s < 0.0) || (1.0 < s))
    discard;
  if ((t < 0.0) || (1.0 < t))
    discard;
  
  return col;
}

// atanh, accurate for small arguments
float atanhs (float u)
{
  if (abs (u) < 0.1)
    {
      float u2 = u * u;
      return u * (1. + u2 * (1. / 3. + u2 * (1. / 5. + u2 * (1. / 7. + u2 * (1. / 9.)))));
    }
  return 0.5 * log ((1. + u) / (1. - u));
}

// sin, accurate for small arguments (the hardware sin may have an absolute error of 1e-7 and more)
float sins (float u)
{
  if (abs (u) < 0.1)
    {
      float u2 = u * u;
      return u * (1. - u2 * (1. / 6. - u2 * (1. / 120. - u2 * (1. / 5040.))));
    }
  return sin (u);
}

// Web Mercator : X = lon, Y = ln tan (pi/4 + lat/2) ; the coordinates in the tiles are computed from
// the angles between the point and the corner (lon0, lat0), small near the tiles, rather than from
// X and Y, whose differences lose the precision of a float beyond level 15
vec4 getColorMERCATOR ()
{
  // Position = corner + offset ; only small terms are added to the constants of the corner
  vec3 v = fragmentOffset;
  // Rotation to the meridian of the corner
  float w = v.x * lon0cs.x + v.y * lon0cs.y;
  float A = corner0.x;
  float x = A + w;
  float y = corner0.y + (v.y * lon0cs.x - v.x * lon0cs.y);
  float z = corner0.z + v.z;
  float dlon = atan (y, x) - lon0lo;
  // Rotation to the latitude of the corner : z cos (lat0) - r sin (lat0) with r - A = (r^2 - A^2) / (r + A)
  float r = sqrt (x * x + y * y);
  float rmA = (w * (2. * A + w) + y * y) / (r + A);
  float dlat = atan (K0 + v.z * lat0cs.x - rmA * lat0cs.y, r * lat0cs.x + z * lat0cs.y) - lat0lo;
  // Y (lat) - Y (lat0) = 2 atanh (sin (dlat / 2) / cos (lat0 + dlat / 2))
  float dY = 2. * atanhs (sins (0.5 * dlat) / cos (lat0 + 0.5 * dlat));

  float X = dlon * kx;
  float Y = 1. + dY * ky;

  float XP1 = X + wrapx;
  float XM1 = X - wrapx;
  
  if ((0 <= XM1) && (XM1 <= 1))
    X = XM1;
  
  if ((0 <= XP1) && (XP1 <= 1))
    X = XP1;
  
  // Derivatives before discard
  vec4 col = lookup (vec2 (X, Y));

  bool inl = (0 <= X) && (X <= 1) && (0 <= Y) && (Y <= 1);
  
  if (! inl)
    discard;
  
  return col;
}

void main ()
{
  vec4 col = vec4 (0.0, 0.0, 0.0, 0.0);
  
  if (colored)
    {
      col = color0;
    }
  else
    {
      if (texproj == LONLAT)
        {
          col = getColorLONLAT (landscape_vs.fragmentPos);
        }
      else if (texproj == WEBMERCATOR)
        {
          col = getColorMERCATOR ();
        }
    }

  float total = 1.;

  if (light)
    {
      vec3 normal = reliefLight ? reliefNormal (fragmentRelief, landscape_vs.fragmentPos)
                                : landscape_vs.fragmentPos;
      total = frac + (1.0 - frac) * max (dot (normal, lightDir), 0.0);
    }

  color.r = total * col.r;
  color.g = total * col.g;
  color.b = total * col.b;
  color.a =         col.a;
}
