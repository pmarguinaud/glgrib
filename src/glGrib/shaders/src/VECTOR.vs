#include "version.h"

layout(location = 0) in vec2 vertexLonLat;
layout(location = 1) in float vertexVal_n;
layout(location = 2) in float vertexVal_d;
layout(location = 3) in float vertexHeight;
layout(location = 4) in uint vertexIndex;   // Grid point of this arrow (instance)
layout(location = 5) in float vertexVal_c;  // Value of the colour, packed, with color_val

out 
#include "VECTOR_VS.h"

uniform float valmin_n, valmax_n;
uniform float valmin_d, valmax_d;

uniform mat4 MVP;

#include "schmidt.h"
#include "projection.h"
#include "scale.h"
#include "unpack.h"
#include "geometry.h"
#include "thickline.h"

const float deg2rad = pi / 180.0;

int vertexId = 0;                  // Vertex of the shape; not gl_VertexID when the lines have a width

uniform bool  color_val = false;  // Colour from vertexVal_c instead of the speed
uniform float vscale = 0.01;
uniform float origin_radius = 0.0; // Marker of the origin, distance on the sphere
uniform bool  arrow_fixed = false;
uniform float head = 0.1;      // Head size, fraction of the arrow length
uniform float head_min = 0.;   // Minimum head size, distance on the sphere

float headf = 0.1;             // Head size of this arrow, fraction of its length
float start = 0.0;             // Start of its shaft, fraction of its length

uniform float height_scale = 0.0;
uniform float height_offset = 0.0;
uniform int arrow_kind = 1;
uniform float arrow_min = 0.;
uniform float arrow_shift = 0.;   // Part of the arrow before the grid point (0.5 : centred)
uniform float arrow_calm = 0.;    // Speed under which a circle is drawn instead of the arrow
uniform bool line_strip = true;   // Lines with a width : segments (k, k + 1), or (2 k, 2 k + 1)
uniform float arrow_ref = 1.;  // Speed drawn with the length vscale

vec3 getPos0 ()
{
  vec3 pos;
       if (vertexId == 0) pos = vec3 (+start   ,  +0.0, +0.0);
  else if (vertexId == 1) pos = vec3 (+1.0     ,  +0.0, +0.0);
  else if (vertexId == 2) pos = vec3 (+1.0-headf, +headf, +0.0);
  else if (vertexId == 3) pos = vec3 (+1.0-headf, -headf, +0.0);
  else if (vertexId == 4) pos = vec3 (+1.0     ,  +0.0, +0.0);
  return pos;
}

vec3 getPos1 ()
{
  vec3 pos;
       if (vertexId == 0) pos = vec3 (+0.0     ,  +0.0, +0.0);
  else if (vertexId == 1) pos = vec3 (+0.0     , +headf, +0.0);
  else if (vertexId == 2) pos = vec3 (+1.0     ,  +0.0, +0.0);
  else if (vertexId == 3) pos = vec3 (+1.0-headf, +headf, +0.0);
  else if (vertexId == 4) pos = vec3 (+1.0-headf, -headf, +0.0);
  else if (vertexId == 5) pos = vec3 (+1.0     ,  +0.0, +0.0);
  else if (vertexId == 6) pos = vec3 (+0.0     , -headf, +0.0);
  else if (vertexId == 7) pos = vec3 (+0.0     ,  +0.0, +0.0);
  return pos;
}

vec3 getPos2 ()
{
  vec3 pos;
       if (vertexId == 0) pos = vec3 (+0.0     ,  +0.0, +0.0);
  else if (vertexId == 1) pos = vec3 (+0.0     , +headf, +0.0);
  else if (vertexId == 2) pos = vec3 (+1.0     ,  +0.0, +0.0);
  else if (vertexId == 3) pos = vec3 (+0.0     , -headf, +0.0);
  else if (vertexId == 4) pos = vec3 (+0.0     ,  +0.0, +0.0);
  return pos;
}


// Barbs : the shaft goes from the grid point (x = 0) to where the wind comes from (x = -S,
// S >= 1); from that end, pennants, full barbs, then a hbarb barb. The speed is rounded to the
// nearest hbarb barb. Lengths are fractions of the shaft. Vertices 2k and 2k+1 make segment k :
// 0 : shaft, 1 .. 3 barb_npmax : pennants, then barb_nbmax barbs.
uniform float barbxleng;       // Barb, along the shaft
uniform float barbyleng;       // Barb, across the shaft
uniform float barbdleng;       // Distance between barbs
uniform float circthres;       // Speed under which a circle is drawn
uniform float barb_step;       // Speed of a full barb
uniform float barb_pstep;      // Speed of a pennant
uniform int barb_npmax;        // Maximum number of pennants
uniform int barb_nbmax;        // Maximum number of barbs
uniform int barb_dash = 0;     // Dashed shaft : 1 : the whole of it, 2 : up to the barbs
const float ndash = 5.0;       // Number of dashes in the length of a shaft

