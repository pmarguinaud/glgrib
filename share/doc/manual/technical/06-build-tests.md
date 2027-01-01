# 6. Build, tests and packaging

## Build

glgrib is built with CMake (`BUILD.md` lists the dependencies and the options); the former
makefiles (`make` at the top of the tree) still produce the same files in `bin/`, `lib/` and
`share/`. The build tree has the layout of an installation, so the programs run from it:

```sh
cmake -S . -B build
cmake --build build -j
build/bin/glgrib --land.on --render.offscreen.on
```

| CMake option | Effect |
|:--|:--|
| `GLGRIB_WITH_GLFW`, `GLGRIB_WITH_EGL` | the backend plugins (`lib/glgrib/backends/glfw.so`, `egl.so`) |
| `GLGRIB_WITH_PERL`, `GLGRIB_WITH_PYTHON` | the modules and `glgrib-tk` |
| `GLGRIB_WITH_TOOLS` | `gshhs_clean` (not installed) |
| `GLGRIB_WITH_MANPAGES` | man pages generated with `--pod` |
| `GLGRIB_CHECK_BOUND` | bound checking |

The library does not depend on GLFW, EGL or X11: the plugins are loaded with `dlopen` from
`glgrib/backends` next to `libglGrib.so.0` (or `$GLGRIB_BACKEND_PATH`); `glgrib --backends` lists
those found and why the others cannot be used. The default build type, `Release`, is `-O2`
without `-DNDEBUG`: assertions stay on.

## Regression tests

`scripts/runtest.pl` holds the table of the tests: about 270 cases, each with a category, a
description and a command line. The same table generates the galleries of
`share/doc/glgrib/<CATEGORY>.md` and `README.md` (`README=1`).

```sh
NAME=land perl scripts/runtest.pl                     # one test, in a window
NAME=all AUTO=1 NOMOVIE=1 perl scripts/runtest.pl     # every test, off screen
```

| Variable | Effect |
|:--|:--|
| `NAME` | a test, or `all` |
| `AUTO=1` | off screen; frames in `test.run/<test>/TEST_*.png` (and `TEST.png`, an animated PNG (256 colors) made with `ffmpeg`, unless `NOMOVIE=1`) |
| `COMP=1` | mean absolute error against the references `share/doc/glgrib/samples/<test>` |
| `CHECK=1` | exact comparison: antialiasing off; `SAVE=dir` keeps the frames, `BASE=dir` compares with them |
| `GLGRIB_BIN` | the program to test |
| `HELP=1`, `GDB=1` | list the tests; run under gdb |

A test fails when glgrib exits with an error or a signal, prints `Cannot load field`, or writes no
image. The references are documentation images, rendered with antialiasing (`AUTO=1`), and compared
with a tolerance: multisampling is not reproducible on every driver. To check that a change leaves
images unchanged, render the tests with `CHECK=1` and the base build into a directory (`SAVE`),
then with the new build against it (`BASE`): frames without antialiasing are identical from run to
run. `*.png` is ignored by git: new references are added with `git add -f`.

`ctest --test-dir build` tests `glgrib-bufr2nc` on small BUFR files encoded on the fly. Each study
of `share/doc/<topic>` also has its `tools/check.sh`, run from the top of the tree, which checks the
fixes of that study.

## Packaging

`packaging/debian` builds 18 binary packages with `dh --buildsystem=cmake`, so that a server
installs only what it needs:

| Group | Packages |
|:--|:--|
| programs | `glgrib`, `glgrib-glfw`, `glgrib-egl`, `glgrib-tk`, `glgrib-tools` (`glgrib-bufr2nc`) |
| backends | `glgrib-backend-glfw`, `glgrib-backend-egl` |
| libraries | `libglgrib0`, `liblfi0`, their `-dev`, `libglgrib-headers` |
| bindings | `libglgrib-glfw-perl`, `python3-glgrib-glfw` |
| data | `glgrib-shaders`, `glgrib-data`, `glgrib-testdata`, `glgrib-doc` |

`scripts/debian/tar.pl` makes the upstream tarball from the files tracked by git;
`packaging/debian/copyright` lists the third-party parts: CDT (MPL-2.0), GSHHG and its shapefiles
(LGPL-3+), Natural Earth land and borders (public domain), the départements (ODbL), the weather symbols of MetPy
(CC BY 4.0). `scripts/singularity` builds and tests the packages in Debian unstable
containers.

## Adding a field type

1. Write `FieldXxx : Field` with `setup`, `render`, `clone`, `getKind`, `useColorBar`, `getSlotMax`.
2. In `setup`, read the values with `Loader::load` (slots, differences, cache for free), the
   geometry with `Geometry::load`, build the GPU buffers, then `setReady ()`.
3. Add the type to `Field::create` and its options to `OptionsField`.
4. Write `shaders/src/XXX.vs` and `.fs`, including `projection.h`, `scale.h` and `geometry.h`, so
   that projections and positions computed on the GPU come for free.
5. Add the source to `src/glGrib/CMakeLists.txt` (and the makefile), and tests to `runtest.pl`.

Using only the `Geometry` interface (triangles, neighbours, positions, conformal coordinates) makes
the new type work on every grid, as contours, stream lines and vertical sections do.

## Adding a grid

Implement the pure virtual methods of `Geometry`, add the formulas of the points to `grids.h` (so
that the GPU can place them) and a check to `share/doc/projection/tools/gridcheck`, and dispatch on
`gridDefinitionTemplateNumber` in `Geometry::load`. `--field[N].geometry.check.on` checks that every
neighbour relation is symmetric and shares an edge, with triangle strips too; it prints `checkTriangles OK`
or the number of errors.

## See also

- [`BUILD.md`](../../../../BUILD.md), [`share/doc/glgrib/TESTING.md`](../../glgrib/TESTING.md)
