---
title: "glgrib OpenGL infrastructure: fixes"
subtitle: "branch opengl-fixes"
date: 2026-12-25
---

# Summary

This branch fixes the problems of `OPENGL.pdf` that need no decision: O1 to O3, O6 to O16, and
the parts of O17 that the report says need no decision. It follows proposals OP1 to OP9, OP11
and OP12, and the `glUseProgram` part of OP10. Four problems were left for the maintainer (O4, O5,
O17 for the `Test` object, O18), and one proposal was left undone (OP10, the per-object element
buffers). The maintainer then decided X2, OP13, OP14 and OP15; they are implemented in
"Decisions X2, OP13, OP14, OP15". The relief light of scalar points (O15) and the element buffers
(OP10) are done in the last section ("Last items: O15, OP10").

`tools/check.sh` checks each fix (47 cases, all passing; 68 with the decisions, 75 with the last items). It uses `tools/probe.cc` and
`tools/gltrace.cc` of the report, unchanged, and `tools/fixprobe.cc` for three new cases.

| # | Problem | Status | How |
|---|-----------------------------|------|---------------------------------|
| O1 | `--render.opengl.version` 4.1, 4.2, 4.6, 3.3 misread | fixed | rounded to one decimal; the version of the context is checked; a failed context names its version |
| O2 | GL objects deleted in the wrong context | fixed | `Render::destroyScene` in the destructors of `Batch` and `Window`; `glStop` in the root context |
| O3 | caches wrong in an unshared context | fixed | every context shares with a hidden root context |
| O4 | field and landscape fight for depth | decided, done | OP14: `GL_LEQUAL`, stable order, default field scale 1.001 |
| O5 | OpenGL version requirements | decided, done | OP13: 4.5 core required, limits checked, binding points below 16 |
| O6 | pixel alignment | fixed | `GL_UNPACK_ALIGNMENT` and `GL_PACK_ALIGNMENT` 1; `snapshot` reads RGB |
| O7 | `Bitmap` | fixed | header checked, padded rows, 24 and 32 bits, top-down, every error thrown |
| O8 | `Png` | fixed | `setjmp` in small C-like functions; RAII; write errors thrown |
| O9 | `Program` error paths | fixed | cache of `unique_ptr`, failed loads not cached, objects deleted, stage and file in messages |
| O10 | `Container` | fixed | empty index, `clear`, first match, handles freed, move-only iterator |
| O11 | `expand.pl` | fixed | stale files removed, cycle detected, implicit guard, `#line`, no rewrite |
| O12 | framebuffer per frame | fixed | kept by the `Render` until its size or antialiasing change |
| O13 | redundant calls | fixed | one `glUseProgram` per `use`; an element buffer in each vertex array (OP10) |
| O14 | no GL error check | fixed | `glCheck` with `--render.debug.on`; debug output on `stderr`; isoline of 0 points skipped; `Mapping` checks |
| O15 | uniform names not checked | fixed | warning with `--render.debug.on`; dead uniforms removed; scalar points lit by the relief |
| O16 | `GL_EXTENSIONS` in a core profile | fixed | `glGetStringi` |
| O17 | dead code | fixed | `if (0)`, unused members, `bind (unit)`, `Clear.h`; the `Test` object behind `--scene.test.on` (OP15) |
| O18 | metadata of the snapshots | decided, done | X2 (OP16): `--render.offscreen.metadata.on` |

O6, O7 and O8 are shared with other studies (landscape G1 and G8, decorations D16); they are fixed
here, as `OWNERS.md` says. The image path and the missing file of `scene.image` (D16) are left to
the decorations branch.

# Changes

## O1: OpenGL version

`getOpenGLVersion` rounds the option to one decimal: `lround (10 × V)` gives the major and minor
versions, so 4.6 is 4.6 and no longer 4.599. A new `glCheckVersion` compares the version of the
context (`GL_MAJOR_VERSION`, `GL_MINOR_VERSION`) with the option, in `Batch::setup` and
`Window::create`, and throws if it is lower. When EGL refuses the context, the message names the
version before the EGL error:

    Cannot create an OpenGL 9.9 context
    Arguments are inconsistent (for example, a valid context requires buffers [...])

The option stays a float, as the decision on the version (OP13) may change it.

## O2, O3: contexts

