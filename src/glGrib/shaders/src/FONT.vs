

#include "version.h"

layout (location = 0) in vec4  letterPos;
layout (location = 1) in vec4  letterUV;
layout (location = 2) in vec4  letterXYZA;
layout (location = 3) in vec4  letterCell;
layout (location = 4) in float letterVisible;

out
#include "FONT_VS.h"

uniform mat4 MVP;
uniform bool l3d = false;
uniform float length10;  // 1 / 50 of the window height
uniform float scaleXYZ = 1.0f;
uniform float ratio = 1.0f;
uniform int pass = 1;  // 0 : cells (background), 1 : glyphs

#include "schmidt.h"
#include "projection.h"
#include "scale.h"

void main ()
{
  noClip ();

  vec3 letterXYZ = letterXYZA.xyz;
  float A = letterXYZA.w;

  vec4 box = pass == 0 ? letterCell : letterPos;
  float xx = box.x;
  float yy = box.y;
  float dx = box.z;
  float dy = box.w;

  vec2 pos2 = vec2 (0.0f, 0.0f);

  if (gl_VertexID == 0)
    pos2 = vec2 (xx     , yy     );
  else if (gl_VertexID == 1)
    pos2 = vec2 (xx + dx, yy     );
  else if (gl_VertexID == 2)
    pos2 = vec2 (xx + dx, yy + dy);
  else if (gl_VertexID == 3)
    pos2 = vec2 (xx     , yy + dy);

  if (l3d) 
    {
      if (proj == XYZ)
        {
          float cosA = cos (A), sinA = sin (A);
          vec3 pos = scaleXYZ * letterXYZ;
          vec3 northPos  = vec3 (0., 0., 1.);
          vec3 east = cross (northPos, pos);
          // East is undefined at the poles : take the East of longitude 0
          if (length (east) < 1e-5 * length (pos))
            east = vec3 (0., 1., 0.);
          vec3 vx = normalize (east);
          vec3 vy = normalize (cross (pos, vx));

          vec3 wx = + cosA * vx + sinA * vy;
          vec3 wy = - sinA * vx + cosA * vy;
         
          pos = pos + 50 * length10 * (pos2.x * wx + pos2.y * wy);
      
          gl_Position =  MVP * vec4 (pos, 1.);
        }
      else 
        {
          float scale0 = length (letterXYZ);
          vec3 vertexPos = letterXYZ;
          vec3 normedPos = compNormedPos (vertexPos);
          vec3 pos = compProjedPos (vertexPos, normedPos);
          pos = scalePosition (pos, normedPos, scale0);

          gl_Position =  MVP * vec4 (pos, 1.0f);

          if ((proj == POLAR_NORTH) || (proj == POLAR_SOUTH))
            {
              float p = proj == POLAR_NORTH ? +1.0f : -1.0f;
              vec3 posPole = scalePosition (vec3 (+0.0f, +0.0f, +0.0f), 
                                            vec3 (+0.0f, +0.0f,     p),
                                            scale0);
              vec4 pole_gl_Position = MVP * vec4 (posPole, 1.0f);
              A = A + pi / 2.0f + (p - 1.0f) * pi / 2.0f +
                  atan (gl_Position.y - pole_gl_Position.y, 
                        gl_Position.x - pole_gl_Position.x);
              // Tangent, but never upside down : turn by 180 degrees if the angle is in (90, 270)
              if (cos (A) < 0.0f)
                A = A + pi;
            }

          else if (! projIsCylindrical ())
            {
              // The angle is given from the East, which turns on the map
              vec3 east = vec3 (-normedPos.y, normedPos.x, 0.0f);
              if (length (east) > 1.0e-5)
                {
                  float X0 = proj_X;
                  vec2 d = mapPosNear (normedPos + 1.0e-3 * normalize (east), X0) - mapPosNear (normedPos, X0);
                  A = A + atan (d.y, d.x);
                  if (cos (A) < 0.0f)
                    A = A + pi;
                }
            }

          float cosA = cos (A), sinA = sin (A);

          // Same size in pixels as on the globe; labels are drawn in front of the map
          float s = 50.0f * length10 * proj_ndc;
          vec2 offset = vec2 (s * (+ cosA * pos2.x - sinA * pos2.y) / ratio,
                              s * (+ sinA * pos2.x + cosA * pos2.y));
          gl_Position.x = gl_Position.x + offset.x;
          gl_Position.y = gl_Position.y + offset.y;
          clipAnchor ();
          clipAtOffset (offset);
          gl_Position.z = -0.99f;
        }
    }
  else 
    {
      float cosA = cos (A), sinA = sin (A);
      float Xr = letterXYZ.x, Yr = letterXYZ.y;
      vec2 rpos2 = vec2
      (
        Xr + (+ cosA * (pos2.x - Xr) - sinA * (pos2.y - Yr)),
        Yr + (+ sinA * (pos2.x - Xr) + cosA * (pos2.y - Yr)) 
      );
      gl_Position =  MVP * vec4 (0., rpos2.x, rpos2.y, 1.);
    }
  // Hidden label (collision handling) : outside of the clip volume
  if (letterVisible < 0.5f)
    gl_Position = vec4 (2.0f, 2.0f, 2.0f, 1.0f);

  font_vs.fragmentPos = pos2;
  font_vs.fletterPos  = vec2 (xx, yy);
  font_vs.fletterSize = vec2 (dx, dy);
  font_vs.fletterUV   = letterUV;
}