vec3 getPos3 (float N, vec2 vertexLonLat)
{
  const int nseg = vertexId / 2;   // Segment
  const int iend = vertexId % 2;   // End of the segment
  const int nsegmax = 1 + 3 * barb_npmax + barb_nbmax;

  vec3 pos = vec3 (0.0, 0.0, 0.0);

  // Calm : a circle made of all the segments
  if (N < circthres)
    {
      float ang = 2.0 * pi * float (nseg + iend) / float (nsegmax);
      return barbdleng * vec3 (cos (ang), sin (ang), 0.0);
    }

  // Rounded to the nearest hbarb barb
  float hstep = 0.5 * barb_step;
  float Nr = hstep * floor (N / hstep + 0.5);

  int npenn = int (floor (Nr / barb_pstep + 1.0e-3));
  npenn = min (npenn, barb_npmax);
  float rem = Nr - float (npenn) * barb_pstep;
  int nfull = int (floor (rem / barb_step + 1.0e-3));
  nfull = min (nfull, barb_nbmax);
  bool hbarb = (rem - float (nfull) * barb_step > 0.5 * hstep) && (nfull < barb_nbmax);
  int nbarb = nfull + (hbarb ? 1 : 0);

  // Length along the shaft taken by pennants and barbs; a hbarb barb alone is set back
  float pw = barbxleng;
  float gap = ((npenn > 0) && (nbarb > 0)) ? barbdleng : 0.0;
  float back = ((npenn == 0) && (nfull == 0) && hbarb) ? barbdleng : 0.0;
  float used = float (npenn) * pw + gap + back + float (max (nbarb - 1, 0)) * barbdleng;
  float S = max (1.0, used + barbdleng);

  if (nseg == 0)
    {
      // Shaft
      pos = vec3 (-S * float (iend), 0.0, 0.0);
      if ((iend == 0) && (start > 0.0))
        pos.x = -start;
      // Dashes : apart from the shaft, whose rounding (and pixels) must not depend on them
      if (barb_dash != 0)
        {
          const float len = max (1.0, used + barbdleng);
          vector_vs.dash = iend == 0 ? ndash * start : ndash * len;
          vector_vs.dash_end = ndash * (barb_dash == 1 ? len : max (1.0 - used, barbdleng));
        }
    }
  else if (nseg <= 3 * barb_npmax)
    {
      // Pennants : triangle, base on the shaft, one side parallel to the barbs
      int k = (nseg - 1) / 3, side = (nseg - 1) % 3;
      if (k < npenn)
        {
          float x0 = -S + float (k) * pw;
          vec3 p0 = vec3 (x0, 0.0, 0.0);
          vec3 p1 = vec3 (x0 + pw, 0.0, 0.0);
          vec3 p2 = vec3 (x0 + pw - barbxleng, barbyleng, 0.0);
          if (side == 0)
            pos = iend == 0 ? p0 : p1;
          else if (side == 1)
            pos = iend == 0 ? p1 : p2;
          else
            pos = iend == 0 ? p2 : p0;
        }
    }
  else
    {
      // Barbs : full ones, then the hbarb one
      int k = nseg - 1 - 3 * barb_npmax;
      if (k < nbarb)
        {
          float x = -S + float (npenn) * pw + gap + back + float (k) * barbdleng;
          float f = (hbarb && (k == nbarb - 1)) ? 0.5 : 1.0;
          pos = vec3 (x - f * barbxleng * float (iend), f * barbyleng * float (iend), 0.0);
        }
    }

  pos.y = pos.y * (vertexLonLat.y > 0.0 ? +1.0 : -1.0);

  return pos;
}

// Marker of the origin, circle of calm : centre, then circle of radius 1
vec3 getPos4 ()
{
  if (vertexId == 0)
    return vec3 (0.0, 0.0, 0.0);
  const float ang = 2.0 * pi * float (vertexId - 1) / 16.0;
  return vec3 (cos (ang), sin (ang), 0.0);
}

// Plane projections : position in the map (Earth radii) of a point of the sphere
vec2 mapPos (vec3 p)
{
  return compProjedPos (p, compNormedPos (p)).yz;
}

// Plane projections : the arrow is built in the map, so that its length and its shape do not
// depend on the direction (LATLON stretches east-west by 1/cos(lat)); it points along the
// image of the wind in the map (the direction of the streamlines drawn in the map)
// a : direction of the wind on the sphere, b : 90 degrees to its left, L : length on the sphere
vec3 posInMap (vec3 vertexPos, vec3 a, vec3 b, vec3 pos, float L)
{
  const float eps = 1.0e-3;

  // Images of a and b in the map (computed first : compProjedPos sets the clip distances)
  vec2 da = mapPos (vertexPos + eps * a);
  vec2 db = mapPos (vertexPos + eps * b);
  vec2 m0 = mapPos (vertexPos);

  da = da - m0;
  db = db - m0;

  // Other maps with a cut : a and b on the same side of the cut as the point
  if (projIsCut () && (! projIsCylindrical ()))
    {
      float X0 = proj_X;
      da = mapPosNear (vertexPos + eps * a, X0) - m0;
      db = mapPosNear (vertexPos + eps * b, X0) - m0;
    }

  bool cyl = projIsCylindrical ();

  if (cyl)
    {
      // Across the date line
      da.x = mod (da.x + pi, 2.0 * pi) - pi;
      db.x = mod (db.x + pi, 2.0 * pi) - pi;
    }

  vec2 e = normalize (da);
  vec2 f = vec2 (-e.y, +e.x);
  if (da.x * db.y - da.y * db.x < 0.0)
    f = -f;

  // Same length in the map as on the screen of the globe at the centre of the view
  vec2 m = m0 + L * proj_kc * (pos.x * e + pos.y * f);

  if (cyl)
    {
      // Clip the arrow at the edges of the map and of the range of the current pass
      // (the cut near the date line is that of the grid point, kept from compProjedPos)
      float X = m.x - proj_shift;
      gl_ClipDistance[1] = X - proj_xmin;
      gl_ClipDistance[2] = proj_xmax - X;
      gl_ClipDistance[3] = proj_ymax - abs (m.y);
    }

  return vec3 (0.0, m.x, m.y);
}