- **Root context.** Each backend creates a hidden root context with the first `Render`: an EGL
  context with no surface (`eglDisplay::root`), or a hidden 1 × 1 GLFW window. Every context,
  first or clone, shares its objects with it. Two `Batch` objects created one after the other now
  both draw (`probe two`: 10,843 and 10,843 pixels, instead of 10,843 and 0). The root context is
  destroyed by `stopBackend`.
- **Scene deleted in its context.** `Render::destroyScene` makes the context of the `Render`
  current, deletes the offscreen framebuffer and assigns an empty scene, which deletes the vertex
  arrays, buffers and textures of the scene. `Batch::~Batch` and `Window::~Window` call it before
  they destroy their context. `Batch::~Batch` then makes current again the context that was current
  before, if it was another one. Deleting a clone no longer breaks the first window
  (`probe clone`: 10,843 pixels after, instead of 0; no GL error in the trace).
- **Caches.** `glStop` makes the root context current (`Backend::makeRootCurrent`, new) before it
  deletes the index buffers and the caches of programs, geometries and fonts.
- `Batch::run` makes its context current, as `WindowOffscreen::run` does.

`Backend` has a new virtual function, so `backendABI` is now 2. The GLFW path was tried with
windows on the X display of this machine: a window, a clone, the first window closed, a snapshot
of the clone (it draws), no GL error with `--render.debug.on`.

## O6: pixel alignment

`glInit` sets `GL_UNPACK_ALIGNMENT` and `GL_PACK_ALIGNMENT` to 1, since glgrib's images have
packed rows. `Batch::setup` calls `glInit` before the scene is set up, so the landscape texture is
created with the right alignment. `Render::snapshot` reads `GL_RGB` directly instead of reading
RGBA and dropping the alpha channel.

![The landscape PNG of 301 × 150 pixels with a vertical stripe, in a lat/lon projection: master (left), branch (right).](fig/fixes/align.png){width=80%}

## O7: BMP reader

`Bitmap` is rewritten (about 100 lines). It checks the `BM` signature and a header of 40 bytes
or more, accepts 24 and 32 bits, uncompressed (`BI_RGB`, or `BI_BITFIELDS` with the masks of
BGRX), reads the rows with their padding to 4 bytes, flips a top-down image (negative height),
and throws on every read error, with the file name. The 3 × 2 and 5 × 2 images of `probe bitmap`
have no wrong pixel; the 32-bit one is read right; the top-down one is read as 4 × 2; a 2-byte
file throws "Cannot read BMP file".

## O8: PNG reader and writer

The calls of libpng that may `longjmp` are in three small functions with no C++ object
(`readInfo`, `readImage`, `writeImage`), each with its own `setjmp`; they return false on an
error. The libpng structures and the file are held by two small classes whose destructors call
`png_destroy_read_struct` or `png_destroy_write_struct` and `fclose`. So:

- a truncated PNG throws "Failed decoding PNG image" and leaks nothing (valgrind: no
  "definitely lost", instead of 264,192 bytes);
- a format other than RGB or RGBA throws before libpng is called;
- `WritePng` throws when `fclose` fails ("Cannot write file : /dev/full").

The classic API is kept for reading too: the simplified API of libpng would convert 16-bit and
gamma-tagged images differently, and change the landscapes.

## O9: programs

- The cache holds `std::unique_ptr<Program>`; `Program` cannot be copied, and its constructor,
  `read` and `compile` are private. A program enters the cache only once it is compiled: a second
  `load ("NOSUCH")` throws again.
- `Shader.cc` keeps the shaders and the program in a small class that deletes them unless the
  link succeeds, so nothing leaks on an error. The logs use `std::string` instead of
  variable-length arrays.
- Messages name the stage and the file:

      Error compiling the vertex shader of program BAD (.../share/glgrib/shaders/BAD.vs) :
      2:3(9): error: `undefined_name' undeclared
      line numbers are N:L, source string N, line L, with
        source 0 : src/BAD.vs
        source 1 : include/version.h
        source 2 : include/bad.h

  The table comes from the top of the expanded shader (O11); `2:3` is line 3 of `include/bad.h`.
- `Program::use` calls `glUseProgram` once (O13); the `active` flags are gone.

## O10: containers

`containerPlain::getNextExt` returns at once for an empty index (no more `SIZE_MAX` loop:
`--review.path notgrib.txt` exits normally). `Container::clear` deletes the cached containers.
`getHandleByExt` stops at the first match. `searchHandleByExt` frees the handle and closes the
file before throwing on a malformed selector, and `containerFA::getHandleByExt` closes the LFI unit
before throwing. `Container::iterator` is move-only.

## O11: `expand.pl`

The script is rewritten in the Perl style of the project:

- includes are expanded recursively with a stack: an include already on the stack stops with
  "Include cycle : src/CYC.vs -> include/cyc_a.h -> include/cyc_b.h -> include/cyc_a.h";
- a header already expanded in a shader is replaced by a comment. Only `formulas.h` and `grids.h`
  were pasted twice, and both have include guards, so the code compiled is the same;
- each include is followed by `#line 1 N`, and its end by `#line L M`, so that compiler messages
  give the line in the source file; the shader starts with the table of the source numbers
  (`// source N : FILE`), read by `Shader.cc`. `#version` is moved after the table, before any
  `#line`, as GLSL requires;
