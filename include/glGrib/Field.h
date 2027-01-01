#pragma once

#include "glGrib/World.h"
#include "glGrib/Options.h"
#include "glGrib/Geometry.h"
#include "glGrib/FillClasses.h"
#include "glGrib/Palette.h"
#include "glGrib/FieldMetadata.h"
#include "glGrib/Buffer.h"
#include "glGrib/Loader.h"
#include "glGrib/String.h"
#include "glGrib/GridValues.h"
#include "glGrib/HiLo.h"

#include <string>
#include <algorithm>
#include <vector>


namespace glGrib
{


template <int N>
struct FieldPackingType
{
};

template <> struct FieldPackingType<8>
{
  typedef unsigned char type;
};

template <> struct FieldPackingType<16>
{
  typedef unsigned short type;
};

template <> struct FieldPackingType<32>
{
  typedef unsigned int type;
};


template <int N>
class FieldPacked;

template <int N>
class FieldScalar;

class Field : public World
{
public:

  static Field * create (const OptionsField &, Loader *);
  Field (const Field &) = delete;

  typedef enum
  {
    SCALAR=0,
    CONTOUR=1,
    VECTOR=2,
    STREAM=3,
    ISOFILL=4,
    VERTICAL=5,
    PARTICLE=6,
  } kind;


  virtual kind getKind () const = 0;
  virtual bool useColorBar () const  = 0;
  // Classes drawn with patterns, for the colour bar
  virtual const FillClasses * getFillClasses () const { return nullptr; }

  virtual Field * clone () const  = 0;
  // Inconsistent options : message, the palette is kept
  void setPaletteOptions (const OptionsPalette & o)
  {
    try
      {
        palette = glGrib::Palette (o, getPaletteMinValue (), getPaletteMaxValue ());
      }
    catch (const std::runtime_error & e)
      {
        std::cout << "Palette not changed : " << e.what () << std::endl;
      }
  }
  // Range of the palette built by setup
  virtual float getPaletteMinValue () const { return getNormedMinValue (); }
  virtual float getPaletteMaxValue () const { return getNormedMaxValue (); }

  const std::vector<BufferPtr<float>> & getValues () const
  {
    return values;
  }

  virtual const std::vector<float> getValue (int index) const 
  { 
    std::vector<float> val;
    for (size_t i = 0; i < values.size (); i++)
      if (values[i].allocated ())
        val.push_back (values[i][index]);
    return val;
  }
  virtual const std::vector<float> getMaxValue () const 
  { 
    std::vector<float> val; 
    for (size_t i = 0; i < meta.size (); i++) val.push_back (meta[i].valmax); 
    return val; 
  }
  virtual const std::vector<float> getMinValue () const 
  { 
    std::vector<float> val; 
    for (size_t i = 0; i < meta.size (); i++) val.push_back (meta[i].valmin); 
    return val; 
  }
  virtual float getNormedMinValue () const 
  {
    std::vector<float> val = getMinValue ();
    if (val.size () == 1)
      return val[0];
    float n = 0.0f;
    for (size_t i = 0; i < val.size (); i++)
      n += val[i] * val[i];
    return std::sqrt (n);
  }
  virtual float getNormedMaxValue () const 
  {
    std::vector<float> val = getMaxValue ();
    if (val.size () == 1)
      return val[0];
    float n = 0.0f;
    for (size_t i = 0; i < val.size (); i++)
      n += val[i] * val[i];
    return std::sqrt (n);
  }
  void reSize (const View &) override {}
  const std::vector<FieldMetadata> & getMeta () const
  {
    return meta;
  }
  const OptionsField & getOptions () const
  {
    opts.palette = palette.getOptions ();
    return opts; 
  }
  // Darkened by the light of the scene (getOptions would change the options)
  bool isLit () const { return opts.light.on; }
  void addSeen (const std::set<std::string> & s) { opts.seen.insert (s.begin (), s.end ()); }
  virtual void setScale (float s) { opts.scale = s; hilo.setScale (s); gridValues.setScale (s); }
  float getScale () const override { return opts.scale; }
  // Palette of the colour bar
  virtual const Palette & getPalette () const
  {
    return palette;
  }
  void toggleWireframe () 
  {
    if (opts.scalar.wireframe.on)
      {
        opts.scalar.wireframe.on = false;
        opts.scalar.points.on = true;
      }
    else if (opts.scalar.points.on)
      {
        opts.scalar.wireframe.on = false;
        opts.scalar.points.on = false;
      }
    else
      {
        opts.scalar.wireframe.on = true;
        opts.scalar.points.on = false;
      }
 
  }


