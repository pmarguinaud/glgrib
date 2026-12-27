#pragma once

#include "glGrib/Object.h"
#include "glGrib/OpenGL.h"
#include "glGrib/View.h"

#include <string>
#include <vector>

namespace glGrib
{

class LineStrips : public Object3D
{
public:
  LineStrips () : VAID (this) {}
  void setupVertexAttributes () const;
  void render (const View &, const OptionsLight &) const override;
  int getNumberOfPoints () const
  {
    return vertexbuffer->size () / 2;
  }
  int getNumberOfIndices () const
  {
    return elementbuffer != nullptr ? elementbuffer->size () : 0;
  }
  // Width in pixels (0 : 1-pixel lines), dash pattern (a character equal to the
  // first one is drawn), dash length in pixels
  class style_t
  {
  public:
    float width = 0.0f;
    std::string pattern;
    float length = 0.0f;
  };
  // Thin lines without dashes : (lon, lat) points and indices of strips separated by OpenGL::restart;
  // otherwise one sequence of points with separators, drawn by the contour program
  void setup (const std::vector <float> & lonlat, const std::vector <unsigned int> & ind,
              const style_t &);
  // The program used by render
  const char * getProgramName () const { return styled () ? "CONTOUR" : "MONO"; }
private:
  bool styled () const { return wide || dash; }
  OpenGLBufferPtr<float> vertexbuffer;
  OpenGLBufferPtr<unsigned int> elementbuffer;
  OpenGLBufferPtr<float> distancebuffer;
  bool wide = false, dash = false;
  float width = 0.0f, length = 0.0f;
  std::vector<int> pattern;
  GLsizei size = 0;
  // Corners of the instanced quads of the wide lines (OpenGL OP10)
  OpenGLElements elements {{1, 0, 2, 3, 1, 2, 1, 3, 4, 1, 4, 5}};
  OpenGLVertexArray<LineStrips> VAID;
};


}