- a file is written only if its content changed (through a temporary file and `rename`), and the
  installed files that have no source any more are removed. `share/glgrib/shaders` is created if
  needed, and write errors stop the script.

Apart from the comments, the `#line` directives and the second copies of the two guarded
headers, the 55 installed shaders are the same as before, but for the `Nz` line of `VERTICAL.vs`
(O15).

## O12: offscreen framebuffer

`Render::framebuffer` keeps its framebuffers, textures and renderbuffer (`offscreen_t`) from frame
to frame; `createOffscreen` makes them again only when the size, the antialiasing or the number
of samples change. A framebuffer that is not complete is deleted before the exception. The
objects are deleted by `destroyScene`, in the context of the `Render`. In a 3-frame run, textures
are created at the first frame only. The depth formats (24 bits with antialiasing, 32-bit float
without) are kept: choosing one belongs to the depth decision (OP14).

## O13: redundant calls

`Program::use` calls `glUseProgram` once: 6 calls per frame instead of 12 for the field, coast,
grid and colour bar case, none redundant. `drawElements` still looks up its index buffer and saves
the binding of the vertex array: replacing it by an element buffer in each vertex array (OP10)
changes 16 calls in 10 files, for a cost the report measures as small. It was left for later,
and is done in the last section (OP10).

## O14: GL errors

- `glCheck (where)` loops on `glGetError` and throws "OpenGL error INVALID_VALUE in
  glGrib::FieldContour". It does nothing without `--render.debug.on`. `Scene::render` calls it
  after each object, with the class of the object, and `Render::framebuffer` after each frame.
- With `--render.debug.on`, `GL_DEBUG_OUTPUT` is enabled even if the context has no debug flag;
  the callback writes to `stderr`, with the last program used:

      API | HIGH | ERROR | 1 | MONO | GL_INVALID_VALUE in glDrawArraysInstanced

  The callback makes no GL call (forbidden there); `Program::use` records the program.
- `isoline_t` stores 0 instead of −1 (`size` is unsigned) for an isoline with no point, and draws
  nothing then: `contour_diff` and the 7 other tests have no GL error any more.
- `OpenGLBuffer::Mapping` throws when `glMapNamedBuffer` returns NULL.

## O15: uniform names

With `--render.debug.on`, `Program` warns once for each uniform looked up and absent from the
program, except the uniforms that generic code sets on every program (those of `View::setMVP`
and of the light). The `set ("texture", 0)` of `String.cc`, the `valmin` uniforms of `POINTS.vs`
and `STREAM.fs` and `Nz` of `VERTICAL.vs` are removed, with the calls that set them. The warning
left on the tests was `reliefLight` of `SCALAR_POINTS`; scalar points are lit by the relief in the
last section (O15), and the warning is gone.

## O16, O17

`--render.info.on` lists the extensions with `glGetStringi`. The `if (0)` branch of
`OpenGLBuffer`, `Program::hasUniform`, the public and private constructors of `Program` and its
`active` flags are removed; `OpenGLTexture::bind` names its argument `unit`; `Clear.h` ends its
namespace with `}`. The `Test` object and its shaders stay (OP15).

# Checks

`tools/check.sh` (47 cases): the cases of `tools/run.sh` for each problem, the trace
of a 3-frame run (textures, `glUseProgram`, objects deleted at exit), a shader with an error in an
include, a GL error with `--render.debug.on`, the uniform warnings, a non-BMP file given to
`--scene.image.path`, and `expand.pl` on a copy of the sources (stale file, unchanged files,
cycle).

# Rendering

