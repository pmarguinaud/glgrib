#pragma once

#include "glGrib/Object.h"
#include "glGrib/Options.h"
#include "glGrib/String.h"

namespace glGrib
{

class Grid : public Object3D
{
public:
  Grid () : VAID (this) {}
  void setup (const OptionsGrid &);
  void render (const View &, const OptionsLight &) const override;
  void renderFront (const View &, const OptionsLight &) const override;
  void reSize (const View &) override {}
  const OptionsGrid & getOptions () const { return d.opts; }
  
  void setColorOptions (const OptionColor & o)
  {
    d.opts.color = o;
  }
  void setScaleOptions (float s)
  {
    d.opts.scale = s;
    d.labels.setScale (s);
  }
  float getScale () const override { return d.opts.scale; }

  // Lines of the grid : parallels and meridians in degrees, with their index for the dash pattern
  struct line_t
  {
    float value;
    int k;
  };
  static std::vector<line_t> parallels (const OptionsGrid &);
  static std::vector<line_t> meridians (const OptionsGrid &);
  static std::string label (const OptionsGrid &, float, bool);

  void setupVertexAttributes () const 
  {
  }

private:
  // dlat, dlon : first index and number of lines
  int klat0 = 0, nlat = 0, klon0 = 0, nlon = 0;
  const bool & getVisibleRef () const override
  {
    return d.opts.visible.on;
  }
  struct
  {
    String3D<1,0> labels;
    OptionsGrid opts;
  } d;
  OpenGLVertexArray<Grid> VAID;
};


}
