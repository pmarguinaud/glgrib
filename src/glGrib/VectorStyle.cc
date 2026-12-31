#include "glGrib/VectorStyle.h"
#include "glGrib/OpenGL.h"
#include "glGrib/Trigonometry.h"

#include <algorithm>
#include <cmath>

namespace glGrib
{

namespace
{

// Vertices first to first + count - 1 of each wind, as lines of this width (pixels; 0 : thin lines).
// mode : GL_LINES or GL_LINE_STRIP
void drawLines (Program * program, const View & view, float width, GLenum mode, int first, int count, int n)
{
  if (width <= 0.0f)
    {
      glDrawArraysInstanced (mode, first, count, n);
      return;
    }

  // Two triangles per segment (shaders/include/thickline.h)
  const bool strip = mode == GL_LINE_STRIP;
  const int seg0 = strip ? first : first / 2, nseg = strip ? count - 1 : count / 2;

  program->set ("line_strip", strip);
  program->set ("line_width", width);
  program->set ("viewport", glm::vec2 (view.getWidth (), view.getHeight ()));
  glDrawArraysInstanced (GL_TRIANGLES, 6 * seg0, 6 * nseg, n);
  program->set ("line_width", 0.0f);
}

void renderArrows (Program * program, const OptionsVector & opts, const View & view, 
                   const OpenGLElements & elements, float length, float max, int n)
{
  const auto & arrow = opts.arrow;
  const bool centred = arrow.position == "center";

  program->set ("vscale", length);
  program->set ("arrow_fixed", arrow.fixed.on);
  program->set ("arrow_min", arrow.min);
  // Speed drawn with this length
  program->set ("arrow_ref", arrow.ref > 0.0f ? arrow.ref : max);
  program->set ("head", arrow.head_size);
  // Minimum head size, from pixels to a distance on the sphere
  program->set ("head_min", view.pixelToDistAtNadir (arrow.head_min));
  program->set ("arrow_shift", centred ? 0.5f : 0.0f);
  program->set ("arrow_calm", arrow.calm.on ? arrow.calm.level : 0.0f);
  // The shaft of a centred arrow goes through the marker of the origin
  if (centred)
    program->set ("origin_radius", 0.0f);

  const int numPoints[] = {5, 8, 5};
  const int kind = std::min (2, std::max (arrow.kind, 0));
  program->set ("arrow_kind", kind);

  if (arrow.fill.on && (kind > 0))
    elements.drawInstanced (GL_TRIANGLES, n, kind - 1);
  else
    drawLines (program, view, arrow.width, GL_LINE_STRIP, 0, numPoints[kind], n);

  // Calm : a circle at the grid point
  if (arrow.calm.on)
    {
      program->set ("arrow_fixed", true);
      program->set ("arrow_kind", 5);
      program->set ("vscale", view.pixelToDistAtNadir (arrow.calm.size));
      drawLines (program, view, arrow.width, GL_LINE_STRIP, 1, 17, n);
    }
}

void renderBarbs (Program * program, const OptionsVector & opts, const View & view, float shaft, float max, int n)
{
  const auto & barb = opts.barb;

  program->set ("arrow_fixed", true);
  program->set ("arrow_min", 0.0f);

  // Glyph lengths are fractions of the shaft
  program->set ("vscale", shaft);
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
  drawLines (program, view, barb.width, GL_LINES, 0, 2 * std::max (16, 1 + 3 * npmax + nbmax), n);

  if (barb.pennant.fill.on)
    {
      // The barbs are on the other side of the shaft in the southern hemisphere : both orientations
      program->set ("arrow_kind", 6);
      glDisable (GL_CULL_FACE);
      glDrawArraysInstanced (GL_TRIANGLES, 0, 3 * npmax, n);
      glEnable (GL_CULL_FACE);
    }
}

// Markers at the origin of the arrows or barbs
void renderOrigin (Program * program, const OptionsVector & opts, const View & view, float width, int n)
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
    drawLines (program, view, width, GL_LINE_STRIP, 1, 17, n);
}

}

void renderWinds (Program * program, const OptionsVector & opts, const View & view, const OpenGLElements & elements,
                  bool barbs, float length, float max, int n)
{
  program->set ("line_width", 0.0f);
  // Space left between the grid point and the shaft for the marker of the origin
  program->set ("origin_radius", opts.origin.marker == "circle" ? view.pixelToDistAtNadir (opts.origin.size) : 0.0f);

  if (barbs)
    renderBarbs (program, opts, view, length, max, n);
  else
    renderArrows (program, opts, view, elements, length, max, n);

  renderOrigin (program, opts, view, barbs ? opts.barb.width : opts.arrow.width, n);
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
