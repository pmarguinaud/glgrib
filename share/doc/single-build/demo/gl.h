#pragma once

// The one rule of the library: every translation unit gets the OpenGL functions
// from the system headers, with their prototypes, and the program links with
// GLVND's libOpenGL. libOpenGL dispatches each call to the driver of the current
// context, whether GLFW created it (through GLX or EGL) or EGL did. No GLEW, no
// loader, no glewInit.

#define GL_GLEXT_PROTOTYPES
#include <GL/gl.h>
#include <GL/glext.h>
