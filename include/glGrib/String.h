
#pragma once

#include "glGrib/Object.h"
#include "glGrib/Font.h"
#include "glGrib/View.h"
#include "glGrib/LabelCollision.h"
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include "glGrib/OpenGL.h"
#include <string>
#include <vector>


namespace glGrib
{

template <bool SHARED, bool CHANGE>
class String2D;

template <bool SHARED, bool CHANGE>
class String3D;

namespace StringTypes
{
  typedef std::vector<float> float_v;
  typedef std::vector<std::string> string_v;

  static const int CX = 0x01;
  static const int WX = 0x00;
  static const int EX = 0x02;
  static const int CY = 0x01 << 8;
  static const int NY = 0x02 << 8;
  static const int SY = 0x00 << 8;

  typedef enum
    {
      C   = CY | CX, N   = NY | CX, S   = SY | CX, 
      W   = CY | WX, E   = CY | EX, NE  = NY | EX, 
      SE  = SY | EX, NW  = NY | WX, SW  = SY | WX,
    }
  align_t;

  typedef std::vector<align_t> align_v;

  align_t str2align (const std::string &);

};


#define ENABLE_IF_CHANGE \
template <bool OK = CHANGE> \
typename std::enable_if<OK,void>::type


template <bool SHARED, bool CHANGE>
class String 
{
public:
  typedef StringTypes::float_v  float_v;
  typedef StringTypes::string_v string_v;
  typedef StringTypes::align_t  align_t;
  typedef StringTypes::align_v  align_v;
  

  void setupVertexAttributes () const;

private:

  template <bool OK = SHARED || CHANGE> 
  typename std::enable_if<OK,String &>::type
  operator= (const String &);

  void do_copy (const String &);

  String () : VAID (this) {}
  String (const String & str) : VAID (this)
  {
    *this = str;
  }

  void setup (const_FontPtr, const string_v &, 
              const float_v &, const float_v &, 
              float = 1.0f, const align_v & = align_v{StringTypes::SW},
              const float_v & = float_v{}, const float_v & = float_v{},
              const float_v & = float_v{}, const float_v & = float_v{});


  void setForegroundColor (const OptionColor & color)
  {
    d.color0 = color;
  }
  void setBackgroundColor (const OptionColor & color)
  {
    d.color1 = color;
  }
  // Show or hide each string (collision handling)
  void setVisibility (const std::vector<bool> &) const;
  // Halo of the background color around the letters instead of a filled
  // box (SDF fonts only; units of the font size)
  void setHalo (float halo)
  {
    d.halo = halo;
  }

  ENABLE_IF_CHANGE
  update (const string_v & str)
  {
    do_update (str);
  }

  ENABLE_IF_CHANGE
  update (const std::string & str)
  {
    update (string_v{str});
  }

  bool isReady () const { return d.ready; }

  void setScaleXYZ (float s)
  {
    d.scaleXYZ = s;
  }

private:
  ENABLE_IF_CHANGE
  do_update (const string_v &);

  // Position (and size), atlas rectangle, anchor of each letter
  // and cell of each letter (from the pen, its advance, the height of a line)
  void layout (float_v *, float_v *, float_v *, float_v *) const;
  // Boxes of the strings, from the cells of the letters
  void boxes (const float_v &);

  bool _visible = true;
  const bool & getVisibleRef () const 
  {  
    return _visible;
  }

  struct 
  {
    bool shared = SHARED;
    bool change = CHANGE;
    bool ready = false;
    string_v data;                   // Strings (UTF-8)
    std::vector<std::u32string> text; // Strings (code points)
    float_v x, y;       // Position of letters vertices
    float_v X, Y, Z, A; // Position & angle of each letter on the sphere
    align_v align;
    OptionColor color0 = OptionColor (255, 255, 255, 255);
    OptionColor color1 = OptionColor (  0,   0,   0,   0);
    float halo = 0.0f;
    float scale;
    float scaleXYZ = 1.0f;
    int len;    // Total number of characters (code points)
    OpenGLBufferPtr<float> xyzbuffer, vertexbuffer, uvbuffer, cellbuffer;
    OpenGLBufferPtr<float> visbuffer;  // Visibility of letters (collision handling)
    float_v box;  // Box of each string, relative to its anchor : x0, y0, x1, y1
    const_FontPtr font;
  } d;
  OpenGLVertexArray<String> VAID;
  friend class String2D<SHARED,CHANGE>;
  friend class String3D<SHARED,CHANGE>;
};


template <bool SHARED, bool CHANGE>
class String2D : public Object2D
{
public:
  typedef StringTypes::float_v  float_v;
  typedef StringTypes::string_v string_v;
  typedef StringTypes::align_t  align_t;
  typedef StringTypes::align_v  align_v;

  void render (const glm::mat4 &) const override;

  void setup (glGrib::const_FontPtr ff, const string_v & str, 
              float x, float y, float s = 1.0f, align_t align = StringTypes::SW)
  {
    this->str.setup (ff, str, float_v{x}, float_v{y}, s, align_v{align});
    setReady ();
  }
  