  virtual int getSlotMax () const  = 0;
 
  float getSlot () const
  {
    return opts.slot;
  }

  void saveOptions () const;

  virtual void update ();

  // Offscreen rendering : animations follow the frame number, not the clock
  void setOffscreen (bool o)
  {
    offscreen = o;
  }

  virtual int getNearestPoint (float lat, float lon) const
  {
    return getGeometry ()->latlon2index (lat, lon);
  }

private:

  class Privatizer
  {
  };

  static void getUserPref (OptionsField *, Loader *, int);

  virtual void setup (const Field::Privatizer, Loader *, const OptionsField &) = 0;
  // Labels of the field : highs and lows, values at grid points
  void setupLabels (BufferPtr<float>);
  void renderLabels (const View &) const;
  void renderFront (const View & view, const OptionsLight &) const override
  {
    renderLabels (view);
    renderFrame (view);
  }
  // Frame of the geometry (geometry.frame), for every type
  void renderFrame (const View & view) const 
  {
    const auto & geometry = getGeometry ();
    if (opts.geometry.frame.on && geometry && geometry->hasFrame ())
      frame.VAID.render (view);
  }

  Field () : frame (this) {}

  const bool & getVisibleRef () const override
  {  
    return opts.visible.on;
  }

  class frame_t
  {
  public:
    frame_t (Field * f) : field (f), VAID (this) {}
    frame_t & operator= (const frame_t & s)
    {   
      if (this != &s) 
        VAID = s.VAID;
      return *this;
    }   
    void clear ()
    {
      VAID.clear ();
    }
    void render (const View &) const;
    void setupVertexAttributes () const
    {
      field->getGeometry ()->bindFrame (0);
      elements.bind ();
    }
    Field * field = nullptr;
    OpenGLElements elements {{1, 0, 2, 3, 1, 2, 1, 3, 4, 1, 4, 5}};
    OpenGLVertexArray<frame_t> VAID;
  };

  HiLo hilo;
  GridValues gridValues;
  frame_t frame;

private:
  int frameNumber = 0;
  bool offscreen = false;
  Palette palette;
  mutable OptionsField opts;
  std::vector<FieldMetadata> meta;
  std::vector<BufferPtr<float>> values;
  friend class FieldPacked< 8>;
  friend class FieldPacked<16>;
  friend class FieldPacked<32>;
  friend class FieldVector;
  friend class FieldScalar< 8>;
  friend class FieldScalar<16>;
  friend class FieldScalar<32>;
  friend class FieldIsoFill;
  friend class FieldStream;
  friend class FieldParticle;
  friend class FieldContour;
  friend class FieldVertical;
};

template <int N>
class FieldPacked : public Field
{
public:

  using T = typename FieldPackingType<N>::type;
  FieldPacked () : Field () {}
  FieldPacked (const FieldPacked &) = delete;

private:
  void unpack (BufferPtr<float> &, const int, const float, 
               const float, const float, const OpenGLBufferPtr<T> &);
  void pack (const BufferPtr<float> &, const int, const float, 
             const float, const float, OpenGLBufferPtr<T> &);
  void loadHeight (OpenGLBufferPtr<T>, Loader *, const FieldMetadata &);
  void setHeightScale (const FieldMetadata &);
  // GP11 : radius = 1 + height_offset + height_scale * packed height (0..1), from heights in metres
  float height_offset = 0.0f;
  float height_scale = 0.0f;
  void createMask (glGrib::Loader *);
  void bindHeight (int) const;
  void bindMask (int) const;
  OpenGLBufferPtr<T> heightbuffer;
  OpenGLBufferPtr<float> maskbuffer;
  friend class FieldVector;
  friend class FieldScalar< 8>;
  friend class FieldScalar<16>;
  friend class FieldScalar<32>;
  friend class FieldIsoFill;
  friend class FieldStream;
  friend class FieldParticle;
  friend class FieldContour;
  friend class FieldVertical;
};


}
