#pragma once

// OpenGL functions are declared by the system headers, and come from GLVND's
// libOpenGL, which dispatches each call to the driver of the current context,
// whichever backend created it (GLFW or EGL, see Backend.h). No loader (GLEW) is needed.

#define GL_GLEXT_PROTOTYPES
#include <GL/gl.h>
#include <GL/glext.h>

#include <stdexcept>
#include <memory>
#include <iostream>
#include <vector>
#include <string>
#include <assert.h>

#include "glGrib/Buffer.h"
#include "glGrib/Options.h"


namespace glGrib
{

typedef struct
{
  int minor;
  int major;
} OpenGLVersion;

const OpenGLVersion getOpenGLVersion (float);
// Throw if the current context has a version lower than opts.opengl.version or 4.5,
// is not a core profile, or has fewer shader storage bindings or blocks than glgrib needs
void glCheckVersion (const OptionsRender &);

template <typename T>
class OpenGLBuffer
{
public:

  class Mapping
  {
  public:
    // Avoid copies
    Mapping & operator= (Mapping &) = delete;
    Mapping (const Mapping &) = delete;
    // constructor elision, but the move constructor is required anyway
    Mapping (Mapping && other)
    {
      std::swap (ptr, other.ptr);
      std::swap (buffer, other.buffer);
    }
    explicit Mapping (OpenGLBuffer * b) : buffer (b) 
    {
      ptr = (T *)glMapNamedBuffer (buffer->id (), GL_READ_WRITE);
      if ((ptr == nullptr) && (buffer->size () > 0))
        throw std::runtime_error ("Cannot map OpenGL buffer");
    }
    ~Mapping ()
    {
      clear ();
    }
    template <typename I>
    T & operator [] (I i) 
    {
#ifdef GLGRIB_CHECK_BOUNDS
      if (((i > 0) && (static_cast<size_t> (i) >= buffer->size ())) || (i < 0))
        throw std::runtime_error ("Out of bounds access");
#endif
      return ptr[i];
    }

    size_t size () const 
    {
      return buffer->size ();
    }

  private:
    void clear ()
    {
      if (ptr)
        {
          glUnmapNamedBuffer (buffer->id ());
          ptr = nullptr;
        }
    }
  private:
    OpenGLBuffer * buffer;
    T * ptr = nullptr;
  };


  explicit OpenGLBuffer (const Buffer<T> & b)
  {
    glGenBuffers (1, &id_);
    
    glBindBuffer (GL_ARRAY_BUFFER, id_);
    glBufferData (GL_ARRAY_BUFFER, sizeof (T) * b.size (), &b[0], GL_STATIC_DRAW);
    glBindBuffer (GL_ARRAY_BUFFER, 0);

    allocated_ = true;
    size_ = b.size ();
  }

  explicit OpenGLBuffer (const BufferPtr<T> & b)
  {
    glGenBuffers (1, &id_);
    
    glBindBuffer (GL_ARRAY_BUFFER, id_);
    glBufferData (GL_ARRAY_BUFFER, sizeof (T) * b->size (), &b[0], GL_STATIC_DRAW);
    glBindBuffer (GL_ARRAY_BUFFER, 0);

    allocated_ = true;
    size_ = b->size ();
  }

  explicit OpenGLBuffer (size_t size, const T * data = nullptr)
  {
    glGenBuffers (1, &id_);
    
    glBindBuffer (GL_ARRAY_BUFFER, id_);
    glBufferData (GL_ARRAY_BUFFER, sizeof (T) * size, data, GL_STATIC_DRAW);
    glBindBuffer (GL_ARRAY_BUFFER, 0);

    allocated_ = true;
    size_ = size;
  }
  ~OpenGLBuffer ()
  {
    if (allocated_)
      glDeleteBuffers (1, &id_);
    allocated_ = false;
  }

  GLuint id () { return id_; }
  bool allocated () const { return allocated_; }
  void bind (GLenum target, GLuint index = 0) const
  {
    if (index == 0)
      glBindBuffer (target, id_);
    else
      glBindBufferBase (target, index, id_);
  }

  size_t size () const { return size_; }

