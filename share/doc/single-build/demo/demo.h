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

// A way of getting an OpenGL context; glGrib's Render. Each backend is a plugin,
// LIBDIR/demo-backends/NAME.so, loaded with dlopen (backend.cc)
class Backend
{
public:
  virtual ~Backend () {}
  virtual void run () = 0;
  // Select and load a backend at run time; see backend.cc for auto
  static std::unique_ptr<Backend> create (const Options &);
  // Directory of the backend plugins, and a report of the known ones for --help
  static std::string directory ();
  static std::string report ();
};

// Version of the interface between libdemo.so and its plugins (the classes of this
// file); a plugin built with another version is refused
const int backendABI = 1;

}

// The two symbols every plugin exports; plugins are compiled with
// -fvisibility=hidden, and these are their only exported symbols.
// demo_backend_create returns nullptr when the backend cannot start (eg GLFW
// without a display), and throws on other errors
#define DEMO_BACKEND_EXPORT extern "C" __attribute__ ((visibility ("default")))
DEMO_BACKEND_EXPORT const int demo_backend_abi;
DEMO_BACKEND_EXPORT demo::Backend * demo_backend_create (const demo::Options &);
