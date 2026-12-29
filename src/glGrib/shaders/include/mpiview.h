// MPI view: the grid points of a task are drawn closer to the centre of the
// task (taskLonLat), so that a gap opens between the tasks.
// - Orthographic view: the position is scaled by 1/(1+mpiview_scale) beforehand
//   (scale0), and the task is pushed along the direction of its centre.
// - Plane projections: the position is brought towards the projection of the
//   centre of the task, by the same factor 1/(1+mpiview_scale).
// pos is the position after scalePosition; must be called after compProjedPos.

uniform float mpiview_scale = 0.0f;

vec3 mpiviewDisplace (vec3 pos, vec2 taskLonLat)
{
  if (mpiview_scale <= 0.0f)
    return pos;

  vec3 c = posFromLonLat (taskLonLat);

  if (proj == XYZ)
    return pos + mpiview_scale * c;

  // compProjedPos sets the clip distances: keep those of the vertex
  float c0 = gl_ClipDistance[0], c1 = gl_ClipDistance[1];
  float c2 = gl_ClipDistance[2], c3 = gl_ClipDistance[3];
  float X0 = proj_X;
  vec3 cp = compProjedPos (c, c);
  gl_ClipDistance[0] = c0; gl_ClipDistance[1] = c1;
  gl_ClipDistance[2] = c2; gl_ClipDistance[3] = c3;

  // Cylindrical projections: the centre on the same side of the cut as the point;
  // a polar cap (centre at the pole, which projects to a line) shrinks only along Y
  if (projIsCut () && (! projIsCylindrical ()))
    cp.yz = mapPosNear (c, X0);

  if (projIsCylindrical ())
    {
      if (length (c.xy) < 0.01)
        cp.y = pos.y;
      else
        cp.y = cp.y + 2.0 * pi * round ((pos.y - cp.y) / (2.0 * pi));
    }

  // pos.x is the depth of the layer
  pos.yz = cp.yz + (pos.yz - cp.yz) / (1.0f + mpiview_scale);

  return pos;
}
