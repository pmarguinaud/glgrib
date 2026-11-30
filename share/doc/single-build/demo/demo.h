#pragma once

#include <memory>
#include <string>

namespace demo
{

struct Options
{
  std::string backend = "auto";  // auto, glfw, egl
  bool offscreen = false;        // render to a framebuffer object, write PNG files
  int width = 800, height = 600;
  int frames = 0;                // 0 : until the window is closed (1 when offscreen)
  std::string out = "demo.png";  // PNG file of offscreen rendering; %N is replaced by the frame number
  std::string glfwContext = "native"; // GLFW context creation API : native (GLX on X11) or egl
  int eglDevice = -1;            // EGL device (EGL_EXT_device_enumeration); -1 : default display
  std::string eglGbm;            // DRM render node for EGL on GBM (eg /dev/dri/renderD128)
  bool debug = false;            // debug context and glDebugMessageCallback
};

// What both backends draw (render.cc); needs a current OpenGL context
class Scene
{
public:
  explicit Scene (const Options &);
  ~Scene ();
  void draw (int frame, int width, int height);
private:
  unsigned int program = 0, vao = 0, vbo = 0;
};

// Print the strings of the current context
void printInfo (const std::string & backend);

// Draw opts.frames frames into a framebuffer object and write them as PNG files;
// both backends call it once their context is current
void runOffscreen (const Options & opts, Scene & scene);

// A way of getting an OpenGL context; glGrib's Render
class Backend
{
public:
  virtual ~Backend () {}
  virtual void run () = 0;
  // Select a backend at run time; see demo.cc for auto
  static std::unique_ptr<Backend> create (const Options &);
  // Backends compiled in, eg "glfw egl"
  static std::string compiled ();
};

// Both return nullptr when the backend cannot start (no display for GLFW);
// each one exists only when its backend is compiled in
std::unique_ptr<Backend> createGLFW (const Options &);
std::unique_ptr<Backend> createEGL (const Options &);

}
