# 4. Rendering

## OpenGL requirements

glgrib needs an OpenGL 4.5 core context (`--render.opengl.version`); it checks the version of the
context and the limits it uses (shader storage buffers, binding points), and stops with a message
otherwise. Shaders are GLSL 4.40. Every context shares its objects with a hidden *root* context,
so that caches of programs, textures and buffers stay valid across windows, and GL objects are
deleted in a context where they exist. `--render.debug.on` checks GL errors after each call and
prints the debug output of the driver.

## Buffers (`OpenGL.h`)

- `OpenGLBuffer<T>` wraps a buffer created once; `map ()` returns an RAII mapping
  (`glMapNamedBuffer`), so packing, triangulation and coordinates are written straight into GPU
  memory, often in OpenMP loops.
- `OpenGLBufferPtr<T>` is a `shared_ptr`: the buffers of a geometry are shared by all the fields
  on that grid.
- `OpenGLVertexArray<T>` creates its vertex array on first use, by calling the owner's
  `setupVertexAttributes ()`, with its element buffer. Vertex arrays are not shared between
  contexts: a cloned window builds its own.
- Shader storage buffers (`std430`) carry data of variable size: palettes and their thresholds,
  isofill levels, rows of Gaussian grids, particles.

## Shaders (`Program.cc`, `shaders/`)

The GLSL sources are in `src/glGrib/shaders/src` (`.vs`, `.fs`, optionally `.gs` or `.cs`) and the
shared headers in `shaders/include`. GLSL has no `#include`: `expand.pl` inlines them at build time
into `share/glgrib/shaders` (with `#line` directives, cycle detection, implicit guards).
`Program::load ("SCALAR")` compiles, links and caches a program by name; a failed load names the
stage and the file.

| Programs | Draw |
|:--|:--|
| `SCALAR`, `SCALAR_POINTS`, `SCALAR_NEAREST` | scalar fields: triangles, points, nearest value (geometry shader) |
| `CONTOUR`, `ISOFILL` | contour lines with widths and dashes; isofill bands |
| `VECTOR`, `STREAM`, `PARTICLE`, `PARTICLE_UPDATE` | arrows and barbs; stream lines; particles and their update (compute shader) |
| `VERTICAL` | vertical sections |
| `LANDSCAPE`, `LAND`, `GRID`, `MONO` | landscape, filled land, grid, line layers |
| `POINTS`, `TRACK`, `STATION` | cities and observations, tracks, station plots |
| `TICKS`, `FTICKS`, `FRAME` | ticks and frame of plane projections, frame of a domain |
| `FONT`, `COLORBAR`, `MAPSCALE`, `ARROWKEY`, `SECTION`, `IMAGE` | text and 2D overlays |

The headers shared by the programs give one definition of each formula, and several are also
compiled as C++ (`formulas.h`, `grids.h`, `projection.h`, the Gaussian row search), so the CPU uses
the same text: `projection.h` (projections and clipping), `schmidt.h`, `geometry/*.h` (positions of
grid points computed on the GPU), `unpack.h`, `palette.h`, `enlight.h` (palette and light),
`linevertex.h` (wide lines and dashes), `thickline.h` (wide segments: arrows, barbs, outline), `scale.h`, `mpiview.h`.

## A vertex, a fragment

A typical vertex shader reads the index of a grid point (or its longitude and latitude), computes
its unit vector, applies the frame (Schmidt zoom, rotation), the radius of the layer (scale,
relief), the projection and the MVP matrix, and passes the packed value. The fragment shader
unpacks the value, discards missing points, looks up the palette and applies the light.

**Wide lines** (contours, line layers, stream lines, tracks) are instanced segments: instance k
reads points k, k + 1 and k + 2, and builds a quad of the width of the line plus a wedge that joins
it to the next segment, in screen units (`linevertex.h`); dashes are computed in the fragment
shader from the length along the line.

**Light.** One directional light, the sun: a lit fragment gets colour × (f + (1 − f) max (0, n · l)),
n being the normal of the sphere (or of the relief), l the direction of the sun, f the light of the
night side (`scene.light.night`); `scene.light.twilight` widens the boundary.

## Depth and order

Layers are drawn from the innermost sphere outwards (technical, chapter 1) with the depth test
`GL_LEQUAL`, so that two layers at the same radius keep the order in which they are drawn; fields
default to 1.001, just above the landscape at 1. The speed under the
arrows is pushed back (`glPolygonOffset`), to leave the lines of its scale in front; the landscape and the
land are pushed back as much, to stay behind it. Back faces are culled (triangles face outwards).
2D overlays are drawn last with orthographic matrices for the left and right parts of the window.

## Off-screen rendering and snapshots

With EGL, glgrib renders without a display, into framebuffer objects (no surface). The EGL
display is the default one, or without X11 or Wayland the first EGL device (`--render.egl.device`
picks another), or a GBM device on a DRM render node with `--render.egl.gbm.on`
(`--render.egl.gbm.path`, `/dev/dri/renderD128`). `Render::snapshot` renders into a framebuffer kept until the
size or the antialiasing change (multisampled with `render.antialiasing.samples`, then resolved),
reads the RGB pixels and writes a PNG; the name takes `%N` (number), `%D` (date) and `%F` (field).
With `render.offscreen.metadata.on`, the PNG holds the options that differ from the defaults, the
author and the time.

## MPI view

`--field[N].mpiview.*` draws the subdomains of a parallel model (a field of task numbers): each
subdomain is pushed outwards from its centre, like an exploded view (`mpiview.h`).

## See also

- Study: `share/doc/opengl` (`OPENGL.pdf`, `FIXES.pdf`), `share/doc/windows`
