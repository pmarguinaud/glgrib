// Wind : 3D vectors (m/s) tangent to the sphere; alpha = 1 where the wind is defined.
// Either a regular lon/lat texture, or (Gaussian grids) a cube map on the computational
// sphere : geographic = wind_rot * stretch (computational)

uniform sampler2D wind;
uniform float wind_lon0, wind_lat0, wind_dlon, wind_dlat;
uniform int wind_nx, wind_ny;
uniform bool wind_periodic;

uniform samplerCube wind_cube;
uniform bool wind_is_cube = false;
uniform mat3 wind_rot;
uniform float wind_omc2, wind_opc2;

vec4 windAt (vec3 p)
{
  vec4 w;
  if (wind_is_cube)
    {
      // Computational direction : inverse rotation, then inverse stretching of the latitude
      vec3 q = transpose (wind_rot) * p;
      // (cos (coordy) / cos (lat) = sqrt (opc2^2 - omc2^2) / (opc2 - omc2 * sin (lat)))
      float sg = clamp (q.z, -1.0f, 1.0f);
      float den = wind_opc2 - wind_omc2 * sg;
      float sc = (wind_opc2 * sg - wind_omc2) / den;
      float h = sqrt (wind_opc2 * wind_opc2 - wind_omc2 * wind_omc2) / den;
      w = texture (wind_cube, vec3 (h * q.xy, sc));
    }
  else
    {
      float lon = atan (p.y, p.x), lat = asin (clamp (p.z, -1.0f, 1.0f));
      float fx = mod (lon - wind_lon0, 2.0f * pi) / wind_dlon;
      float fy = (lat - wind_lat0) / wind_dlat;
      if ((! wind_periodic) && (fx > float (wind_nx - 1)))
        return vec4 (0.0f);
      if ((fy < 0.0f) || (fy > float (wind_ny - 1)))
        return vec4 (0.0f);
      w = texture (wind, (vec2 (fx, fy) + 0.5f) / vec2 (wind_nx, wind_ny));
    }
  // Projection on the tangent plane at p
  return vec4 (w.xyz - dot (w.xyz, p) * p, w.a);
}
