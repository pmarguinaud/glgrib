
#include "version.h"

in 
#include "LANDSCAPE_VS.h"

in vec3 fragmentRelief;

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

// WEBMERCATOR
uniform float F;
uniform int N;
uniform float X0 = -20037508.3427892476320267;
uniform float Y0 = +20037508.3427892476320267;
uniform int IX0;
uniform int IY0;
uniform int IX1;
uniform int IY1;

#include "formulas.h"
#include "relief.h"
const float a = 6378137;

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

vec4 getColorMERCATOR (vec3 fragmentPos)
{
  // All lat/lon in radians
  float llon = atan (fragmentPos.y, fragmentPos.x);  
  float llat = latOfPos (fragmentPos);

  float X = a * llon;
  float Y = a * mercatorY (llat);
  
  float Z = 256 * F / N;
  
  float DX = X - X0;
  float DY = Y0 - Y;
  
  float IDX = 1 + IX1 - IX0;
  float IDY = 1 + IY1 - IY0;
  
  X = 0 + (DX - IX0 * Z) / (Z * IDX);
  Y = 1 - (DY - IY0 * Z) / (Z * IDY);
  
  float XP1 = X + float (N) / float (IDX);
  float XM1 = X - float (N) / float (IDX);
  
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
          col = getColorMERCATOR (landscape_vs.fragmentPos);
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
