#include "glGrib/LineStrips.h"
#include "glGrib/OpenGL.h"

namespace glGrib
{

void LineStrips::setupVertexAttributes () const
{
  vertexbuffer->bind (GL_ARRAY_BUFFER);
  glEnableVertexAttribArray (0); 
  glVertexAttribPointer (0, 2, GL_FLOAT, GL_FALSE, 0, nullptr); 
  elementbuffer->bind (GL_ELEMENT_ARRAY_BUFFER);
}

void LineStrips::render (const View & view, const OptionsLight & light) const
{
  VAID.bind ();
  glEnable (GL_PRIMITIVE_RESTART);
  glPrimitiveRestartIndex (OpenGL::restart);
  glDrawElements (GL_LINE_STRIP, getNumberOfIndices (), GL_UNSIGNED_INT, nullptr);
  glDisable (GL_PRIMITIVE_RESTART);
  VAID.unbind ();
}

}
