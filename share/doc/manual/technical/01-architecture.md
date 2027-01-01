# 1. Architecture

glgrib is a C++11 / OpenGL program (core profile, OpenGL 4.5 context, GLSL 4.40 shaders) that
draws meteorological data (GRIB 1 and 2 through ecCodes, FA through its own LFI library, netCDF
fields and observations) on a 3D globe or plane maps.

## Components

| Component | Content |
|:--|:--|
| `lib/libglGrib.so.0` (`src/glGrib`, `include/glGrib`) | the library: about 26 000 lines of C++ in 70 classes, one `.cc`/`.h` pair each; it does not depend on GLFW, EGL or X11 |
| `lib/glgrib/backends/glfw.so`, `egl.so` | backend plugins (windows with GLFW, off-screen with EGL and optionally GBM), loaded with `dlopen` |
| `bin/glgrib` (`src/glGrib/glGrib.cc`) | the program, a short `main`; `glgrib-glfw` and `glgrib-egl` are links that choose the backend |
| `lib/libLFI.so.0` (`src/LFI`) | the reader of FA/LFI files (C) |
| `share/glgrib/shaders` (`src/glGrib/shaders`) | about 60 GLSL programs and shared headers, with their `#include` expanded at build time (`expand.pl`) |
| `src/perl5`, `src/python3`, `src/glGribTk` | Perl and Python modules `glGrib::shell` / `glGrib.shell`, the Perl/Tk interface `glgrib-tk` |
| `src/bufr2nc` | `glgrib-bufr2nc` (BUFR to netCDF), `glgrib-bufrdc2eccodes` (local BUFR tables) |
| `src/fontAtlas`, `src/gshhsClean`, `src/departementsSimplify` | offline tools: font atlases, coastline repair, simplified départements |
| `include/CDT` | the CDT constrained Delaunay triangulation library (header only, MPL-2.0) |
| `share/glgrib` | data: `glGrib.db`, coastlines, fonts, landscape images, test data |

## Start-up

1. `Options::parse` fills the tree of options from the command line (technical, chapter 2). A
   single file argument is recognised by `Grok`: a field opens it with a colour bar, a grid and
   coastlines; an FA or a netCDF file starts the review mode; any other file is run as a shell script.
2. `glStart` chooses and loads the backend plugin (`--render.backend auto`: GLFW for windows, EGL
   off screen or without a display) and creates the OpenGL context, checking its version.
3. `WindowSet::create` returns a `WindowSet`, or for interactive windows a `WindowDiffSet`
   (`--diff.on`) or `WindowReviewSet` (`--review.on`); the backend creates the first `Render`:
   a `Window` (GLFW), a `WindowOffscreen` (hidden GLFW window) or a `Batch` (EGL).
4. With `--shell.on`, `ShellRegular` starts a thread that reads commands; otherwise
   `WindowSet::run` loops until no window is left.

## Classes

| Class | Role |
|:--|:--|
| `WindowSet` | the render targets; each loop it copies the view of the master window to the others, runs each window once, and handles the clone, close and clear requests |
| `Render` | abstract render target: a `Scene`, the render options, snapshots (PNG with the options in its metadata, `%N` `%D` `%F` in file names) |
| `Window`, `WindowOffscreen`, `Batch` | GLFW window with its events; hidden window; EGL off-screen rendering |
| `Scene` | owns every object, applies option changes, updates and draws them in order |
| `View`, `Projection` | camera, projections, picking |
| `Object3D`, `Object2D` | base classes of what is drawn: 3D objects take the view and the light; 2D overlays an orthographic matrix |
| `Field` and `FieldScalar`, `FieldContour`, `FieldIsoFill`, `FieldVector`, `FieldStream`, `FieldParticle`, `FieldVertical` | the data layers |
| `Loader`, `Container` | reading fields from GRIB, FA and netCDF files (chapter 3) |
| `Geometry`, `GeometryLatLon`, `GeometryLambert`, `GeometryProjected`, `GeometryGaussian` | grids and their triangles (algorithms, chapter 1) |
| `Palette` | colour tables |
| `Lines`, `Coast`, `Border`, `Rivers`, `Departements`, `UserLines`, `Land`, `Landscape`, `Grid`, `Outline`, `Cities`, `GeoPoints` | map layers and observations |
| `String`, `Font`, `Colorbar`, `Mapscale`, `ArrowKey`, `Section`, `Ticks`, `Image` | text and overlays |
| `Shell`, `ShellRegular`, `ShellInterpreter` | the command shell, for the terminal and for the bindings |
| `OpenGL`, `Program`, `Shader` | buffers, textures, programs |

![Every input becomes an option change applied to the scene](../fig/architecture.svg)

The command line, the shell and the keyboard all end in the same place: a change of options,
applied by a `Scene::set*Options` method that rebuilds the objects concerned.

## Objects and drawing order

`Object` has a `ready` flag: an object is drawn only once it is set up, so a layer that failed to
load is just not drawn. Every 3D object lies on a sphere of radius `getScale ()` (1 is the surface:
coasts at 1.005, fields at 1.001, clouds at 1.03 ...). `Scene::render`:

1. clears the colour and depth buffers;
2. collects the landscape, fields, observations, line layers, land, grid and cities;
3. sorts them by increasing scale (a stable sort) and draws them innermost first, so that
   transparent layers blend over what is below;
4. draws the 2D overlays: path and panel of the vertical section, image, colour bar, map scale, arrow key, date, title, ticks, texts.

On the maps cut along a meridian (`LATLON`, `MERCATOR`, `MOLLWEIDE`, ...), step 3 runs up to three passes (algorithms, chapter 8).
The labels and the frame of an object (`renderFront`) are drawn after all the passes of its surface and lines (`render`).

## Each frame

`Scene::update` runs before `render`: the view (earth rotation, travelling, `lon_at_hour`), the
light (rotation, sun position from the date), the interpolation of slots, the date and title, the
observations, the fields (moving particles, stream line waves), the colour bar, the arrow key, the panel of
the vertical section, and the resolution of the line layers. A window whose scene has nothing that moves is redrawn only on
an event (key, mouse, shell command, resize).

## Threads

The render thread (the main thread) owns the OpenGL context. In interactive mode, the shell thread
does not touch the scene: it queues each command and waits; the main thread runs the queue between
two frames, with the context current, and gives back the result or the exception. When nothing
renders between commands (EGL, bindings off screen), the shell runs the commands itself
(*synchronous* mode). OpenMP parallelises the heavy CPU loops: triangulation, contours, unpacking,
land, high/low search.

## See also

- [`BUILD.md`](../../../../BUILD.md); technical, [chapter 6](06-build-tests.md)
