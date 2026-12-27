// GLFW backend, plugin glfw.so : Window, WindowOffscreen (Backend.h)

#include "glGrib/Backend.h"
#include "glGrib/Window.h"
#include "glGrib/WindowOffscreen.h"

#include <cstdio>

namespace glGrib
{

namespace
{

void errorCallback (int c, const char * desc)
{
  // Reported; the caller checks the result of the GLFW function
  fprintf (stderr, "Error: %4d | %s\n", c, desc);
}

class BackendGLFW : public Backend
{
public:
  bool start (const OptionsRender &, bool quiet) override
  {
    // Quiet : no error message if GLFW cannot start, another backend will be tried
    glfwSetErrorCallback (quiet ? nullptr : errorCallback);
    if (! glfwInit ())
      {
        if (! quiet)
          fprintf (stderr, "Failed to initialize GLFW\n");
        return false;
      }
    glfwSetErrorCallback (errorCallback);
    return true;
  }
  void stop () override
  {
    Window::destroyRoot ();
    glfwTerminate ();
  }
  void makeRootCurrent () override
  {
    Window::makeRootCurrent ();
  }
  Render * createRender (const Options & opts) override
  {
    if (opts.render.offscreen.on)
      return new WindowOffscreen (opts);
    return new Window (opts);
  }
  bool isInteractive () const override
  {
    return true;
  }
  std::string getKeysHelp () override
  {
    // Local key names need GLFW, which needs a display
    glfwSetErrorCallback (nullptr);
    bool init = glfwInit ();
    std::string help = Window::getHelp (init);
    if (init)
      glfwTerminate ();
    return help;
  }
  bool getScreenSize (int * width, int * height) override
  {
    Window::getScreenSize (width, height);
    return true;
  }
  void postEmptyEvent () override
  {
    glfwPostEmptyEvent ();
  }
};

}

}

const int glgrib_backend_abi = glGrib::backendABI;

glGrib::Backend * glgrib_backend_create ()
{
  return new glGrib::BackendGLFW ();
}