  Mapping map ()
  {
    return Mapping (this);
  }

private:
  bool allocated_ = false;
  GLuint id_;
  size_t size_;
};

template <typename T>
class OpenGLBufferPtr : public std::shared_ptr<OpenGLBuffer<T>>
{
public:
  OpenGLBufferPtr () = default;
  explicit OpenGLBufferPtr (size_t size, const T * data = nullptr)
  : std::shared_ptr<OpenGLBuffer<T>> (new OpenGLBuffer<T>(size, data)) { }
  explicit OpenGLBufferPtr (const std::vector<T> & v)
  : std::shared_ptr<OpenGLBuffer<T>> (new OpenGLBuffer<T>(v.size (), v.data ())) { }
  explicit OpenGLBufferPtr (const BufferPtr<T> & b)
  : std::shared_ptr<OpenGLBuffer<T>> (new OpenGLBuffer<T>(b)) { }
  explicit OpenGLBufferPtr (const Buffer<T> & b)
  : std::shared_ptr<OpenGLBuffer<T>> (new OpenGLBuffer<T>(b)) { }
};

class OpenGLTexture
{
public:
  explicit OpenGLTexture (int width, int height, const BufferPtr<unsigned char> & data, 
                          GLint internalformat = GL_RGB, GLint format = GL_RGB)
  {
    int t = 0;

    if (format == GL_RGB)
      t = 3;
    else if (format == GL_RGBA)
      t = 4;

    assert ((width * height * t) == static_cast<int> (data->size ()));

    init (width, height, &data[0], internalformat, format);
  }
  explicit OpenGLTexture (int width, int height, const void * data, 
                          GLint internalformat = GL_RGB, GLint format = GL_RGB)
  {
    init (width, height, data, internalformat, format);
  }
  ~OpenGLTexture ();
  GLuint id () { return id_; }
  bool allocated () { return allocated_; }
  // Bind to texture unit 0 (the only unit glgrib uses)
  void bind (GLuint unit)
  {
    if (unit != 0)
      throw std::runtime_error ("Unexpected texture unit");
    glActiveTexture (GL_TEXTURE0); 
    glBindTexture (GL_TEXTURE_2D, id_);
  }
  // Wrap modes in s and t (GL_REPEAT, GL_CLAMP_TO_EDGE...)
  void setWrap (GLint, GLint);
  // Build the mipmaps and filter with GL_LINEAR_MIPMAP_LINEAR
  void generateMipmap ();
private:
  void init (int, int, const void *, GLint, GLint);
  bool allocated_ = false;
  GLuint id_;
};

class OpenGLTexturePtr : public std::shared_ptr<OpenGLTexture>
{
public:
  OpenGLTexturePtr () = default;
  explicit OpenGLTexturePtr (int width, int height, const BufferPtr<unsigned char> & data,
                             GLint internalformat = GL_RGB, GLint format = GL_RGB)
    : std::shared_ptr<OpenGLTexture> (new OpenGLTexture (width, height, 
                                      data, internalformat, format)) { }
  explicit OpenGLTexturePtr (int width, int height, const void * data, 
                             GLint internalformat = GL_RGB, GLint format = GL_RGB)
    : std::shared_ptr<OpenGLTexture> (new OpenGLTexture (width, height, 
                                      data, internalformat, format)) { }
};

template <typename T>
class OpenGLVertexArray
{
private:

  // Copy constructor should be managed by host object
  OpenGLVertexArray (const OpenGLVertexArray & other) 
  {
  }

public:

  explicit OpenGLVertexArray (T * _object) : object (_object) {}

  OpenGLVertexArray & operator= (const OpenGLVertexArray & other)
  {
    if (this != &other) 
      clear ();
    return *this;
  }

  ~OpenGLVertexArray ()
  {
    clear ();
  }

  void render () const
  {
    bind ();
    object->render ();
    unbind ();
  }

  template <typename T0>
  void render (const T0 & a0) const
  {
    bind ();
    object->render (a0);
    unbind ();
  }

  template <typename T0, typename T1>
  void render (const T0 & a0, const T1 & a1) const
  {
    bind ();
    object->render (a0, a1);
    unbind ();
  }

  template <typename T0, typename T1, typename T2>
  void render (const T0 & a0, const T1 & a1, const T2 & a2) const
  {
    bind ();
    object->render (a0, a1, a2);
    unbind ();
  }


  void clear ()
  { 
    if (ready)
      glDeleteVertexArrays (1, &VertexArrayID);
    VertexArrayID = 0; 
    ready = false;
  }

  const T * getObject () const
  {
    return object;
  }

  void unbind () const
  {
    glBindVertexArray (0); 
  }

  void bind () const
  {
    if (! ready)
      {
        glGenVertexArrays (1, &VertexArrayID);
        ready = true;
        glBindVertexArray (VertexArrayID);
        object->setupVertexAttributes ();
      }
    else
      {
        glBindVertexArray (VertexArrayID);
      }
  }

private:

  const T * object = nullptr;
  mutable bool ready = false;
  mutable GLuint VertexArrayID = 0;
};

// glPolygonOffset of the surfaces which lines at the same scale must not enter : the speed of the winds,
// and the landscape and the land, pushed back as much so that they stay behind the speed
const float surfaceOffsetFactor = 1.0f, surfaceOffsetUnits = 64.0f;

void glInit ();

// Load and start the backend of opts.backend (Backend.h)
void glStart (const OptionsRender &);
void glStop ();

// Small constant lists of indices drawn by an object (the corners of instanced
// quads, the heads of arrows, ...), one after the other in an element buffer
// (client-side index arrays are not allowed in a core profile). bind attaches
// the buffer to the vertex array being set up (setupVertexAttributes); draw and
// drawInstanced draw list k with the vertex array bound
class OpenGLElements
{
public:
  OpenGLElements (std::initializer_list<std::vector<unsigned int>>);
  void bind () const;
  void draw (GLenum, int k = 0) const;
  void drawInstanced (GLenum, GLsizei, int k = 0, GLuint baseInstance = 0) const;
private:
  std::vector<unsigned int> ind;
  std::vector<size_t> offset;  // List k : ind[offset[k]] to ind[offset[k+1]-1]
  mutable OpenGLBufferPtr<unsigned int> buffer;
};

void glSetupDebug (const OptionsRender & opts);
// With render.debug.on, throw if glGetError reports an error; where : the object drawn
void glCheck (const std::string & where);
// True with render.debug.on
bool glDebugOn ();

template <typename T> GLenum getOpenGLType ();
template <> GLenum getOpenGLType<unsigned char > ();
template <> GLenum getOpenGLType<unsigned short> ();
template <> GLenum getOpenGLType<unsigned int  > ();
template <> GLenum getOpenGLType<float         > ();

namespace OpenGL
{
  const unsigned long int restart = 0xffffffff;
};


}
