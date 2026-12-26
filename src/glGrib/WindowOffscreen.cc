#include "glGrib/WindowOffscreen.h"

#include <iostream>

namespace glGrib
{

WindowOffscreen::WindowOffscreen (const Options & _opts) 
{
  create (_opts);
  try
    {
      auto cg = getContext ();
      getScene ().setup (_opts);
      reSize (getOptions ().width, getOptions ().height);
    }
  catch (...)
    {
      // ~WindowOffscreen is not called
      destroy ();
      throw;
    }
}

void WindowOffscreen::setHints ()
{
  auto cg = getContext ();
  Window::setHints ();
  glfwWindowHint (GLFW_VISIBLE, GLFW_FALSE);
}

void WindowOffscreen::run (class Shell * shell)
{
  // Review, diff or frames of the scene, as Batch (EGL)
  auto cg = getContext ();
  renderOffscreen ();
}

}
