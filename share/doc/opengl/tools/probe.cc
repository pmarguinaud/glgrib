// Probe of the OpenGL infrastructure of glgrib (Program, OpenGL.h, Png, Bitmap,
// Container) ; each case reproduces one problem of OPENGL.md.
// Usage : probe CASE [ARGS] ; see tools/run.sh

#include "glGrib/Batch.h"
#include "glGrib/Backend.h"
#include "glGrib/Program.h"
#include "glGrib/OpenGL.h"
#include "glGrib/Png.h"
#include "glGrib/Bitmap.h"
#include "glGrib/Container.h"
#include "glGrib/Resolve.h"

#include <dirent.h>
#include <fstream>
#include <iostream>
#include <set>
#include <string>
#include <vector>

namespace
{

glGrib::Options makeOptions (std::vector<std::string> args)
{
  glGrib::Options opts;
  args.insert (args.begin (), "glgrib");
  args.push_back ("--render.backend");
  args.push_back ("egl");
  args.push_back ("--render.offscreen.on");
  std::vector<const char *> argv;
  for (const auto & a : args)
    argv.push_back (a.c_str ());
  if (! opts.parse (argv.size (), argv.data ()))
    throw std::runtime_error ("Bad options");
  return opts;
}

// Every program of share/glgrib/shaders : compile and link it
void programs ()
{
  std::string dir = glGrib::Resolve ("shaders");
  std::set<std::string> names;
  DIR * d = opendir (dir.c_str ());
  while (struct dirent * e = readdir (d))
    {
      std::string n = e->d_name;
      size_t p = n.find ('.');
      if ((p != std::string::npos) && (p > 0))
        names.insert (n.substr (0, p));
    }
  closedir (d);
  int ok = 0, ko = 0;
  for (const auto & n : names)
    {
      try
        {
          glGrib::Program * p = glGrib::Program::load (n);
          GLint nu = 0;
          glGetProgramiv (p->getId (), GL_ACTIVE_UNIFORMS, &nu);
          std::cout << "program " << n << " : linked, " << nu << " active uniforms" << std::endl;
          ok++;
        }
      catch (const std::exception & e)
        {
          std::cout << "program " << n << " : " << e.what () << std::endl;
          ko++;
        }
    }
  std::cout << ok << " programs linked, " << ko << " failed" << std::endl;
}

// Context versions given by getOpenGLVersion
void version ()
{
  for (float v : {3.3f, 4.0f, 4.1f, 4.2f, 4.3f, 4.4f, 4.5f, 4.6f})
    {
      auto r = glGrib::getOpenGLVersion (v);
      std::cout << "opengl.version " << v << " -> major " << r.major << " minor " << r.minor << std::endl;
    }
}

// Context actually created, and the GL_EXTENSIONS string of glSetupDebug
void context ()
{
  GLint major = 0, minor = 0, mask = 0, flags = 0;
  glGetIntegerv (GL_MAJOR_VERSION, &major);
  glGetIntegerv (GL_MINOR_VERSION, &minor);
  glGetIntegerv (GL_CONTEXT_PROFILE_MASK, &mask);
  glGetIntegerv (GL_CONTEXT_FLAGS, &flags);
  std::cout << "GL_VERSION " << glGetString (GL_VERSION) << std::endl;
  std::cout << "GL_SHADING_LANGUAGE_VERSION " << glGetString (GL_SHADING_LANGUAGE_VERSION) << std::endl;
  std::cout << "context " << major << "." << minor << (mask & GL_CONTEXT_CORE_PROFILE_BIT ? " core" : " compatibility")
            << ", flags 0x" << std::hex << flags << std::dec << std::endl;
  while (glGetError () != GL_NO_ERROR);
  const GLubyte * ext = glGetString (GL_EXTENSIONS);
  GLenum err = glGetError ();
  std::cout << "glGetString (GL_EXTENSIONS) = " << (ext ? "not null" : "null")
            << ", glGetError = 0x" << std::hex << err << std::dec << std::endl;
  GLint bindings = 0, vblocks = 0, fblocks = 0, ublocks = 0;
  glGetIntegerv (GL_MAX_SHADER_STORAGE_BUFFER_BINDINGS, &bindings);
  glGetIntegerv (GL_MAX_VERTEX_SHADER_STORAGE_BLOCKS, &vblocks);
  glGetIntegerv (GL_MAX_FRAGMENT_SHADER_STORAGE_BLOCKS, &fblocks);
  glGetIntegerv (GL_MAX_VERTEX_UNIFORM_COMPONENTS, &ublocks);
  std::cout << "GL_RENDERER " << glGetString (GL_RENDERER) << std::endl;
  std::cout << "GL_MAX_SHADER_STORAGE_BUFFER_BINDINGS " << bindings 
            << ", GL_MAX_VERTEX_SHADER_STORAGE_BLOCKS " << vblocks
            << ", GL_MAX_FRAGMENT_SHADER_STORAGE_BLOCKS " << fblocks 
            << ", GL_MAX_VERTEX_UNIFORM_COMPONENTS " << ublocks << std::endl;
  GLint align = 0, palign = 0;
  glGetIntegerv (GL_UNPACK_ALIGNMENT, &align);
  glGetIntegerv (GL_PACK_ALIGNMENT, &palign);
  std::cout << "GL_UNPACK_ALIGNMENT " << align << ", GL_PACK_ALIGNMENT " << palign << std::endl;
}

// A program that cannot be loaded stays in the cache
void failcache ()
{
  for (int i = 0; i < 2; i++)
    {
      try
        {
          glGrib::Program * p = glGrib::Program::load ("NOSUCH");
          GLuint id = p->getId ();
          std::cout << "load " << i << " : no exception, programID " << id
                    << ", glIsProgram " << int (glIsProgram (id)) << std::endl;
        }
      catch (const std::exception & e)
        {
          std::cout << "load " << i << " : exception " << e.what () << std::endl;
        }
    }
}

void writeBMP (const std::string & file, int w, int h, int bpp, bool topdown = false)
{
  int rowsize = ((w * bpp / 8) + 3) & ~3;
  int size = 54 + rowsize * h;
  std::vector<unsigned char> b (size, 0);
  auto s4 = [&] (int off, int v) { for (int i = 0; i < 4; i++) b[off+i] = (v >> (8 * i)) & 0xff; };
  b[0] = 'B'; b[1] = 'M';
  s4 (2, size); s4 (10, 54); s4 (14, 40); s4 (18, w); s4 (22, topdown ? -h : h);
  b[26] = 1; b[28] = bpp;
  // Pixel (i, j) : blue = i, green = j, red = 200
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++)
      {
        unsigned char * p = &b[54 + j * rowsize + i * bpp / 8];
        p[0] = i; p[1] = j; p[2] = 200;
      }
  std::ofstream (file, std::ios::binary).write (reinterpret_cast<char *> (b.data ()), size);
}

