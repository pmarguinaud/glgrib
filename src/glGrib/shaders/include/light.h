// Directional light : the colour is darkened by frac + (1 - frac) max (0, n.l)

uniform vec3 lightDir = vec3 (0., 1., 0.);
uniform bool light = false;
uniform float frac = 0.1;

float lightFactor (vec3 normal)
{
  return frac + (1.0 - frac) * max (dot (normal, lightDir), 0.0);
}

