uniform float scale0 = 1.0f;

// Plane projections : layers are ordered by depth only (orthographic view)
vec3 scalePosition (vec3 pos, vec3 normedPos, float scale0)
{
  normedPos = applySchmidt (normedPos);
  if (proj == XYZ)
    {
      pos.x = scale0 * normedPos.x;
      pos.y = scale0 * normedPos.y;
      pos.z = scale0 * normedPos.z;
    }
  else
    {
      pos.x = pos.x + (scale0 - 1.0f);
    }

  return pos;
}

uniform float proj_kc = 1.0; // Scale factor of the projection at the centre of the view

// Ratio between the scale of the projection at normedPos and at the centre of the view;
// used to convert lengths given at the centre of the view
float scalingFactor (vec3 normedPos)
{
  if (proj == XYZ)
    return 1.0;

  vec3 p = frameFromNormedPos (normedPos);
  float k = 1.0;

  if (proj == POLAR_SOUTH)
    k = 2.0 / max (1.0 - p.z, 1.0e-6);
  else if (proj == POLAR_NORTH)
    k = 2.0 / max (1.0 + p.z, 1.0e-6);
  else if (proj == MERCATOR)
    k = 1.0 / max (sqrt (1.0 - p.z * p.z), 1.0e-6);

  return k / proj_kc;
}

