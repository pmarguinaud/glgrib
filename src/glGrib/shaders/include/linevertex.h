uniform bool do_alpha = false;
uniform float width = 0.005;
uniform float height_scale = 0.05;

void getLineVertex (vec2 vertexLonLat0, vec2 vertexLonLat1, vec2 vertexLonLat2,
                    float vertexHeight0, float vertexHeight1, float c0,
                    bool calpha, float dist0, float dist1, out vec3 pos, 
                    out float dist, inout float alpha)
{
  vec3 vertexPos0 = posFromLonLat (vertexLonLat0);
  vec3 vertexPos1 = posFromLonLat (vertexLonLat1);
  vec3 vertexPos2 = posFromLonLat (vertexLonLat2);

  vec3 vertexPos;
  float height;

  vec3 t0 = normalize (vertexPos1 - vertexPos0);
  vec3 t1 = normalize (vertexPos2 - vertexPos1);


  if ((gl_VertexID == 0) || (gl_VertexID == 2))
    {
      vertexPos = vertexPos0;
      height    = vertexHeight0;
    }
  else if ((gl_VertexID == 1) || (gl_VertexID == 3) || (gl_VertexID == 5) || (gl_VertexID == 4))
    {
      vertexPos = vertexPos1;  
      height    = vertexHeight1;
    }

  vec3 normedPos;

  if (proj == XYZ)
    {
      // Globe : widen the line on the sphere
      vec3 p = normalize (vertexPos);
      vec3 n0 = cross (t0, p);
      vec3 n1 = cross (t1, p);

      float c = c0 * width;

      if ((gl_VertexID >= 4) && (dot (cross (n0, n1), vertexPos) < 0.))
        c = 0.0;

      if (gl_VertexID == 2)
        vertexPos = vertexPos + c * n0;
      if (gl_VertexID == 3)
        vertexPos = vertexPos + c * n0;
      if (gl_VertexID == 4)
        vertexPos = vertexPos + c * normalize (n0 + n1);
      if (gl_VertexID == 5)
        vertexPos = vertexPos + c * n1;

      normedPos = compNormedPos (vertexPos);
      pos = compProjedPos (vertexPos, normedPos);
    }
  else
    {
      // Plane projections : widen the line in the map plane, so that its width does
      // not depend on its direction (LATLON is not conformal : its scale along the
      // parallels is 1 / cos (lat) times its scale along the meridians)
      vec2 P0 = compProjedPos (vertexPos0, compNormedPos (vertexPos0)).yz;
      vec2 P1 = compProjedPos (vertexPos1, compNormedPos (vertexPos1)).yz;
      vec2 P2 = compProjedPos (vertexPos2, compNormedPos (vertexPos2)).yz;

      // Right of the line, as cross (t, p) on the sphere (plane projections keep the orientation)
      vec2 T0 = (P1 - P0) / max (length (P1 - P0), 1.0e-20);
      vec2 T1 = (P2 - P1) / max (length (P2 - P1), 1.0e-20);
      vec2 N0 = vec2 (T0.y, -T0.x);
      vec2 N1 = vec2 (T1.y, -T1.x);

      // width is given at the centre of the view, where the map has proj_kc units per radian
      float c = c0 * width * proj_kc;

      if ((gl_VertexID >= 4) && (N0.x * N1.y - N0.y * N1.x < 0.))
        c = 0.0;

      vec2 d = vec2 (0.0, 0.0);
      if ((gl_VertexID == 2) || (gl_VertexID == 3))
        d = c * N0;
      if (gl_VertexID == 4)
        d = c * (N0 + N1) / max (length (N0 + N1), 1.0e-20);
      if (gl_VertexID == 5)
        d = c * N1;

      // Called last : clip distances and proj_X are those of this vertex
      normedPos = compNormedPos (vertexPos);
      pos = compProjedPos (vertexPos, normedPos);
      pos.y = pos.y + d.x;
      pos.z = pos.z + d.y;
      clipAtX (proj_X + d.x, false);
    }

  if (calpha)
    {
      const float threshold = 0.95;
      alpha = min (min (threshold, length (vertexPos0)), 
                   min (threshold, length (vertexPos1))) / threshold;
    }

  if (proj == XYZ)
    {
      pos = scalePosition (pos, normedPos, scale0);
      pos = pos * (1.0f + height_scale * height);
    }
  else
    {
      pos.x = pos.x + 0.005;
    }

  if ((gl_VertexID == 0) || (gl_VertexID == 2))
    {
      dist = dist0;
    }
  else
    {
      dist = dist1;
    }
}



// Normal to the sphere at the vertex of a line (vertices 0 and 2 at the first end), for the light

vec3 lineNormal (vec2 vertexLonLat0, vec2 vertexLonLat1)
{
  vec3 p = ((gl_VertexID == 0) || (gl_VertexID == 2)) ? posFromLonLat (vertexLonLat0) : posFromLonLat (vertexLonLat1);
  return dot (p, p) > 0.0 ? p : vec3 (1.0, 0.0, 0.0);
}
