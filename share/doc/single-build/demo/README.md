# Demo: GLFW and EGL in one library

A small program for [issue #7](https://github.com/pmarguinaud/glgrib/issues/7). One library,
`libdemo.so`, holds both backends, and the backend is chosen at run time. Nothing in glgrib is
changed yet. The demo tries the approach on a few hundred lines before the same is done to
glgrib.

```sh
make            # needs pkg-config, glfw3, egl, gbm, opengl (GLVND), libpng
./demo          # window (Escape closes it)
make check      # every offscreen mode, images compared
```

## How it works

**OpenGL functions.** This was the obstacle (see the issue). Each source file includes `gl.h`.
It includes `<GL/gl.h>` and `<GL/glext.h>` with `GL_GLEXT_PROTOTYPES`, and the library links
with GLVND's `libOpenGL.so.0` (`pkg-config opengl`), not `libGL`. `libOpenGL` exports every
OpenGL function (1044 here, `glDebugMessageCallback` included). It sends each call to the
driver of the current context, whoever created it. So there is no GLEW and no `glewInit`. GLFW
gets `#define GLFW_INCLUDE_NONE`, so that it does not include an OpenGL header of its own.

**Backends.** `Backend` stands for glGrib's `Render`. `Backend::create` chooses at run time:

| `--backend` | What it does | glGrib today |
| --- | --- | --- |
| `glfw` | A window; with `--offscreen`, a hidden window and a framebuffer object | `Window`, `WindowOffscreen` (GLFW build) |
| `egl` | A context without surface and a framebuffer object | `Batch`, `eglDisplay` (EGL build) |
| `auto` (default) | `glfw` if `DISPLAY` or `WAYLAND_DISPLAY` is set and there is no `--offscreen`; otherwise `egl`. If GLFW fails, it falls back to EGL. | — |

The EGL display is also chosen at run time:
- `--egl-gbm PATH`: GBM on a DRM render node. glGrib makes this choice at compile time
  (`GLGRIB_USE_GBM`).
- `--egl-device N`: device `N` of `EGL_EXT_device_enumeration`.
- Otherwise, the default display when there is an X11 or Wayland display, and device 0 when there
  is none.

`--glfw-context egl` makes GLFW create its own context through EGL instead of GLX. `libOpenGL`
dispatches the calls in that case too.

| File | Contents |
| --- | --- |
| `gl.h` | The OpenGL include rule above |
| `demo.h` | `Options`, `Scene`, `Backend` |
| `render.cc` | OpenGL code shared by both backends: shaders, VAO, framebuffer object, PNG output |
| `backend.cc` | Run-time choice of the backend |
| `backend_glfw.cc` | GLFW backend |
| `backend_egl.cc` | EGL backend (default display, device, GBM) |
| `main.cc` | Command line, executable `demo` |
| `check.sh` | Runs every offscreen mode and compares the images |

## Results (Mesa 25.2, Intel MTL, Ubuntu 24.04)

The same binary was run in 6 offscreen modes, 10 frames each:

| Mode | Command | Pixels that differ from `egl` |
| --- | --- | --- |
| EGL, default display | `--backend egl` | 0 (reference) |
| EGL, device 0 | `--backend egl --egl-device 0` | 0 |
| EGL, GBM | `--backend egl --egl-gbm /dev/dri/renderD128` | 0 |
| No display (auto → EGL device 0) | `env -u DISPLAY -u WAYLAND_DISPLAY ./demo` | 0 |
| GLFW, GLX context, hidden window | `--backend glfw --offscreen` | 0 |
| GLFW, EGL context, hidden window | `--backend glfw --offscreen --glfw-context egl` | 0 |

- The interactive window works.
- `--debug` (debug context and `glDebugMessageCallback`) works with EGL.
- `ldd libdemo.so` shows `libOpenGL`, `libGLdispatch`, `libEGL`, `libglfw`, `libgbm`, and no
  `libGL`, `libGLX` or GLEW.

## Found on the way (to apply in glGrib)

1. **`eglChooseConfig` finds no config on a device display.** `EGL_SURFACE_TYPE` defaults to
   `EGL_WINDOW_BIT`, and device displays have no windows. glGrib's `eglDisplay::setup` uses the
   same attributes. `glgrib-egl --render.egl.device 0` still works, but only by luck: it ignores
   `numConfig` and creates its context with a config that was never set (presumably null, which
   Mesa accepts as "no config"). The demo asks for `EGL_SURFACE_TYPE, 0`, since a context
   without surface needs no surface type, and checks that a config was found.
2. **The EGL build does not start without a display.** With no `DISPLAY`,
   `eglGetDisplay (EGL_DEFAULT_DISPLAY)` takes Mesa's X11 platform and `eglInitialize` fails.
   `glgrib-egl` does the same today with its default `--render.egl.device -1`: "EGL is not
   initialized" (checked; it works with `--render.egl.device 0`). The demo takes device 0 when no
   display is set.

## Not covered yet

- **Packaging.** `libdemo.so` depends on `libglfw`, so `libX11` comes too, even for headless use
  (`ldd` shows it). If that matters for the Debian packages, the alternative of the issue still
  holds: a core library plus two small backend plugins loaded with `dlopen`. The demo can be
  split that way if needed.
- Systems without GLVND. GLEW's fallback is lost, as the issue says.
