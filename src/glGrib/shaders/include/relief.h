// Normal to the relief from the derivatives of the position in screen space
// (one normal per triangle); pos is the normal to the sphere

vec3 reliefNormal (vec3 relief, vec3 pos)
{
  vec3 n = cross (dFdx (relief), dFdy (relief));
  float l = length (n);
  if (l == 0.0)
    return pos;
  n = n / l;
  return dot (n, pos) < 0.0 ? -n : n;
}
