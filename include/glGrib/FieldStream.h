#pragma once

#include "glGrib/Field.h"
#include <bits/stdc++.h> 
#include <functional>

namespace glGrib
{

class FieldStream : public Field
{
public:
  explicit FieldStream (const Field::Privatizer) { }
  void setup (const Field::Privatizer, Loader *, const OptionsField &) override;
  FieldStream (const FieldStream &) = delete;
  Field::kind getKind () const 
  {
    return Field::STREAM;
  }
  FieldStream * clone () const;
  void render (const View &, const OptionsLight &) const override;
  bool useColorBar () const override { return true; }
  int getSlotMax () const override
  {
    return (int)opts.path.size () / 2;
  }
  // The palette goes from 0 to the maximum speed
  float getPaletteMinValue () const override { return 0.0f; }
  float getPaletteMaxValue () const override { return meta[0].valmax; }
private:
  class streamline_data_t
  {
  public:
    std::vector<float> lonlat; // Position
    std::vector<float> values; // Field value
    std::vector<float> length; // Distance 

    struct
    {
      float x = 0.0f, y = 0.0f, z = 0.0f;
    } last;

    void push (const glm::vec3 & xyz, const float d = 1.0f)
    {
      push (xyz.x, xyz.y, xyz.z, d);
    }
    void push (const float x, const float y, const float z, const float d = 1.) 
    {
      double D = 0.0f;
      float lon = 0.0f, lat = 2 * M_PI;
      if (d > 0)
        {
          lat = std::asin (z);
	  lon = atan2 (y, x);
          int sz = size (), ilast = sz - 1;
          if (sz > 0)
            {
              if ((last.x != 0.0f) || (last.y != 0.0f) || (last.z != 0.0f))
                {
                  float dx = x - last.x;
                  float dy = y - last.y;
                  float dz = z - last.z;
                  D = length[ilast] + std::sqrt (dx * dx + dy * dy + dz * dz) / d;
                }
            }
        }
      last.x = x;
      last.y = y;
      last.z = z;
      lonlat.push_back (lon);
      lonlat.push_back (lat);
      values.push_back (d);
      length.push_back (D);
    }
    void pop ()
    {
      lonlat.pop_back (); 
      lonlat.pop_back (); 
      values.pop_back (); 
      length.pop_back (); 
    }
    void clear ()
    {
      lonlat.clear (); 
      values.clear (); 
      length.clear (); 
    }
    int size () const
    {
      return values.size ();
    }
  };
  class streamline_t
  {
  public:
    streamline_t () : VAID (this) {}
    explicit streamline_t (const streamline_t & stream) : VAID (this)
    {
      d = stream.d;
    }
    void setupVertexAttributes () const;
    void setup (const streamline_data_t &, GLint [], GLint [], GLint []);
    void clear ()
    {
      VAID.clear ();
    }
    void render (const bool &, const float &, const glGrib::View &) const;
    struct
    {
      OpenGLBufferPtr<float> vertexbuffer, normalbuffer, distancebuffer;
      GLuint size;
      GLint vertexLonLat_attr[3];
      GLint norm_attr[2];
      GLint dist_attr[2];
    } d;
    OpenGLElements elements {{1, 0, 2, 3, 1, 2, 1, 3, 4, 1, 4, 5}};
    OpenGLVertexArray<streamline_t> VAID;
  };

  // Triangles already crossed by the current line : flat marks, cleared in O(1) by reset
  class stream_seen_t
  {
  public:
    explicit stream_seen_t (int n) : mark (n, 0) {}
    void reset ()
    {
      gen++;
    }
    bool operator[] (const int & k) const
    {
      return mark[k] == gen;
    }
    void add (const int & k)
    {
      mark[k] = gen;
    }
    void del (const int & k)
    {
      mark[k] = 0;
    }
  private:
    std::vector<int> mark;
    int gen = 1;
  };

  // Called for each new point of a line (conformal coordinates, wind speed, triangle); returns false to stop the line
  typedef std::function<bool (const glm::vec2 &, float, int)> accept_t;
  void computeStreamLineDir (int, const BufferPtr<float> &, const BufferPtr<float> &, const BufferPtr<float> &,
                             const glm::vec2 &, const glm::vec2 &,
                             stream_seen_t &, float, std::valarray<float>,
                             std::vector<glm::vec3> &, const const_GeometryPtr &,
                             const accept_t &);
  bool getInteriorPoint (int, const glm::vec3 &, const BufferPtr<float> &, const BufferPtr<float> &,
                         const BufferPtr<float> &, glm::vec2 &, glm::vec2 &, float &, const const_GeometryPtr &);
  void computeStreamLines (const std::vector<int> &, const BufferPtr<float> &, const BufferPtr<float> &,
                           const BufferPtr<float> &,
                           std::vector<streamline_data_t> &, const const_GeometryPtr &);

  struct
  {
    std::vector<streamline_t> stream;
    float normmax;
    double time0 = 0.0f;
  } d;

};


}
