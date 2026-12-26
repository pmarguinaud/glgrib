#include "glGrib/WindowOffscreen.h"

#include <iostream>

namespace glGrib
{

WindowOffscreen::WindowOffscreen (const Options & _opts) 
{
  create (_opts);
  auto cg = getContext ();
  getScene ().setup (_opts);
  reSize (getOptions ().width, getOptions ().height);
  frames = _opts.render.offscreen.frames;
}

void WindowOffscreen::setHints ()
{
  auto cg = getContext ();
  Window::setHints ();
  glfwWindowHint (GLFW_VISIBLE, GLFW_FALSE);
}

void WindowOffscreen::run (class Shell * shell)
{
  auto cg = getContext ();
  const auto & opts = getOptions ();
  // 0 : the whole timeline
  const int n = frames > 0 ? frames : getScene ().getTimelineFrames ();
  for (int i = 0; i < n; i++)
    {
      update ();
      framebuffer (opts.offscreen.format, i);
    }
  close ();
}

}
