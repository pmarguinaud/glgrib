#include "glGrib/Outline.h"
#include "glGrib/OpenGL.h"
#include "glGrib/Program.h"

namespace glGrib
{

void Outline::setup (const OptionsOutline & o)
{
  opts = o;
  if (o.on)
    setReady ();
}

void Outline::setupVertexAttributes () const
{
  // Segment k : points k and k + 1
  buffer->bind (GL_ARRAY_BUFFER);
  for (int i = 0; i < 2; i++)
    {
      glEnableVertexAttribArray (i);
      glVertexAttribPointer (i, 3, GL_FLOAT, GL_FALSE, sizeof (glm::vec3),
                             reinterpret_cast<const void *> (i * sizeof (glm::vec3)));
      glVertexAttribDivisor (i, 1);
    }
}

void Outline::render (const View & view, const OptionsLight &) const
{
  std::vector<glm::vec3> p = view.getOutline (opts.scale);

  if (p.size () < 2)
    return;

  if (p != points)
    {
      points = p;
      buffer = OpenGLBufferPtr<glm::vec3> (points);
      VAID.clear ();
    }

  Program * program = Program::load ("OUTLINE");
  program->use ();

  view.setMVP (program);
  program->set ("color0", opts.color);
  program->set ("line_width", opts.width);
  program->set ("viewport", glm::vec2 (view.getWidth (), view.getHeight ()));

  // On top of what is drawn : on the globe, the sphere hides the inner half of the line
  glDisable (GL_DEPTH_TEST);

  VAID.bind ();
  glDrawArraysInstanced (GL_TRIANGLES, 0, 6, points.size () - 1);
  VAID.unbind ();

  glEnable (GL_DEPTH_TEST);

  view.delMVP (program);
}

}
