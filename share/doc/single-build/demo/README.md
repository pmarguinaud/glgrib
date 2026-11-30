# Demo: GLFW and EGL as plugins

A small program for [issue #7](https://github.com/pmarguinaud/glgrib/issues/7). The executable
and its library, `libdemo.so`, contain no backend. Each backend is a plugin loaded with `dlopen`
at run time, and the backend is chosen at run time too. Nothing in glgrib is changed yet. The demo
tries the approach on a few hundred lines before the same is done to glgrib.

```sh
make                   # needs pkg-config, opengl (GLVND), libpng, glfw3 for GLFW, egl and gbm for EGL
build/bin/demo         # window (Escape closes it)
build/bin/demo --help  # lists the backends found, and why the others cannot be used
make install PREFIX=/some/dir
make check             # installs several sets of plugins, runs every offscreen mode, compares the images
```

An earlier version of this demo (PR #13) chose the backends at compile time instead: three
builds (GLFW and EGL, EGL alone, GLFW alone) selected with `BACKENDS`. The plugins give the same
three cases with a single build. Which backends are present is decided by which plugins are
installed.

## Plugins

The build directory has the layout of an installation:

| File | Contents | Libraries |
| --- | --- | --- |
| `bin/demo` | Command line (`main.cc`) | `libdemo.so` (rpath `$ORIGIN/../lib`) |
| `lib/libdemo.so` | Rendering (`render.cc`), loading and choosing backends (`backend.cc`) | libOpenGL, libpng: **no GLFW, EGL or X11** |
| `lib/demo-backends/glfw.so` | GLFW backend (`backend_glfw.cc`) | libdemo, libglfw, libX11 |
| `lib/demo-backends/egl.so` | EGL backend (`backend_egl.cc`) | libdemo, libEGL, libgbm |

- **Interface.**
  - A plugin exports two C symbols, declared in `demo.h`: `demo_backend_abi`, an interface
    version, and `demo_backend_create (const Options &)`, which returns a `Backend *` or
    `nullptr` when the backend cannot start (GLFW without a display).
  - Plugins are compiled with `-fvisibility=hidden`, so these two are the only symbols they
    export.
  - The rest of the interface is ordinary C++: the `Backend` class, `Options`, and what
    `libdemo.so` offers to the plugins (`Scene`, `runOffscreen`, `printInfo`). The plugins link
    against `libdemo.so`, which is already loaded when they are.
- **Finding the plugins.**
  - `$DEMO_BACKEND_PATH` if it is set.
  - Otherwise `demo-backends` next to `libdemo.so`, found with `dladdr` on a function of the
    library itself. So the build tree and any installation prefix work with no configuration,
    and so would a Perl or Python binding that loads `libdemo.so`.
- **Loading.**
  - `dlopen (path, RTLD_NOW | RTLD_LOCAL)`. With `RTLD_NOW`, a plugin with a missing symbol is
    rejected when it is loaded, not at the first call. With `RTLD_LOCAL`, the libraries of one
    plugin (libglfw, libEGL) do not resolve symbols for the others.
  - A plugin is never unloaded, since the code of the `Backend` objects it creates is in it.
- **Errors.** A plugin that cannot be used is reported with its path and the reason (`--help`
  lists them):
  - not installed;
  - one of its libraries missing (the `dlerror` message);
  - not a backend;
  - built for another interface version.
- **Choice.** `--backend NAME` loads `NAME.so`, any name, so a new backend needs no change to
  `libdemo.so`. `auto` knows `glfw` and `egl`:

| Plugins installed | `auto` with a display | `auto --offscreen` | `auto` without a display |
| --- | --- | --- | --- |
| glfw, egl | GLFW window | EGL | EGL device 0 |
| egl | EGL (offscreen), with a message | EGL | EGL device 0 |
| glfw | GLFW window | hidden GLFW window | error |
| none | error | error | error |

A GLFW plugin that cannot start (`glfwInit` fails) also falls back to EGL.

**Packaging.** Each plugin would be a package of its own, with the dependencies of its plugin:

- `demo` (`bin/demo`, `lib/libdemo.so`): libopengl0, libpng;
- `demo-backend-glfw`: libglfw3, hence X11;
- `demo-backend-egl`: libegl1, libgbm1.

A headless server installs `demo` and `demo-backend-egl`, with no X11. A desktop installs both
backends. `ldd demo` no longer shows the backends' libraries, so each package must declare them
(`dpkg-shlibdeps` finds them in the plugin anyway).

## How it works

**OpenGL functions.** This was the obstacle (see the issue). Each source file includes `gl.h`.
It includes `<GL/gl.h>` and `<GL/glext.h>` with `GL_GLEXT_PROTOTYPES`, and the library links
with GLVND's `libOpenGL.so.0` (`pkg-config opengl`), not `libGL`. `libOpenGL` exports every
OpenGL function (1044 here, `glDebugMessageCallback` included). It sends each call to the
driver of the current context, whoever created it. So there is no GLEW and no `glewInit`. GLFW
gets `#define GLFW_INCLUDE_NONE`, so that it does not include an OpenGL header of its own.

**Backends.** `Backend` stands for glGrib's `Render`:

| `--backend` | What it does | glGrib today |
| --- | --- | --- |
| `glfw` | A window; with `--offscreen`, a hidden window and a framebuffer object | `Window`, `WindowOffscreen` (GLFW build) |
| `egl` | A context without surface and a framebuffer object | `Batch`, `eglDisplay` (EGL build) |
| `auto` (default) | See above | — |

The EGL display is also chosen at run time:
- `--egl-gbm PATH`: GBM on a DRM render node. glGrib master makes this choice at compile time
  (`GLGRIB_USE_GBM`); PR #13 makes it at run time.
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
| `backend.cc` | Finding, loading and choosing the plugins |
| `backend_glfw.cc` | GLFW backend, plugin `glfw.so` |
| `backend_egl.cc` | EGL backend (default display, device, GBM), plugin `egl.so` |
| `main.cc` | Command line, executable `demo` |
| `check.sh` | Installs several sets of plugins, runs every offscreen mode, compares the images |

## Results (Mesa 25.2, Intel MTL, Ubuntu 24.04)

`make check` installs the demo into six trees, as packages would. Four have different sets of
plugins (glfw and egl, glfw, egl, none). Two have a broken plugin:

- a `glfw.so` that needs a library which is not installed;
- an `egl.so` built for another interface version.

In each tree, the script runs every offscreen mode, 10 frames each, and checks that every
backend that is missing or broken is refused with a message. All the images are identical:

| Mode | Command | Pixels that differ from `egl` |
| --- | --- | --- |
| EGL, default display | `--backend egl` | 0 (reference) |
| EGL, device 0 | `--backend egl --egl-device 0` | 0 |
| EGL, GBM | `--backend egl --egl-gbm /dev/dri/renderD128` | 0 |
| No display (auto → EGL device 0) | `env -u DISPLAY -u WAYLAND_DISPLAY bin/demo` | 0 |
| GLFW, GLX context, hidden window | `--backend glfw --offscreen` | 0 |
| GLFW, EGL context, hidden window | `--backend glfw --offscreen --glfw-context egl` | 0 |
| auto, offscreen | `--offscreen` | 0 |

- **Broken plugins.**
  - The GLFW plugin with a missing library is reported ("`.../glfw.so: libdemo_missing.so:
    cannot open shared object file`"). `auto` then uses EGL.
  - The EGL plugin built for another version is refused ("interface version 2, libdemo.so has
    version 1"). `auto` then uses GLFW, or fails without a display.
- **`DEMO_BACKEND_PATH`** overrides the directory. A backend name containing `/` is refused.
- **Interactive window and `--debug`** work through the GLFW plugin.
- **`ldd`.** `libdemo.so` has only `libOpenGL` and `libGLdispatch`. `glfw.so` adds `libglfw` and
  `libX11`; `egl.so` adds `libEGL` and `libgbm`.

## Found on the way (applied to glGrib in PR #13)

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

- **Applying this to glgrib.**
  - Move `Window`, `WindowOffscreen` and the GLFW part of `OpenGL.cc` into `glfw.so`; move
    `Batch`, `eglDisplay` and the EGL part of `OpenGL.cc` into `egl.so`.
  - Replace the few tests on the backend in `WindowSet.cc`, `WindowDiffSet.cc` and
    `ShellRegular.cc` with methods of the backend (creating a `Render`, being interactive,
    screen size).
  - Change the build (makefiles, CMake, Debian packages).
- **The interface is internal.** It is C++, and checked only by a version number, so plugins
  must come from the same build as `libdemo.so`. Plugins built separately by third parties would
  need a stable C interface.
- Systems without GLVND. GLEW's fallback is lost, as the issue says.
