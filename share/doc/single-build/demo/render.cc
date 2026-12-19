// Backend-independent OpenGL code : the same functions, from the same library
// (libOpenGL), whatever created the context

#include "gl.h"
#include "demo.h"

#include <png.h>

#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <vector>

namespace demo
{

namespace
{

const char * vertexShader = R"(
#version 330 core
layout (location = 0) in vec2 pos;
layout (location = 1) in vec3 col;
uniform float angle;
uniform float aspect;
out vec3 color;
void main ()
{
  float c = cos (angle), s = sin (angle);
  vec2 p = mat2 (c, s, -s, c) * pos;
  gl_Position = vec4 (p.x / aspect, p.y, 0., 1.);
  color = col;
}
)";

const char * fragmentShader = R"(
#version 330 core
in vec3 color;
out vec4 frag;
void main ()
{
  frag = vec4 (color, 1.);
}
)";

unsigned int compile (GLenum type, const char * src)
{
  unsigned int shader = glCreateShader (type);
  glShaderSource (shader, 1, &src, nullptr);
  glCompileShader (shader);
  GLint ok;
  glGetShaderiv (shader, GL_COMPILE_STATUS, &ok);
  if (! ok)
    {
      char log[1024];
      glGetShaderInfoLog (shader, sizeof (log), nullptr, log);
      throw std::runtime_error (std::string ("Shader: ") + log);
    }
  return shader;
}

void GLAPIENTRY debugCallback (GLenum, GLenum type, GLuint, GLenum severity,
                               GLsizei, const GLchar * message, const void *)
{
  fprintf (stderr, "GL debug: type = 0x%x, severity = 0x%x, %s\n", type, severity, message);
}

void writePNG (const std::string & path, int width, int height, const std::vector<unsigned char> & rgba)
{
  FILE * fp = fopen (path.c_str (), "wb");
  if (fp == nullptr)
    throw std::runtime_error ("Cannot open " + path);
  png_structp png = png_create_write_struct (PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
  png_infop info = png_create_info_struct (png);
  png_init_io (png, fp);
  png_set_IHDR (png, info, width, height, 8, PNG_COLOR_TYPE_RGBA, PNG_INTERLACE_NONE,
                PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
  png_write_info (png, info);
  // OpenGL rows go upwards
  for (int j = height - 1; j >= 0; j--)
    png_write_row (png, const_cast<unsigned char *> (&rgba[4 * width * j]));
  png_write_end (png, nullptr);
  png_destroy_write_struct (&png, &info);
  fclose (fp);
}

}

Scene::Scene (const Options & opts)
{
  if (opts.debug)
    {
      // OpenGL 4.3 / KHR_debug : no loader needed either
      glEnable (GL_DEBUG_OUTPUT);
      glDebugMessageCallback (debugCallback, nullptr);
    }

  unsigned int vs = compile (GL_VERTEX_SHADER, vertexShader);
  unsigned int fs = compile (GL_FRAGMENT_SHADER, fragmentShader);
  program = glCreateProgram ();
  glAttachShader (program, vs);
  glAttachShader (program, fs);
  glLinkProgram (program);
  glDeleteShader (vs);
  glDeleteShader (fs);

  const float data[] =
  {
  //  x       y       r   g   b
     0.0f,   0.8f,   1., 0., 0.,
    -0.69f, -0.4f,   0., 1., 0.,
     0.69f, -0.4f,   0., 0., 1.,
  };

  glGenVertexArrays (1, &vao);
  glBindVertexArray (vao);
  glGenBuffers (1, &vbo);
  glBindBuffer (GL_ARRAY_BUFFER, vbo);
  glBufferData (GL_ARRAY_BUFFER, sizeof (data), data, GL_STATIC_DRAW);
  glEnableVertexAttribArray (0);
  glVertexAttribPointer (0, 2, GL_FLOAT, GL_FALSE, 5 * sizeof (float), nullptr);
  glEnableVertexAttribArray (1);
  glVertexAttribPointer (1, 3, GL_FLOAT, GL_FALSE, 5 * sizeof (float), (void *)(2 * sizeof (float)));
  glBindVertexArray (0);
}

Scene::~Scene ()
{
  glDeleteBuffers (1, &vbo);
  glDeleteVertexArrays (1, &vao);
  glDeleteProgram (program);
}

void Scene::draw (int frame, int width, int height)
{
  glViewport (0, 0, width, height);
  glClearColor (0.1f, 0.1f, 0.2f, 1.0f);
  glClear (GL_COLOR_BUFFER_BIT);
  glUseProgram (program);
  glUniform1f (glGetUniformLocation (program, "angle"), 0.05f * frame);
  glUniform1f (glGetUniformLocation (program, "aspect"), float (width) / float (height));
  glBindVertexArray (vao);
  glDrawArrays (GL_TRIANGLES, 0, 3);
  glBindVertexArray (0);
  glUseProgram (0);
}

void printInfo (const std::string & backend)
{
  printf ("backend    : %s\n", backend.c_str ());
  printf ("GL_VENDOR  : %s\n", glGetString (GL_VENDOR));
  printf ("GL_RENDERER: %s\n", glGetString (GL_RENDERER));
  printf ("GL_VERSION : %s\n", glGetString (GL_VERSION));
}

void runOffscreen (const Options & opts, Scene & scene)
{
  const int w = opts.width, h = opts.height;

  // Framebuffer object : the EGL context has no surface, the GLFW window is hidden
  unsigned int fbo, rbo;
  glGenFramebuffers (1, &fbo);
  glBindFramebuffer (GL_FRAMEBUFFER, fbo);
  glGenRenderbuffers (1, &rbo);
  glBindRenderbuffer (GL_RENDERBUFFER, rbo);
  glRenderbufferStorage (GL_RENDERBUFFER, GL_RGBA8, w, h);
  glFramebufferRenderbuffer (GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rbo);

  if (glCheckFramebufferStatus (GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
    throw std::runtime_error ("Framebuffer is not complete");

  std::vector<unsigned char> rgba (4 * w * h);

  const int frames = opts.frames > 0 ? opts.frames : 1;

  for (int i = 0; i < frames; i++)
    {
      scene.draw (i, w, h);
      glReadPixels (0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data ());

      std::string path = opts.out;
      auto pos = path.find ("%N");
      if (pos != std::string::npos)
        {
          char n[16];
          snprintf (n, sizeof (n), "%4.4d", i);
          path.replace (pos, 2, n);
        }
      else if (i < frames - 1)
        {
          continue; // Only the last frame
        }

      writePNG (path, w, h, rgba);
      printf ("wrote %s\n", path.c_str ());
    }

  glBindFramebuffer (GL_FRAMEBUFFER, 0);
  glDeleteRenderbuffers (1, &rbo);
  glDeleteFramebuffers (1, &fbo);
}

}