// Position of vertex vertexId of the shape (clip coordinates); sets the clip distances and the dashes
vec4 shapePosition ()
{
  noClip ();

  vec2 vertexLonLat_ = getVertexLonLat (int (vertexIndex));
  vec3 vertexPos = posFromLonLat (vertexLonLat_);

  vec3 u = normalize (vec3 (-vertexPos.y, +vertexPos.x, 0.));
  vec3 v = cross (vertexPos, u);

  vector_vs.fragmentVal = color_val ? vertexVal_c : vertexVal_n;
  vector_vs.fragmentPos = vertexPos;
  vector_vs.dash = 0.0;
  vector_vs.dash_end = 0.0;

  float N = unpack (vertexVal_n, valmin_n, valmax_n);
  float D = unpack (vertexVal_d, valmin_d, valmax_d);

  bool defined = vertexVal_d != 0;
  if (arrow_kind == 5)
    defined = defined && (N < arrow_calm);
  else
    defined = defined && (N > arrow_min) && ((arrow_kind > 2) || (N >= arrow_calm));
//defined = gl_InstanceID == 830859;
  vec3 pos;

  // Head size : a fraction of the length, at least head_min, at most hbarb the arrow
  {
    // Length of the arrow (on the sphere; in the map, times proj_kc, like head_min)
    float len = arrow_fixed ? vscale : vscale * N / arrow_ref;
    headf = head;
    if (len > 0.)
      headf = max (headf, head_min / len);
    headf = min (headf, max (head, 0.5));
    if (len > 0.)
      start = min (origin_radius / len, 1.0);
  }

  if (! defined)
    pos = vec3 (+0.0, +0.0, +0.0);
  else if (arrow_kind == 0)
    pos = getPos0 ();
  else if (arrow_kind == 1)
    pos = getPos1 ();
  else if (arrow_kind == 2)
    pos = getPos2 ();
  else if (arrow_kind == 3)
    pos = getPos3 (N, vertexLonLat_);
  else if (arrow_kind == 6)
    // Filled pennants : the three corners of pennant k are the first ends of its sides
    pos = N < circthres ? vec3 (0.0, 0.0, 0.0) : getPos3 (N, vertexLonLat_);
  else if ((arrow_kind == 4) || (arrow_kind == 5))
    pos = getPos4 ();
  else 
    pos = getPos0 ();

  if (defined && (arrow_kind <= 2))
    pos.x = pos.x - arrow_shift;

  if (defined)
    {
      D = D * deg2rad;

      float L = arrow_fixed ? vscale : vscale * N / arrow_ref;

      // Direction of the wind, and 90 degrees to its left
      vec3 a = cos (D) * u + sin (D) * v;
      vec3 b = cross (vertexPos, a);

      if (proj == XYZ)
        {
          pos = vertexPos + L * (pos.x * a + pos.y * b);
          vec3 normedPos = compNormedPos (pos);
          vec3 projedPos = compProjedPos (pos, normedPos);
          pos = scalePosition (projedPos, normedPos, scale0);
          pos = pos * (1.0f + height_offset + height_scale * vertexHeight);
        }
      else
        {
          vec3 projedPos = posInMap (vertexPos, a, b, pos, L);
          pos = scalePosition (projedPos, compNormedPos (vertexPos), scale0);
        }
    }

  return MVP * vec4 (pos, 1.);
}

void main ()
{
  vector_vs.cap = vec3 (0.0, 0.0, 0.0);

  if (line_width > 0.0)
    {
      // Segment widened on the screen; the end of this vertex is computed last : its clip
      // distances and its dashes are kept
      const int k = gl_VertexID / 6, corner = gl_VertexID % 6;
      const int ia = line_strip ? k : 2 * k, ib = ia + 1;
      const bool atB = thickLineAtB (corner);
      vertexId = atB ? ia : ib;
      vec4 P = shapePosition ();
      vertexId = atB ? ib : ia;
      vec4 Q = shapePosition ();
      gl_Position = thickLine (atB ? P : Q, atB ? Q : P, corner, vector_vs.cap);
    }
  else
    {
      vertexId = arrow_kind == 6 ? 2 * (1 + gl_VertexID) : gl_VertexID;
      gl_Position = shapePosition ();
    }
}