  void setup (glGrib::const_FontPtr ff, const string_v & str, 
              const float_v & x = float_v{}, const float_v & y = float_v{}, 
              float s = 1.0f, align_t align = StringTypes::SW, 
              const float_v & a = float_v{})
  {
    this->str.setup (ff, str, x, y, s, align_v{align},
           float_v{}, float_v{}, float_v{}, a);
    setReady ();
  }
  
  void setup (glGrib::const_FontPtr ff, const string_v & str, 
              const float_v & x, const float_v & y, 
              float s, const align_v & align,
              const float_v & a)
  {
    this->str.setup (ff, str, x, y, s, align, 
           float_v{}, float_v{}, float_v{}, a);
    setReady ();
  }
  
  void setup (glGrib::const_FontPtr ff, const std::string & str, 
              float x, float y, float s = 1.0f, align_t align = StringTypes::SW)
  {
    string_v _str = {str};
    float_v       _x   = {x};
    float_v       _y   = {y};
    this->str.setup (ff, _str, _x, _y, s, align_v{align});
    setReady ();
  }

  void setForegroundColor (const OptionColor & color)
  {
    str.setForegroundColor (color);
  }

  void setBackgroundColor (const OptionColor & color)
  {
    str.setBackgroundColor (color);
  }

  void setHalo (float halo)
  {
    str.setHalo (halo);
  }

  ENABLE_IF_CHANGE
  update (const string_v & str)
  {
    this->str.update (str);
  }

  ENABLE_IF_CHANGE
  update (const std::string & str)
  {
    this->str.update (str);
  }

  void reSize (const View &) override {}

  Object2D::side_t getSide () const override { return side; }
  void setSide (Object2D::side_t s) { side = s; }

private:
  Object2D::side_t side = Object2D::LEFT;
  String<SHARED,CHANGE> str;
};

template <bool SHARED, bool CHANGE>
class String3D : public Object3D
{
public:
  typedef StringTypes::float_v  float_v;
  typedef StringTypes::string_v string_v;
  typedef StringTypes::align_t  align_t;
  typedef StringTypes::align_v  align_v;

  void render (const View &, const OptionsLight &) const;

  void setup (glGrib::const_FontPtr ff, const string_v & str, 
              const float_v & _X = float_v{}, const float_v & _Y = float_v{},
              const float_v & _Z = float_v{}, const float_v & _A = float_v{},
              float s = 1.0f, align_t _align = StringTypes::SW)
  {
    float_v _x, _y;
    for (size_t i = 0; i < str.size (); i++)
      {
        _x.push_back (0.0f);
        _y.push_back (0.0f);
      }
    this->str.setup (ff, str, _x, _y, s, align_v{_align}, _X, _Y, _Z, _A);
    // Anchors, kept for collision handling
    collision.X = _X; collision.Y = _Y; collision.Z = _Z; collision.A = _A;
    collision.last.reset ();
    setReady ();
  }

  // Every string moved by dx, dy from its anchor (units of the window height : the same
  // distance on the screen whatever the zoom), with the alignment align
  void setup (glGrib::const_FontPtr ff, const string_v & str,
              const float_v & _X, const float_v & _Y, const float_v & _Z, const float_v & _A,
              float s, align_t _align, float dx, float dy)
  {
    float_v _x (str.size (), dx), _y (str.size (), dy);
    this->str.setup (ff, str, _x, _y, s, align_v{_align}, _X, _Y, _Z, _A);
    collision.X = _X; collision.Y = _Y; collision.Z = _Z; collision.A = _A;
    collision.last.reset ();
    setReady ();
  }

  // Collision handling : labels which would overlap a label of higher
  // priority (larger value; by default, the first ones) are hidden; margin : pixels
  // kept free around each label
  void setCollision (bool on, const float_v & priority = float_v{}, float margin = 1.0f)
  {
    collision.on = on;
    collision.margin = margin;
    collision.priority = priority;
  }

  // Collisions handled by the owner of several strings : add the boxes and the anchors to
  // labels (rank : rank of each string there, by default its own; boxes of the same rank are
  // joined), then show or hide each string
  void addLabels (LabelCollision::labels_t *, const std::vector<int> & rank = std::vector<int> ()) const;
  void setVisibility (const std::vector<bool> & visible) const
  {
    str.setVisibility (visible);
  }

  void setForegroundColor (const OptionColor & color)
  {
    str.setForegroundColor (color);
  }

  void setBackgroundColor (const OptionColor & color)
  {
    str.setBackgroundColor (color);
  }

  void setHalo (float halo)
  {
    str.setHalo (halo);
  }

  ENABLE_IF_CHANGE
  update (const string_v & str)
  {
    this->str.update (str);
  }

  ENABLE_IF_CHANGE
  update (const std::string & str)
  {
    this->str.update (str);
  }

  float getScale () const override
  {
    return str.d.scaleXYZ;
  }

  void reSize (const View &) override {}

  void setScale (float s) 
  {
    str.setScaleXYZ (s);
  }

  void show () override {}
  void hide () override {}

private:

  const bool & getVisibleRef () const override
  {  
    return str.getVisibleRef ();
  }

  // Hide the labels which overlap on the screen
  void collide (const View &) const;

  String<SHARED,CHANGE> str;

  mutable struct
  {
    bool on = false;
    float_v priority;
    float margin = 1.0f;
    float_v X, Y, Z, A;          // Anchors
    LabelCollision last;         // Result for the last view
  } collision;
};

}
