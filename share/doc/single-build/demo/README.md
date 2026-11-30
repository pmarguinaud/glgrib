# Demo: GLFW and EGL in one library

A small program for [issue #7](https://github.com/pmarguinaud/glgrib/issues/7). One library,
`libdemo.so`, holds both backends, and the backend is chosen at run time. Nothing in glgrib is
changed yet. The demo tries the approach on a few hundred lines before the same is done to
glgrib.

```sh
make                   # both backends, in build/egl-glfw; needs pkg-config, opengl (GLVND), libpng,
                       # glfw3 for GLFW, egl and gbm for EGL
make BACKENDS=egl      # EGL alone, in build/egl
make BACKENDS=glfw     # GLFW alone, in build/glfw
build/egl-glfw/demo    # window (Escape closes it)
make check             # builds the three configurations, runs every offscreen mode, compares the images
```

## Three configurations

Each backend can be left out at compile time, so three builds are possible: GLFW and EGL, EGL
alone, or GLFW alone. The only compile-time choice left is which backend files to compile:

- The Makefile compiles `backend_glfw.cc` with `-DDEMO_WITH_GLFW` and `backend_egl.cc` with
  `-DDEMO_WITH_EGL`, and adds the matching `pkg-config` packages (`glfw3`; `egl gbm`).
- `backend.cc` is the only file that tests these macros. It knows which backends are compiled
  in, and asking for a missing one gives an error ("EGL backend not compiled in").
- Everything else is the same in all three builds: the OpenGL include rule, `render.cc`,
  `libOpenGL`.

| Configuration | `auto` with a display | `auto --offscreen` | `auto` without a display | Libraries of `libdemo.so` |
| --- | --- | --- | --- | --- |
| GLFW + EGL | GLFW window | EGL | EGL device 0 | libOpenGL, libglfw (libX11), libEGL, libgbm |
| EGL alone | EGL (offscreen) | EGL | EGL device 0 | libOpenGL, libEGL, libgbm (**no X11**) |
| GLFW alone | GLFW window | hidden GLFW window | error | libOpenGL, libglfw (libX11) |

EGL alone and GLFW alone behave like glgrib-egl and glgrib-glfw today. Debian could keep
separate headless and desktop packages this way, with no `dlopen` plugins needed.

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

`make check` runs each build in every offscreen mode its backends allow, 10 frames each; all the
images are identical. The combined build:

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
- EGL alone: the four EGL modes give the same image, and `--backend glfw` is refused. GLFW
  alone: the two hidden-window modes and `auto --offscreen` give the same image, and
  `--backend egl` and runs without a display are refused.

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

- **Packaging.** The combined build depends on `libglfw`, hence `libX11`. A headless install can
  use the EGL-alone build instead (see above). A combined build without X11 at install time
  would need backend plugins loaded with `dlopen`, which the demo does not do.
- Systems without GLVND. GLEW's fallback is lost, as the issue says.
