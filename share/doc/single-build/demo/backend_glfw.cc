// GLFW backend, plugin glfw.so : a window (glGrib's Window), or a hidden window and a framebuffer
// object (glGrib's WindowOffscreen)

#include "gl.h"
#include "demo.h"

// GLFW must not include an OpenGL header of its own : gl.h did it
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <cstdio>
#include <stdexcept>

namespace demo
{

namespace
{

void errorCallback (int code, const char * description)
{
  fprintf (stderr, "GLFW error 0x%x: %s\n", code, description);
}

void keyCallback (GLFWwindow * window, int key, int, int action, int)
{
  if ((key == GLFW_KEY_ESCAPE) && (action == GLFW_PRESS))
    glfwSetWindowShouldClose (window, GLFW_TRUE);
}

class BackendGLFW : public Backend
{
public:
  explicit BackendGLFW (const Options & o) : opts (o) {}
  bool setup ();
  ~BackendGLFW ();
  void run () override;
private:
  Options opts;
  GLFWwindow * window = nullptr;
  bool init = false;
};

bool BackendGLFW::setup ()
{
  glfwSetErrorCallback (errorCallback);

  // Fails without X11 or Wayland display
  if (! (init = glfwInit ()))
    return false;

  glfwWindowHint (GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint (GLFW_CONTEXT_VERSION_MINOR, 3);
  glfwWindowHint (GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
  glfwWindowHint (GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
  glfwWindowHint (GLFW_OPENGL_DEBUG_CONTEXT, opts.debug ? GLFW_TRUE : GLFW_FALSE);
  glfwWindowHint (GLFW_VISIBLE, opts.offscreen ? GLFW_FALSE : GLFW_TRUE);

  if (opts.glfwContext == "egl")
    glfwWindowHint (GLFW_CONTEXT_CREATION_API, GLFW_EGL_CONTEXT_API);
  else if (opts.glfwContext != "native")
    throw std::runtime_error ("Unknown GLFW context API " + opts.glfwContext);

  window = glfwCreateWindow (opts.width, opts.height, "demo", nullptr, nullptr);
  if (window == nullptr)
    return false;

  glfwMakeContextCurrent (window);
  glfwSwapInterval (1);
  glfwSetKeyCallback (window, keyCallback);

  return true;
}

BackendGLFW::~BackendGLFW ()
{
  if (window)
    glfwDestroyWindow (window);
  if (init)
    glfwTerminate ();
}

void BackendGLFW::run ()
{
  printInfo (std::string ("glfw (") + opts.glfwContext + " context"
           + (opts.offscreen ? ", hidden window)" : ")"));

  Scene scene (opts);

  if (opts.offscreen)
    {
      runOffscreen (opts, scene);
      return;
    }

  for (int i = 0; ! glfwWindowShouldClose (window); i++)
    {
      if ((opts.frames > 0) && (i >= opts.frames))
        break;
      int w, h;
      glfwGetFramebufferSize (window, &w, &h);
      scene.draw (i, w, h);
      glfwSwapBuffers (window);
      glfwPollEvents ();
    }
}

}

}

// Plugin entry points (demo.h)
const int demo_backend_abi = demo::backendABI;

demo::Backend * demo_backend_create (const demo::Options & opts)
{
  using namespace demo;
  std::unique_ptr<BackendGLFW> b (new BackendGLFW (opts));
  if (! b->setup ())
    return nullptr;
  return b.release ();
}