All 207 tests were rendered with the branch (`renderall.sh`) and compared with the render of
master, frame by frame (`compare -metric AE`, with and without `-fuzz 3%`). No test failed and no
test printed a new warning. 190 tests give identical images. The 17 others are the tests that vary
from run to run on master (multisampling of the Intel driver):

| Tests | Pixels that differ |
|---|---|
| `streammotion`, `mpihalo` | thousands (animated; vary on master too) |
| `ptypefixed` | 35 |
| `citylight`, `particle_stream`, `palette_values`, `palette_values_grad` | 1 to 8 |
| `contourlabels`, `joachim`, `precipfixed`, `verticaltkelevel` | 1 or 2 |
| `ssmigeopointlatlon`, `ssmigeopointspolar`, `stream_eurat01`, `stream_glob025`, `stream_lambert`, `isofill_level` | 3 to 26, none beyond 3 % |

None of the fixes is meant to change an image: the alignment (O6) only matters for widths that
are not a multiple of 4, which no test image or test texture has; the shaders compile to the same
code (O11); the persistent framebuffer (O12) has the same formats; the isolines skipped (O14) had
no instance to draw.

**Reference images.** None is updated: no image changes beyond the noise of the tests.

# What is left

Nothing of `OPENGL.pdf`: O4, O5, O17 and O18 were decided on 2026-12-25 (section "Decisions X2,
OP13, OP14, OP15"), O15 and OP10 are done in the last section.

Seen while fixing, fixed on other branches:

- `WindowSet` did not delete its windows in its destructor, so the offscreen Perl shell
  (`ShellInterpreter::stop`) left them to `stopBackend`: `~WindowSet` deletes its windows on
  `shell-fixes` (H5, b6b9d14d).
- An exception thrown during a frame (now also by `glCheck`) ended glgrib with `terminate`:
  `main` catches the exceptions of the main loop and returns 1 on `windows-fixes` (W7).

# Decisions X2, OP13, OP14, OP15

The maintainer decided on 2026-12-25 (`share/doc/decisions/ANSWERS.md`). Each decision is one code
commit on this branch, so that it can be reverted alone; the reference images changed by OP14
are in a commit of their own.

| Decision | Option chosen | Option added or changed | Images |
|----|------------------------|--------------------------|----|
| X2 (O18) | keep `Author` and `Time` by default, an option disables them | `render.offscreen.metadata.on`, default on | none |
| OP13 (O5) | (A) require OpenGL 4.5 core | `render.opengl.version`, 4.3 → 4.5 | none |
| OP14 (O4) | (B) stable order with `GL_LEQUAL`, and (A) default field scale 1.001 | `field[i].scale`, 1.0 → 1.001 | 122 tests |
| OP15 (O17) | keep the `Test` object | `scene.test.on`, default off | none |

## X2: metadata of the snapshots

`WritePng` takes a new argument, `metadata`; `Render::snapshot` passes
`--render.offscreen.metadata.on`. With the option on (default), the PNG files carry `Author`,
`Creator`, `Options` and `Time`, in that order, as before. With `--render.offscreen.metadata.off`
they carry `Creator` and `Options` only, and two runs with the same pixels and options give the
same bytes. The option is in `render.offscreen`, next to `format`, as `OPENGL.md` suggested: it
applies to every snapshot, offscreen or taken with the key of a window.

Decision Q5 (2026-12-25): the test driver `scripts/runtest.pl` passes
`--render.offscreen.metadata.off` in `AUTO` mode, so the test frames carry `Creator` and `Options`
only, and a render with no visual change leaves git clean. Checked: `NAME=bw AUTO=1` run twice gives
byte-identical `TEST_0000.png` files with the text keys `Creator` and `Options`. The reference
images in `share/doc/glgrib/samples` lose `Author` and `Time` the next time they are rendered.

## OP13: OpenGL 4.5 core

- `--render.opengl.version` defaults to 4.5 (EGL and GLFW ask for that version).
- `glCheckVersion`, called once the context is current (`Batch::setup`, `Window::create`), checks
  the context actually obtained: its version must be at least the option and at least 4.5, with
  the core profile bit; then the limits the shaders need:

  | `GL_MAX_...` | Needed | For | Mesa (Intel) | GL 4.5 minimum |
  |------------------|---|------------------------|---|---|
  | `SHADER_STORAGE_BUFFER_BINDINGS` | 14 | binding points 0 to 13 | 80 | 8 |
  | `VERTEX_SHADER_STORAGE_BLOCKS` | 3 | `SCALAR.vs`, `VECTOR.vs`, `VERTICAL.vs` | 16 | 0 |
  | `FRAGMENT_SHADER_STORAGE_BLOCKS` | 2 | palette, isofill | 16 | 8 |
  | `COMPUTE_SHADER_STORAGE_BLOCKS` | 4 | `PARTICLE_UPDATE.cs` | 16 | 8 |
  | `COMBINED_SHADER_STORAGE_BLOCKS` | 5 | `SCALAR.vs` + `SCALAR.fs` | 80 | 8 |

- A failed check throws; `main` now creates the windows inside a `try` block, as it already did
  for `glStart`, so glgrib prints the message and exits with status 1 instead of calling
  `terminate`:

      glgrib needs OpenGL 4.5 core profile, the context has version 4.3

      The OpenGL driver is too old or too limited :
        GL_MAX_SHADER_STORAGE_BUFFER_BINDINGS is 8, glgrib needs 14

  (the second message is one line).

- Binding points: palette 33, 34 → 10, 11; isofill 35, 36 → 12, 13 (`palette/buffer_index.h`,
  `isofill/buffer_index.h`; the shaders and `Palette.cc`, `FieldIsoFill.cc` use these constants).
  The others were already below 10 (geometry 1–3, vertical 1–3, particles 4–7). The `GRIDCHECK`
  shader of the grid check tool has 6 storage blocks in its vertex shader; it is not loaded by
  glgrib, so it is not part of the check.
- `README.md`, `GLGRIB.md` and `scripts/runtest.pl` (which writes them) say that OpenGL 4.5 core
  is required.

Both backends were built and run: the EGL backend for all the tests, and the GLFW backend on the
X display of this machine (a snapshot, and the error with 8 binding points simulated). The low
limits are simulated with `tools/gllimit.cc`, a small `LD_PRELOAD` library whose `glGetIntegerv`
returns a chosen value for a chosen enum. The backend ABI is unchanged (2).

## OP14: draw order and depth

- `glInit` sets `glDepthFunc (GL_LEQUAL)`: at equal depth, the fragment drawn last wins.
- `Scene::render` sorts the 3D objects with `std::stable_sort` on their scale: objects of equal
  scale are drawn in the order of the list, which is the landscape, the fields in the order
  given, the geopoints, the coastlines, borders, rivers, départements, grid, cities, and the
  land layers.
- The default of `--field[i].scale` is 1.001, above the landscape (1.0).

The `Test` object is drawn before the sorted list, as before; `FieldVertical` keeps its scale of 1.

![t850 over the landscape. Left: master, both at 1.0 (`GL_LESS`; from `OPENGL.md`). Right: branch, default options (field at 1.001).](fig/fixes/zfield.png){width=70%}

**What `GL_LEQUAL` gives, and what it does not.** Two objects drawn on the same mesh at the same
scale have exactly the same depth, and now the later one wins. This is the case of `mpihalo2`:
`field[0]` (temperature) and `field[2]` (MPI task borders, a discrete field on the same grid
with transparent cells) are both at 1.01; `field[2]` is given after `field[0]`, so it is drawn
after it and its borders stay visible. The lines topic saw the borders vanish with
`std::stable_sort` alone because the depth test was still `GL_LESS`, where the first object drawn
wins at equal depth. Before, `std::sort` happened to put `field[2]` first (more than 16 objects
in the list: introsort, not stable). With `GL_LEQUAL` and the stable order, `mpihalo2` is
identical to master, with no choice to make: the rule "the last given wins" is the one the test
needs. Objects on different meshes (a field and the landscape, a contour and a raster) do not
have the same depth between the vertices, so they still fight at equal scale: `GL_LEQUAL` does not
help them, the default field scale 1.001 does. With a field and the landscape both at 1.0, 56,755
of the 300 × 300 pixels still differ from the field alone; at the default scales, 25 do (near the
limb).

**Tests that relied on the old default.** Five tests lifted an overlay to 1.001 just above a
field left at the default 1.0. With the new default, both are at 1.001 and the field given later
covers the overlay:

| Test | Overlay at 1.001 | Field at the default | Without change |
|---|---|---|---|
| `mpihalo1` | `field[1]`, halo of the MPI tasks | `field[2]`, temperature, given after | halo hidden |
| `mpihalo3` | `field[1]`, MPI task borders | `field[0]`, humidity | borders kept (drawn after), images shifted |
| `contour_latlon4` | `field[1]`, isolines | `field[0]`, temperature | isolines half hidden (different meshes) |
| `precipeurope`, `precipfixed` | `field[1]`, isolines | `field[0]`, isofill | 3 pixels |

The test whose overlay must stay on top is clear in each case, so these tests now give
`--field[i].scale 1.0` to the field that was at the old default; their images are then the same
as master. The command lines shown in `README.md`, `GLGRIB.md`, `MPI.md` and `CONTOUR.md` were
updated with them (the `## ... -- test` blocks only: regenerating the whole pages with
`README=1 scripts/runtest.pl` would also change unrelated lines).

![mpihalo1 with field[2] at the new default (left: the halo of the MPI tasks is hidden) and with `--field[2].scale 1.0` (right, as master).](fig/fixes/mpihalo1.png){width=80%}

**Overlapping primitives of one object.** `GL_LEQUAL` also applies inside an object: where two
points, particles, line segments or glyphs of the same object overlap at the same depth, the
later one now wins (with `GL_LESS`, the first one did). This changes the geopoint swaths,
particles, station plots, city names and wireframes by a few to tens of thousands of pixels.

![obskmglobe, crop: overlapping discs of the radiance swath. Master (left): the first disc drawn wins; branch (right): the last one.](fig/fixes/points.png){width=80%}

## OP15: the `Test` object

`Test::setup` and `Test::render` no longer return at their first line. `Scene::setup` sets the
object up only with `--scene.test.on` (new, default off), and `Scene::render` draws it only then:
a triangle in lon/lat (0°, 0°), (90°, 0°), (0°, 90°), cut by the geometry shader `TEST.gs` into its
corner triangle, coloured by `TEST.fs` from the primitive number. With the option off nothing is
created and no image changes. With `--scene.test.on --render.debug.on` there is no GL error and
no uniform warning.

![`--grid.on --coast.on --view.lon 45 --view.lat 30`: without (left) and with `--scene.test.on` (right).](fig/fixes/test.png){width=70%}

## Checks

`tools/check.sh` has 21 new cases (68 in all, all passing):

- X2: the `tEXt` keys with and without the option (read with Python), and two runs with
  `--render.offscreen.metadata.off` give the same bytes;
- OP13: default 4.5; a 4.3 context, 8 binding points and no vertex storage block (simulated with
  `gllimit.so`) give their message and exit status 1, with EGL and, when a display is available,
  GLFW; the highest binding point is 13;
- OP14: a field at the default scale over the landscape is the field alone but near the limb
  (277 pixels of 400 × 400); two fields at the same scale on the same grid give the second field
  alone (0 pixels); `GL_LEQUAL`, `std::stable_sort` and the default 1.001 in the code;
- OP15: `--scene.test.off` changes nothing; `--scene.test.on` draws 8,964 red pixels with no GL
  error; no early `return` left in `Test.cc`.

## Rendering

All 207 tests were rendered with the branch (`/home/marguina/glgrib/merge-render/opengl-decisions`)
and compared with master (`options-fixes`), frame by frame. No test failed and none printed a
warning. 67 tests give identical images, 9 differ only by less than 3 % per pixel, `shell_batch`
writes no frame, and 130 tests differ beyond 3 %. To tell the two parts of OP14 apart, all the
tests were also rendered with `GL_LEQUAL` and the stable order but the field scale left at 1.0
(second group: changed only with the scale; third group: changed already without it). The small
differences of the third group (below 100 pixels) are the same in the final render and in a first
render of OP14, and, but for `verticalshort` (also moved by the scale) and `precipeurope` (options
changed in between), in the render without the scale: they are not noise.

- **8 tests vary from run to run** on master (multisampling, random widening values, particles):
  `mpihalo`, `particle_stream`, `streammotion`, `palette_values`, `palette_values_grad`,
  `ptypefixed`, `stream_eurat01`, `stream_lambert` (and `stream_glob025` below 3 %). Not updated.
- **31 tests change through the field scale 1.001 only**: a field at the default scale is drawn
  0.1 % larger, so a detailed field shifts by a fraction of a pixel near the limb (pixels beyond
  3 %): obsombmodel (1451), harmonic_stretch (4772), height_scalar (5683), harmonic (6324),
  zoomschmidt1 (8191), fixedpalscalrough (8537), tharmonic3 (9278), tharmonic1 (10404),
  isofill_negative (10576), gauss_octahedral (15336), vector_norm_mask (15515), oldarpege
  (15553), contour_height (16791), myproc22 (22578), fixedpaltemp (24321), fixedpalscalsmooth
  (24404), verticalrelief (24606), isofill_light (27249), isofill (31538), mpiview (31874),
  mpitrans (34512), myproc (34512), isofilltemp (36759), roughvertical (61339), wirevertical
  (65082), reliefshading (70958), arome13 (74395), polynesie (94897), gauss_greenwich (115108),
  gauss_wireframe (132112), points_scalar (199919).
- **91 tests change through `GL_LEQUAL` and the stable order** (some also through the scale):
  overlapping points, particles, glyphs and line segments of one object, and lines drawn at the
  same scale as another object (`z500t850`, `stream_t1198c22`, `joachim`). From 1 to 149,102
  pixels: obspickheight (1), windaustralia2 (1), aro (2), small (2), vector (2), contour3 (3),
  precipeurope (3), tempcontour (3), stream_t1198c22 (6), vector_glob25 (7), wind_glob25 (7),
  wind_t1798 (7), glob01 (8), vector_t1798 (8), wind_arp (8), contourlabels (9),
  landscape_eurat01 (13), dashed2 (15), dashed3 (15), grid_labels (16), cities_proportional (20),
  contour2 (28), verticalshort (31), text_proportional (36), contourlabels2 (52), cities (57),
  obstrackgnssro (73), z500t850 (93), obsocean (99), obspick (102), obsheightwind (138),
  obssalinity (180), obswindarrows (254), text_overlap (264), contour_aro2 (337), verticalplane
  (338), text_sdf (341), verticalsingle (358), verticallight (386), verticalhybrid (466),
  particle_t1198c22 (632), verticalcap (637), stream_limits (652), latlonstream (751), aro_polar
  (752), ssmigeopoints (816), polar_origin (828), tempvertical3 (839), obsstationtext (886),
  mercator_origin (935), contour5 (1100), obsstationlatlon (1110), joachim (1129), obstracklatlon
  (1194), verticalground (1213), cities_sdf (1285), tempvertical2 (1401), windaustralia3 (1422),
  tempvertical4 (1826), obskmglobe (1983), obsstationthin (2117), obspickchannel (2150), dashed1
  (2210), obskmpolar (2350), coastlines (2464), tempvertical1 (2479), obsstation (2559),
  particle_glob025 (3140), missingvalue (3521), verticalgeopotential (3789), obsstationsymbols
  (4156), verticallevel (4894), cities_collision (5856), isofill_missing (5897),
  verticaltkelevel (7386), citylight (7410), glob025verticaltke (9789), hilo (10192),
  obstrackbuoy (12678), obsomb500 (13522), obsomb (14086), ssmigeopointspolar (17012),
  height_vector (17881), particle_lambert (19128), particle_latlon (19641), obsall (22877),
  shading (40221), ssmigeopointlatlon (44895), obschannelkm (46203), mpiviewpoints (67203),
  isofillwire (149102). Six of them are in the list of tests that vary on master
  (`citylight`, the three `ssmigeopoint*`, `stream_limits`, `stream_t1198c22`), but their change
  is the same in the two renders of the branch and far above their usual noise.
- `mpihalo2`, `mpihalo1`, `mpihalo3` and `contour_latlon4` are identical to master;
  `precipeurope` and `precipfixed` differ by 3 and 2 pixels.

**Reference images.** The frames of the 122 tests of the last two groups are copied to
`share/doc/glgrib/samples` (141 PNG files), and their `TEST.gif` rebuilt (`convert -delay 20
-loop 0`, 12 GIFs, 5 of them for tests that keep only a GIF: `citylight`, `mpitrans`,
`particle_glob025`, `particle_lambert`, `particle_t1198c22`).

# Last items: O15, OP10

Two commits, one per item; no reference image changes.

## O15: relief light for scalar points

With `geometry.height.on` and the light on, `FieldScalar` set `reliefLight` on the three scalar
programs, but `SCALAR_POINTS` lit each point with the normal of the sphere. The triangles of
`SCALAR` get the normal of the relief from the screen derivatives of the raised position, which a
point (a flat quad) does not have. Now, when the points are on and a height is given,
`FieldScalar::setupHeightGradient` computes at setup the gradient $g$ of the height on the unit
sphere at each grid point: a least squares fit, in the tangent plane, of the height differences
to the neighbours (`getPointNeighbours`), with the heights the shader sees (normalized packed
values). It goes to the new attribute `vertexGrad` (3 floats per point). `SCALAR_POINTS.vs`
makes the normal of the surface $(1 + s\,h)\,\hat{x}$ ($s$ = `height_scale`):

$$n = \mathrm{normalize}\left(\hat{x} - \frac{s\,g}{1 + s\,h}\right)$$

and `SCALAR_POINTS.fs` lights with it instead of the position. Without height or without light the
fragment shader gets the position, as before, so no test image changes (no test combines points,
height and light). The height scale stays a uniform: changing it in the shell changes the
normals too. The cost is one pass over the points at setup, and 12 bytes per point.

![Orography of t1798, `--field[0].geometry.height.on --field[0].geometry.height.scale 0.03 --scene.light.on`: points with height scale 0 (normal of the sphere, as before), points lit by the relief (new), triangles (`SCALAR`, for comparison).](fig/fixes/relief-points.png){width=100%}

## OP10: an element buffer in each vertex array

`drawElements` and `drawElementsInstanced` looked up a global `std::map` keyed by the index list,
saved the element buffer binding with `glGetIntegerv`, bound, drew and restored, at each call.
`OpenGLElements` (in `OpenGL.h`) holds the small constant index lists of an object one after the
other in one element buffer; `bind` attaches it to the vertex array in `setupVertexAttributes`
(once, when the vertex array is made), and `draw (mode, k)` / `drawInstanced (mode, count, k,
baseInstance)` draw list `k` with one `glDrawElements*` call at the offset of the list. Objects
whose index list depends on an option have all their lists in the buffer: `Ticks` (lines,
squares, triangles), the filled arrows of `FieldVector` and `GeoWinds` (two head shapes). The
buffers belong to the objects and are deleted with them, in their context, instead of in the
cache that `glStop` cleared. 16 calls in 10 files (and `OpenGL.cc`); the unused `GL_LINES` element path of
`FieldVector`'s `arrow_t` is removed.

CPU time, 200 isolines of t1798 + points of t850 + grid, 800 × 800, 3 runs of 1 and of 201 frames
each, frame cost = (time of 201 frames − time of 1 frame) / 200:

| | user CPU per frame | elapsed per frame |
|---|---|---|
| before (7f5cfd00) | 87 ms | 145 ms |
| after | 80 ms | 137 ms |

The difference is within the spread of the runs (about ±5 ms per frame); the frame is dominated
by the driver and the PNG writing. The change removes, per draw, a map lookup, a `glGetIntegerv`
and two `glBindBuffer`: in a 3-frame trace with points, grid labels and colour bar, frames 2 and 3
make no `glGetIntegerv` call at all.

## Checks

`tools/check.sh` has 7 new cases and one changed (75 in all, all passing):

- O15: scalar points with `--render.debug.on` give no uniform warning; points, height and light
  give no warning and no GL error; they differ from the same points with height scale 0 (67,289
  pixels beyond 3 %); the detail of their shading (grey image minus its blur) correlates better
  with the lit triangles (0.28) than with the points lit by the sphere normal (0.18);
- OP10: no `indexBuffers`, free `drawElements` or `GL_ELEMENT_ARRAY_BUFFER_BINDING` left in the
  sources; no `glGetIntegerv` in frames 2 and 3 and no buffer left at exit in the trace; points,
  points with relief light, ticks (lines, frame, labels) and filled arrows give no GL error with
  `--render.debug.on`.

## Rendering

All 207 tests were rendered (`/home/marguina/glgrib/merge-render/opengl-left`) and compared with
the render of the decisions (`opengl-decisions`), frame by frame. No test failed and none printed
a warning. 191 tests give identical images, `shell_batch` writes no frame, and 15 differ by noise
only: `streammotion`, `mpihalo` (animated, thousands of pixels, as on master), `ptypefixed` (43),
`stream_lambert`, `stream_eurat01`, `palette_values_grad`, `isofill_level`, `precipeurope`,
`stream_glob025`, `citylight`, `joachim`, `palette_values`, `precipfixed`, `obsqcflag`,
`verticaltkelevel` (1 to 16 pixels, at most 6 beyond 3 %). Neither item is meant to change an
image of the tests.

**Reference images.** None is updated.
