// Directional light : the colour is darkened by frac + (1 - frac) max (0, n.l)
// (Lambert), or, with twilight > 0, by frac on the night side and 1 on the day side,
// with a boundary twilight degrees wide

uniform vec3 lightDir = vec3 (0., 1., 0.);
uniform bool light = false;
uniform float frac = 0.1;
uniform float twilight = 0.0;

float lightFactor (vec3 normal)
{
  if (twilight > 0.0)
    {
      // Elevation of the light (degrees)
      float e = degrees (asin (clamp (dot (normal, lightDir), -1.0, 1.0)));
      return frac + (1.0 - frac) * smoothstep (-0.5 * twilight, 0.5 * twilight, e);
    }
  return frac + (1.0 - frac) * max (dot (normal, lightDir), 0.0);
}