// Bitmap : rows padded to 4 bytes ; truncated file
void bitmap (const std::string & dir)
{
  for (int w : {4, 3, 5})
    {
      std::string file = dir + "/w" + std::to_string (w) + ".bmp";
      writeBMP (file, w, 2, 24);
      glGrib::BufferPtr<unsigned char> rgb;
      int W, H;
      glGrib::Bitmap (file, rgb, &W, &H);
      int bad = 0;
      for (int j = 0; j < H; j++)
        for (int i = 0; i < W; i++)
          {
            unsigned char * p = &rgb[3 * (j * W + i)];
            if ((p[0] != 200) || (p[1] != j) || (p[2] != i))
              bad++;
          }
      std::cout << "BMP " << W << "x" << H << " 24 bits : " << bad << " wrong pixels of " << W * H << std::endl;
    }
  {
    std::string file = dir + "/w4_32.bmp";
    writeBMP (file, 4, 2, 32);
    glGrib::BufferPtr<unsigned char> rgb;
    int W, H;
    glGrib::Bitmap (file, rgb, &W, &H);
    std::cout << "BMP 4x2 32 bits : read as " << W << "x" << H << ", no error, first pixel "
              << int (rgb[0]) << "," << int (rgb[1]) << "," << int (rgb[2]) << std::endl;
  }
  {
    std::string file = dir + "/topdown.bmp";
    writeBMP (file, 4, 2, 24, true);
    glGrib::BufferPtr<unsigned char> rgb;
    int W = 0, H = 0;
    try
      {
        glGrib::Bitmap (file, rgb, &W, &H);
        std::cout << "BMP 4x-2 (top-down) : read as " << W << "x" << H << std::endl;
      }
    catch (const std::exception & e)
      {
        std::cout << "BMP 4x-2 (top-down) : exception " << e.what () << std::endl;
      }
  }
  {
    std::string file = dir + "/short.bmp";
    std::ofstream (file).write ("BM", 2);
    glGrib::BufferPtr<unsigned char> rgb;
    int W = -1, H = -1;
    try
      {
        glGrib::Bitmap (file, rgb, &W, &H);
        std::cout << "BMP of 2 bytes : no exception, " << W << "x" << H << std::endl;
      }
    catch (const std::exception & e)
      {
        std::cout << "BMP of 2 bytes : exception " << e.what () << std::endl;
      }
  }
}

