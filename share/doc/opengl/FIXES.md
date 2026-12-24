---
title: "glgrib OpenGL infrastructure: fixes"
subtitle: "branch opengl-fixes"
date: 2026-12-24
---

# Summary

This branch fixes the problems of `OPENGL.pdf` that need no decision: O1 to O3, O6 to O16, and
the parts of O17 that the report says need no decision. It follows proposals OP1 to OP9, OP11
and OP12, and the `glUseProgram` part of OP10. Four problems are left for the maintainer (O4, O5,
O17 for the `Test` object, O18), and one proposal is left undone (OP10, the per-object element
buffers).

`tools/check.sh` checks each fix (47 cases, all passing). It uses `tools/probe.cc` and
`tools/gltrace.cc` of the report, unchanged, and `tools/fixprobe.cc` for three new cases.

| # | Problem | Status | How |
|---|-----------------------------|------|---------------------------------|
| O1 | `--render.opengl.version` 4.1, 4.2, 4.6, 3.3 misread | fixed | rounded to one decimal; the version of the context is checked; a failed context names its version |
| O2 | GL objects deleted in the wrong context | fixed | `Render::destroyScene` in the destructors of `Batch` and `Window`; `glStop` in the root context |
| O3 | caches wrong in an unshared context | fixed | every context shares with a hidden root context |
| O4 | field and landscape fight for depth | decision | OP14 |
| O5 | OpenGL version requirements | decision | OP13 |
| O6 | pixel alignment | fixed | `GL_UNPACK_ALIGNMENT` and `GL_PACK_ALIGNMENT` 1; `snapshot` reads RGB |
| O7 | `Bitmap` | fixed | header checked, padded rows, 24 and 32 bits, top-down, every error thrown |
| O8 | `Png` | fixed | `setjmp` in small C-like functions; RAII; write errors thrown |
| O9 | `Program` error paths | fixed | cache of `unique_ptr`, failed loads not cached, objects deleted, stage and file in messages |
| O10 | `Container` | fixed | empty index, `clear`, first match, handles freed, move-only iterator |
| O11 | `expand.pl` | fixed | stale files removed, cycle detected, implicit guard, `#line`, no rewrite |
| O12 | framebuffer per frame | fixed | kept by the `Render` until its size or antialiasing change |
| O13 | redundant calls | partly | one `glUseProgram` per `use`; `drawElements` unchanged (OP10) |
| O14 | no GL error check | fixed | `glCheck` with `--render.debug.on`; debug output on `stderr`; isoline of 0 points skipped; `Mapping` checks |
| O15 | uniform names not checked | fixed | warning with `--render.debug.on`; dead uniforms removed; `reliefLight` left (decision) |
| O16 | `GL_EXTENSIONS` in a core profile | fixed | `glGetStringi` |
| O17 | dead code | partly | `if (0)`, unused members, `bind (unit)`, `Clear.h`; the `Test` object is a decision (OP15) |
| O18 | metadata of the snapshots | decision | OP16 |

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
changes 16 calls in 10 files, for a cost the report measures as small. It is left for later.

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
left on the tests is `reliefLight` of `SCALAR_POINTS`: whether scalar points should get the relief
light is a choice (OP12), not made here.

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

# Left for the maintainer

- **O4** (OP14): depth of a field and the landscape at the same scale.
- **O5** (OP13): minimum OpenGL version, binding points. The version check of O1 compares with
  the option only.
- **O17** (OP15): the `Test` object and the `TEST` shaders.
- **O18** (OP16): `Author` and `Time` in the snapshots.
- **O15**: `reliefLight` for `SCALAR_POINTS`.
- **OP10**: an element buffer per vertex array instead of the map of `drawElements`.

Seen while fixing, not changed: `WindowSet` does not delete its windows in its destructor, so the
offscreen Perl shell (`ShellInterpreter::stop`) leaves them to `stopBackend`; an exception thrown
during a frame (now also by `glCheck`) still ends glgrib with `terminate` (windows W7).
