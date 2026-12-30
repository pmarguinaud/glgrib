#include "glGrib/VectorStyle.h"
#include "glGrib/OpenGL.h"
#include "glGrib/Trigonometry.h"

#include <algorithm>
#include <cmath>

namespace glGrib
{

int setBarbs (Program * program, const OptionsVector & opts, float length, float max)
{
  const auto & barb = opts.barb;

  program->set ("arrow_fixed", true);
  program->set ("arrow_min", 0.0f);

  // Glyph lengths are fractions of the shaft
  program->set ("vscale", length);
  program->set ("barbxleng", barb.length * std::cos (barb.angle * deg2rad));
  program->set ("barbyleng", barb.length * std::sin (barb.angle * deg2rad));
  program->set ("barbdleng", barb.dleng);
  program->set ("circthres", barb.circle.level);
  program->set ("barb_dash", barb.dash == "off_level" ? 1 : barb.dash == "off_time" ? 2 : 0);

  // Number of pennants and barbs from the largest speed
  const float step = std::max (barb.step, 1.0e-3f);
  const float pstep = std::max (barb.pennant.step, step);
  const int npmax = std::min (20, 1 + static_cast<int> (max / pstep));
  const int nbmax = std::min (20, 1 + static_cast<int> (pstep / step));

  program->set ("barb_step", step);
  program->set ("barb_pstep", pstep);
  program->set ("barb_npmax", npmax);
  program->set ("barb_nbmax", nbmax);
  program->set ("arrow_kind", 3);

  // Segment k : vertices 2k and 2k+1 (shaft, 3 per pennant, 1 per barb; at least 16 for
  // the circle of calm)
  return 2 * std::max (16, 1 + 3 * npmax + nbmax);
}

void setOrigin (Program * program, const OptionsVector & opts, const View & view)
{
  program->set ("origin_radius", opts.origin.marker == "circle" ? view.pixelToDistAtNadir (opts.origin.size) : 0.0f);
}

void renderOrigin (Program * program, const OptionsVector & opts, const View & view, int n)
{
  if ((opts.origin.marker == "none") || (n == 0))
    return;

  program->set ("arrow_fixed", true);
  program->set ("arrow_kind", 4);
  program->set ("vscale", view.pixelToDistAtNadir (opts.origin.size));

  // Vertex 0 : centre ; 1 to 17 : circle (the last one is the first one again)
  if (opts.origin.marker == "dot")
    glDrawArraysInstanced (GL_TRIANGLE_FAN, 0, 18, n);
  else
    glDrawArraysInstanced (GL_LINE_STRIP, 1, 17, n);
}

std::vector<float> packColors (const float * v, size_t n, float missing, float * min, float * max)
{
  std::vector<float> p (n, 0.0f);

  bool first = true;
  *min = *max = 0.0f;
  for (size_t i = 0; i < n; i++)
    if (std::isfinite (v[i]) && (v[i] != missing))
      {
        *min = first ? v[i] : std::min (*min, v[i]);
        *max = first ? v[i] : std::max (*max, v[i]);
        first = false;
      }

  const float d = *max > *min ? *max - *min : 1.0f;
  for (size_t i = 0; i < n; i++)
    if (std::isfinite (v[i]) && (v[i] != missing))
      p[i] = (1.0f + 254.0f * (v[i] - *min) / d) / 255.0f;

  return p;
}

}
