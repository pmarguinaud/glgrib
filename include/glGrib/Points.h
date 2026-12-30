#pragma once

#include "glGrib/View.h"
#include "glGrib/OpenGL.h"
#include "glGrib/Options.h"
#include "glGrib/Palette.h"
#include "glGrib/View.h"
#include "glGrib/Object.h"
#include "glGrib/Palette.h"
#include "glGrib/KdTree.h"
#include "glGrib/Buffer.h"

#include <string>
#include <vector>
#include <memory>


namespace glGrib
{

class Points : public Object3D
{
public:

  Points () : VAID (this) { }
  void setupVertexAttributes () const;

  // Longitudes, latitudes (degrees), values, and optionally heights (Earth radii, globe only)
  void setup (const OptionsPoints &, const std::vector<float> &, const std::vector<float> &, const std::vector<float> &,
              const std::vector<float> & = std::vector<float> ());
  void render (const View &, const OptionsLight &) const override;
  void render (const View &, const OptionsLight &, const int, const int) const;
  const OptionsPoints & getOptions () const { return d.opts; }
  void reSize (const View &) override {}
  
  const glGrib::Palette & getPalette () const
  {
    return d.p;
  }

  // Values of the points, for the histogram of the colour bar
  const BufferPtr<float> & getPointValues () const { return d.values; }

  int getNearestPoint (float, float) const;
  virtual const std::vector<float> getValue (int) const;

private:
  const bool & getVisibleRef () const override
  {
    return d.opts.visible.on;
  }
  struct
  {
    float min, max;
    OptionsPoints opts;
    int len;
    int shape = 0;                        // Rank in the list of shapes
    OpenGLBufferPtr<float> llsbuffer;
    OpenGLBufferPtr<float> hgtbuffer;     // Heights, or nothing
    glGrib::Palette p;
    std::shared_ptr<KdTree<3>> tree;
    BufferPtr<float> values;
  } d;
  OpenGLElements elements {{0, 1, 2, 2, 3, 0}};
  OpenGLVertexArray<Points> VAID;

};


}
