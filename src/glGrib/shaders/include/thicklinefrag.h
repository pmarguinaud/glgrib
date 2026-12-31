// Round ends of the lines of thickline.h

uniform float line_width = 0.0;  // Pixels; the same uniform as in the vertex shader

bool outsideThickLine (vec3 cap)
{
  if (line_width <= 0.0)
    return false;
  float dx = max (max (-cap.x, cap.x - cap.z), 0.0);
  return dx * dx + cap.y * cap.y > 0.25 * line_width * line_width;
}
