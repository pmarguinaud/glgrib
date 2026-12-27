#pragma once

#include "glGrib/World.h"
#include "glGrib/Options.h"
#include "glGrib/OpenGL.h"
#include "glGrib/Geometry.h"
#include "glGrib/Loader.h"

#include <string>

namespace glGrib
{

class Landscape : public World
{
public:
  // The image loaded into the texture; kept from one setup to the next
  // when the path and the format do not change
  struct image_t
  {
    std::string path, format;
    OpenGLTexturePtr texture;
  };
  Landscape () : VAID (this) {}
  virtual void setup (Loader *, const OptionsLandscape &, const image_t & = image_t ());
  const image_t & getImage () const { return d.image; }
  void render (const View &, const OptionsLight &) const override;
  void setupVertexAttributes () const;
  void reSize (const View &) override {}
  void setWireFrameOption (bool wireframe) 
  { 
    d.opts.wireframe.on = wireframe; 
  }
  const OptionsLandscape & getOptions () const { return d.opts; }
  void setPositionOptions (const OptionsLandscapePosition & o) 
  { 
    d.opts.lonlat.position = o; 
    setWrap ();
  }
  void setFlatOption (bool flat) 
  {
    d.opts.flat.on = flat; 
  }
  float getScale () const override { return d.opts.scale; }
private:
  const bool & getVisibleRef () const override
  {
    return d.opts.visible.on;
  }
  void setupMesh (int);
  void setWrap ();
  struct
  {
    OptionsLandscape opts;
    image_t image;
    OpenGLBufferPtr<float> heightbuffer;
    // Mesh of the whole sphere, used when there is no grid.path
    struct
    {
      OpenGLBufferPtr<float> lonlat;
      OpenGLBufferPtr<unsigned int> triangles;
      int numberOfTriangles = 0;
    } mesh;
    // Web Mercator tiles : zoom level, first and last rows and columns
    int L = 0, IY0 = 0, IX0 = 0, IY1 = 0, IX1 = 0;
  } d;
  OpenGLVertexArray<Landscape> VAID;
};


}
