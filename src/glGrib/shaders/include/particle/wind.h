
// Wind texture : 3D vectors (m/s) tangent to the sphere, on a regular lon/lat grid;
// alpha = 1 where the wind is defined

uniform sampler2D wind;
uniform float wind_lon0, wind_lat0, wind_dlon, wind_dlat;
uniform int wind_nx, wind_ny;
uniform bool wind_periodic;

vec4 windAt (vec3 p)
{
  float lon = atan (p.y, p.x), lat = asin (clamp (p.z, -1.0f, 1.0f));
  float fx = mod (lon - wind_lon0, 2.0f * pi) / wind_dlon;
  float fy = (lat - wind_lat0) / wind_dlat;
  if ((! wind_periodic) && (fx > float (wind_nx - 1)))
    return vec4 (0.0f);
  if ((fy < 0.0f) || (fy > float (wind_ny - 1)))
    return vec4 (0.0f);
  vec4 w = texture (wind, (vec2 (fx, fy) + 0.5f) / vec2 (wind_nx, wind_ny));
  // Projection on the tangent plane at p
  return vec4 (w.xyz - dot (w.xyz, p) * p, w.a);
}
