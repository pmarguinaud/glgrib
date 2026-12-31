# 1. Getting started

## Build and install

glgrib needs a C++ compiler, CMake, OpenGL 4.5 (core profile: glgrib stops with a message on an
older or more limited driver), ecCodes, netCDF, shapelib, libpng, libjpeg, SQLite, GLFW
(windows) and EGL with GBM (off-screen rendering). [`BUILD.md`](../../../../BUILD.md) gives the
Debian package names, the CMake options, the install layout and how to build the Debian packages.
In short:

```sh
cmake -S . -B build
cmake --build build -j
build/bin/glgrib --help
```

The build tree has the layout of an installation, so `build/bin/glgrib` runs without installing.
`make` at the top of the tree still works and builds into `bin/`, `lib/` and `share/` of the
source tree.

## The programs

| Program | Purpose |
|:--|:--|
| `glgrib` | The viewer: every feature, driven by options, the shell or the bindings |
| `glgrib-glfw`, `glgrib-egl` | Links to `glgrib` that choose the GLFW (window) or EGL (off-screen) backend by default |
| `glgrib-tk` | A Perl/Tk interface around a glgrib window (chapter 8) |
| `glgrib-bufr2nc` | Converts BUFR observations into netCDF files that glgrib reads as geo-points (chapter 7) |
| `glgrib-bufrdc2eccodes` | Converts BUFRDC tables (Météo-France local tables) into ecCodes definitions |

Each program has a man page (`man glgrib`), generated from the program itself.

## A first picture

A GRIB file given alone opens a window with the first field of the file, a colour bar, a grid
and the coastlines:

```sh
glgrib share/glgrib/testdata/t850.grb
```

Everything else is set with options. Options have long names in groups separated by dots, and
boolean options take no value:

```sh
glgrib --field[0].path share/glgrib/testdata/t850.grb --field[0].palette.name cold_hot \
       --coast.on --colorbar.on --grid.on --view.lon 10 --view.lat 45 --view.fov 25
```

![t850 with the cold_hot palette, coasts, grid and colour bar](../fig/start-options.png)

Options of the same group can be gathered between `-{` and `}-`:

```sh
glgrib --field[0]-{ --path share/glgrib/testdata/t850.grb --palette.name cold_hot }- \
       --view-{ --lon 10 --lat 45 --fov 25 }- --coast.on
```

`glgrib --help` gives examples, `glgrib --help-long` lists all the options with their type and
default, and `glgrib --help-long --field[0].palette` the options of one group. The
[option reference](../reference/options.md) is the same list, generated from the program.

## Windows and off-screen pictures

glgrib draws with one of two backends, loaded at run time:

- **GLFW** opens windows on an X11 display. The keys and the mouse move the view, select and hide
  fields, and start the shell (chapter 8; `glgrib --help-keys` lists them, Alt-H prints them in a
  window).
- **EGL** draws off screen, without a display: on a server, in a batch job, on a GPU node.

`--render.backend auto` (the default) takes GLFW for windows and EGL for off-screen rendering or
when there is no display. `glgrib --backends` lists the backends installed.

`--render.offscreen.on` writes PNG files instead of opening a window:

```sh
glgrib --field[0].path share/glgrib/testdata/t850.grb --coast.on \
       --render.offscreen.on --render.offscreen.format t850_%N.png
```

`%N` is the number of the frame. `--render.offscreen.frames N` writes N frames (an animation:
rotation, interpolation in time, travelling; 0 writes the whole timeline). `--render.width` and
`--render.height` set the size (800 × 800 by default). The PNG files record the author and the
time, unless `--render.offscreen.metadata.off`.

## Other ways in

| Mode | Command | Chapter |
|:--|:--|:--|
| Review the fields of a file one by one (Page Up, Page Down) | `glgrib FILE.fa`, `glgrib FILE.nc`, `--review.path FILE` | 2 |
| Difference of two files, field by field | `glgrib --diff FILE1 FILE2` | 2 |
| Interactive shell (commands typed or read from a file) | `--shell.on`, `glgrib SCRIPT` | 8 |
| Perl or Python program | `use glGrib::shell;` / `import glGrib.shell` | 8 |
| Tk interface | `glgrib-tk` | 8 |

## Files glgrib looks for

Data files given in options (coastlines, fonts, landscape images, palettes in `glGrib.db`) are
searched, in this order, in the current directory, in `~/.glGribrc`, in
`$GLGRIB_PREFIX/share/glgrib`, and in `share/glgrib` next to the program. Field files (`path`) are
taken as given, relative to the current directory. Chapter 9 describes `glGrib.db`, the user
preferences and the styles of the parameters.

## The examples of this manual

The examples use the test data of the source tree (`share/glgrib/testdata`). The test cases of
`scripts/runtest.pl` are another source of examples: about 225 command lines with their
pictures, by topic, in [`share/doc/glgrib`](../../glgrib/) (for instance
[`SCALAR.md`](../../glgrib/SCALAR.md), [`CONTOUR.md`](../../glgrib/CONTOUR.md)).
