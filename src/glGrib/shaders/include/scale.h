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
    k = polarScale (p, -1.0);
  else if (proj == POLAR_NORTH)
    k = polarScale (p, +1.0);
  else if (proj == MERCATOR)
    k = mercatorScale (p);
  else if (proj == ROBINSON)
    k = robinsonScale (latOfPos (p));
  else if (proj == LAMBERT)
    k = lambertConicScale (latOfPos (p), proj_par);

  return k / proj_kc;
}