// WritePng : errors
void png (const std::string & dir)
{
  glGrib::BufferPtr<unsigned char> rgb (3 * 4 * 4);
  for (size_t i = 0; i < rgb->size (); i++)
    rgb[i] = i;
  for (std::string file : {dir + "/ok.png", std::string ("/dev/full"), dir + "/nodir/x.png"})
    {
      try
        {
          glGrib::WritePng (file, 4, 4, rgb, "options");
          std::cout << "WritePng " << file << " : no exception" << std::endl;
        }
      catch (const std::exception & e)
        {
          std::cout << "WritePng " << file << " : exception " << e.what () << std::endl;
        }
    }
  {
    // Truncated PNG : libpng fails in png_read_image and longjmps
    const int n = 256;
    glGrib::BufferPtr<unsigned char> big (3 * n * n);
    for (size_t i = 0; i < big->size (); i++)
      big[i] = (i * 7919) % 251;
    glGrib::WritePng (dir + "/big.png", n, n, big, "");
    std::ifstream in (dir + "/big.png", std::ios::binary);
    std::string bytes ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char> ());
    std::ofstream (dir + "/truncated.png", std::ios::binary).write (bytes.data (), bytes.size () / 2);
    try
      {
        int w, h;
        glGrib::BufferPtr<unsigned char> px;
        glGrib::ReadPng (dir + "/truncated.png", &w, &h, px, GL_RGB);
        std::cout << "ReadPng truncated.png : no exception" << std::endl;
      }
    catch (const std::exception & e)
      {
        std::cout << "ReadPng truncated.png : exception " << e.what () << std::endl;
      }
  }
  try
    {
      int w, h;
      glGrib::BufferPtr<unsigned char> px;
      glGrib::ReadPng (dir + "/ok.png", &w, &h, px, GL_RED);
      std::cout << "ReadPng GL_RED : no exception" << std::endl;
    }
  catch (const std::exception & e)
    {
      std::cout << "ReadPng GL_RED : exception " << e.what () << std::endl;
    }
}

// Container : file that is not GRIB
void container (const std::string & dir)
{
  std::string file = dir + "/notgrib.txt";
  std::ofstream (file) << "not a GRIB file\n";
  glGrib::Container * c = glGrib::Container::create (file);
  c->buildIndex ();
  std::cout << "Container " << file << " : index built, hasExt (x) = " << c->hasExt ("x") << std::endl;
  // getNextExt was replaced by size and getExt (PR #46) : the first message, if any
  std::cout << "size () ..." << std::endl;
  const size_t size = c->size ();
  const std::string n = size > 0 ? c->getExt (0) : "";
  std::cout << "size () = " << size << ", first = '" << n << "'" << std::endl;
  delete c;
}

// Field draws on a batch, its clone deleted while the first context is current
long countPixels (const std::string & file)
{
  int w, h;
  glGrib::BufferPtr<unsigned char> px;
  glGrib::ReadPng (file, &w, &h, px, GL_RGB);
  long n = 0;
  for (int i = 0; i < w * h; i++)
    if (px[3*i+0] || px[3*i+1] || px[3*i+2])
      n++;
  return n;
}

void clone (const std::string & dir, const std::vector<std::string> & args)
{
  glGrib::Options opts = makeOptions (args);
  glGrib::glStart (opts.render);
  {
    glGrib::Batch * a = new glGrib::Batch (opts);
    a->getContext ();
    a->framebuffer (dir + "/A1.png");
    glGrib::Render * b = a->clone (true);
    b->getContext ();
    b->framebuffer (dir + "/B1.png");
    a->getContext ();
    delete b;
    a->getContext ();
    a->framebuffer (dir + "/A2.png");
    std::cout << "non-black pixels : A before " << countPixels (dir + "/A1.png")
              << ", clone " << countPixels (dir + "/B1.png")
              << ", A after deleting the clone " << countPixels (dir + "/A2.png") << std::endl;
    delete a;
  }
  glGrib::glStop ();
}

}

// Two Batch objects that do not share their contexts
void two (const std::string & dir, const std::vector<std::string> & args)
{
  glGrib::Options opts = makeOptions (args);
  glGrib::glStart (opts.render);
  {
    glGrib::Batch * a = new glGrib::Batch (opts);
    a->getContext ();
    a->framebuffer (dir + "/T1.png");
    glGrib::Batch * b = new glGrib::Batch (opts);
    b->getContext ();
    b->framebuffer (dir + "/T2.png");
    std::cout << "non-black pixels : first context " << countPixels (dir + "/T1.png") 
              << ", second context " << countPixels (dir + "/T2.png") << std::endl;
    delete b;
    delete a;
  }
  glGrib::glStop ();
}

int main (int argc, const char * argv[])
{
  std::string which = argc > 1 ? argv[1] : "programs";
  std::string dir = argc > 2 ? argv[2] : ".";

  if (which == "version")
    {
      version ();
      return 0;
    }
  if (which == "bitmap")
    {
      bitmap (dir);
      return 0;
    }
  if (which == "png")
    {
      png (dir);
      return 0;
    }
  if (which == "container")
    {
      container (dir);
      return 0;
    }
  if ((which == "clone") || (which == "two"))
    {
      std::vector<std::string> args;
      for (int i = 3; i < argc; i++)
        args.push_back (argv[i]);
      if (which == "clone")
        clone (dir, args);
      else
        two (dir, args);
      return 0;
    }

  glGrib::Options opts = makeOptions ({"--render.width", "64", "--render.height", "64"});
  glGrib::glStart (opts.render);
  {
    glGrib::Batch batch (opts);
    batch.getContext ();
    if (which == "programs")
      programs ();
    else if (which == "context")
      context ();
    else if (which == "failcache")
      failcache ();
  }
  glGrib::glStop ();
  return 0;
}
