---
title: "glgrib OpenGL infrastructure: technical documentation and proposals"
subtitle: "master (18049ab8)"
date: 2026-12-24
---

# Summary

Every object drawn by glgrib goes through a small layer of C++ wrappers around OpenGL. `Program`
and `Shader` load and compile the shaders. `OpenGL.h` wraps buffers, vertex arrays and textures.
`Object`, `Object2D` and `Object3D` are the base classes of everything drawn, and `Scene::render`
draws them in a fixed order. `Png` and `Bitmap` read and write images. `Container` lists and reads
the GRIB messages of a file. This layer is about 2,400 lines of C++ and a 61-line Perl script.

The layer works: the 207 tests of `scripts/runtest.pl` run with no shader warning and one GL
error, and no GL object leaks from frame to frame. The weaknesses are at the edges:

- some values of `--render.opengl.version` give a context that cannot be created;
- GL objects are deleted in whichever context is current, which can break another window;
- a field and the landscape at their default scales fight for depth;
- textures and BMP files whose rows are not a multiple of 4 bytes are read wrongly;
- error paths of `Png`, `Bitmap`, `Container` and `Program` leak, crash or lose errors;
- nothing checks GL errors or uniform names.

Part 1 documents the code. Part 2 lists the problems. Each one is reproduced on master by
`tools/run.sh` (output in `tools/run.out`), unless marked "code reading". Part 3 proposes fixes,
in two groups: fixes that need no decision, and decisions for the maintainer.

| # | Problem | Severity | Effort | Decision |
|---|-----------------------------------------|------|------|-----|
| O1 | `getOpenGLVersion` parses 4.1, 4.2, 4.6 and 3.3 as minor 99, 199, 599, 299: no context, exit status 1 | medium | small | no |
| O2 | GL objects deleted in the wrong context: deleting a cloned window deletes the vertex arrays of the other one, which then draws nothing | medium | small | no |
| O3 | Process-wide caches (programs, geometries, fonts, index buffers) assume one share group: a second, unshared context draws nothing | low | small | no |
| O4 | A field and the landscape both have scale 1.0 by default: they fight for depth, 99.6% of the globe differs | medium | small | yes |
| O5 | Version requirements: context 4.3 requested, shaders need GLSL 4.40, buffers need GL 4.5, binding points up to 36 (minimum 8) | medium | small | yes |
| O6 | Pixel alignment never set: RGB images whose width is not a multiple of 4 are sheared and over-read | medium | small | no |
| O7 | `Bitmap` ignores row padding, bit depth, orientation and the header; a read error is not thrown | medium | small | no |
| O8 | `Png`: write errors lost, wrong destroy function, `longjmp` over C++ objects (264 KB leaked), leaks on a bad format | low | small | no |
| O9 | `Program`: a failed load stays in the cache with no program; shaders leak on errors; messages give no stage | low | small | no |
| O10 | `Container`: a file without GRIB message crashes `--review.path`; leaks and a copyable iterator | medium | small | no |
| O11 | `expand.pl`: stale installed shaders are never removed and are still linked; an include cycle hangs | low | small | no |
| O12 | Offscreen framebuffer, textures and renderbuffer recreated at every frame | low | small | no |
| O13 | Redundant calls: `glUseProgram` twice per switch, `glGetIntegerv` and a map lookup per `drawElements` | low | small | no |
| O14 | No GL error check; the only error of the 207 tests (`glDrawArraysInstanced` with a count of -1) went unseen | low | small | no |
| O15 | Uniform names not checked: 10 (program, uniform) pairs are set but absent; 3 uniforms are declared but unused | low | small | no |
| O16 | `--render.info.on` prints `GL_EXTENSIONS` with `glGetString`: NULL in a core profile, GL error | low | trivial | no |
| O17 | Dead code: the `Test` object and its `TEST` shaders, an `if (0)` branch, unused members | low | small | yes |
| O18 | Snapshots embed `user@host` and the time: images are not reproducible and leak names | low | trivial | yes |

# Part 1: how the OpenGL layer works

## 1.1 Files

| File | Lines | Content |
|---|---|---|
| `src/glGrib/shaders/expand.pl` | 61 | expands the `#include` of the shaders, installs them |
| `Program.h`, `Program.cc` | 183 + 125 | program cache, `set` of uniforms, `use` |
| `Shader.h`, `Shader.cc` | 12 + 123 | compile and link, logs |
| `OpenGL.h`, `OpenGL.cc` | 349 + 219 | buffers, mapping, textures, vertex arrays, `glInit`, `glStart`, `glStop`, debug output, `drawElements` |
| `Object.h` | 61 | `Object`, `Object2D`, `Object3D` |
| `Clear.h` | 14 | `clear (obj)`: assign a default-constructed object |
| `Test.h`, `Test.cc` | 33 + 53 | a test triangle, disabled |
| `Png.h`, `Png.cc` | 17 + 316 | `ReadPng`, `WritePng` (libpng) |
| `Bitmap.h`, `Bitmap.cc` | 12 + 61 | `Bitmap`: reads a BMP file |
| `Container.h`, `Container.cc` | 82 + 571 | GRIB messages of a plain GRIB file or of an FA file |
| `Render.cc` (part) | 70 | offscreen framebuffer, `snapshot` |

## 1.2 Shader sources and their expansion

The sources are in `src/glGrib/shaders`:

- `src/`: 55 stage files of 27 programs. Each program has `NAME.vs` and `NAME.fs`. `SCALAR_NEAREST`
  and `TEST` also have a geometry shader (`.gs`). `PARTICLE_UPDATE` is a compute shader (`.cs`).
  13 headers `NAME_VS.h` hold vertex code shared by a program and its variants.
- `include/`: 26 headers shared by all programs, some in subdirectories (`geometry/`,
  `projection/`, `palette/`, `isofill/`, `particle/`). `version.h` holds `#version 440 core`.

GLSL has no `#include`. `expand.pl` replaces each line `#include "file"` by the content of
`shaders/include/file`, or else `shaders/src/file`, between two comments
(`// start include file`, `// end include file`). It repeats the pass until the text no longer
changes, so nested includes are expanded. It writes the result to `$TOP/share/glgrib/shaders/` with
the same name. The installed files are complete programs: 505 KB in total, `VECTOR.vs` is the
largest (49 KB, 23 includes).

A few headers are also included by the C++ code, so that both sides agree on constants:
`geometry/buffer_index.h` (binding points), `geometry/types.h`, `geometry/gaussian/kinds.h`,
`vertical.h`.

The build runs `expand.pl` in two ways:

| Build | Rule | When |
|---|---|---|
| `make` (`src/glGrib/makefile`) | phony target `make_shaders` | at every `make`, all 55 files rewritten |
| CMake (`src/glGrib/CMakeLists.txt`) | custom command, depends on `src/*` and `include/*` | when a source changes; `install (DIRECTORY ...)` |

## 1.3 Loading, compiling and caching

`Program::load (name)` is the only entry point (40 calls). The cache is a process-wide
`std::map<std::string,Program>` in `Program.cc`:

1. If `name` is not in the map, insert a default `Program`, then `read` and `compile` it.
2. `read` looks for `/shaders/NAME.cs` with `Resolve`. If it exists, the program is a compute
   program. Otherwise it reads `NAME.vs` and `NAME.fs` (an error if missing) and `NAME.gs`
   (optional).
3. `Resolve` tries, in order: the path itself, `~/.glGribrc/`, `$GLGRIB_PREFIX/share/glgrib/`,
   the prefix set by the program, and `<dir of the executable>/../share/glgrib/`. Each stage file is
   resolved on its own.
4. `compile` calls `LoadShader` or `LoadComputeShader` (`Shader.cc`). Each stage is compiled; a
   failed compilation or link throws `std::runtime_error` with the driver log. A non-empty log of
   a successful step is printed to `std::cerr` as a warning. The stages are detached and deleted
   after the link.
5. `load` returns a pointer into the map; it stays valid until `Program::clearCache`, called by
   `glStop`.

Programs are thus compiled at the first frame that uses them. On this machine (Mesa 25.2.8,
Intel MTL, context 4.6 core), the 27 programs compile and link with no warning. Compiling all of
them takes 2.6 to 4.9 s with the Mesa shader cache disabled, 1.0 s with it.

## 1.4 Uniforms

`Program::set (key, value)` looks up the location of `key` with `glGetUniformLocation`, caches it
in a `std::map<std::string,int>` of the program, and calls the `glUniform*` that matches the C++
type. A location of -1 is cached too, and the call is skipped.

| C++ type | GL call |
|---|---|
| `bool`, `int`, `long`, `size_t` | `glUniform1i` |
| `float`, `double` | `glUniform1f` |
| `glm::vec2`, `vec3`, `vec4`; three or four floats | `glUniform2f`, `3f`, `4f` |
| `OptionColor` | `glUniform4f`, components divided by 255 |
| `glm::mat3`, `glm::mat4` | `glUniformMatrix3fv`, `4fv` |
| `std::vector<float>`, `<int>`, `<glm::vec4>` | `glUniform1fv`, `1iv`, `4fv` |
| `OptionsLight` | `light`; if on: `lightDir`, `frac`, `lreverse` = 0 |

The sources hold 367 calls of `set`, with 200 distinct names. `View::setMVP` sets the uniforms of
the view on every program: `MVP`, `proj`, `schmidt_apply`, `apply_coordm`, and, only when they
apply, the Schmidt matrices, `COORDM` and the `proj_*` of plane projections.

Uniform values belong to the program object, which is shared by all the objects that use it. A
uniform set by one object stays for the next. The code relies on this: conditional uniforms are
guarded by a flag that is always set (`schmidt_apply`, `apply_coordm`), or have an initial value in
the shader (`uniform float proj_kc = 1.0`).

`Program::use` calls `glUseProgram`, and calls it again when the program was not marked active,
then marks all the other programs inactive.

Vertex attributes have fixed locations (`layout (location = N)`, 57 declarations in the installed
shaders) except in `FieldStream`, `FieldVector` and `FieldContour`, which look them up by name.
Shader storage buffers use fixed binding points from 1 to 9 (geometry, vertical sections, particles,
grid check) and from 33 to 36 (palette, isofill).

## 1.5 Buffers, vertex arrays and textures

| Wrapper | GL object | Created | Deleted |
|---|---|---|---|
| `OpenGLBuffer<T>` | buffer | constructor: `glGenBuffers` + `glBufferData (GL_STATIC_DRAW)` from a `Buffer<T>`, a `BufferPtr<T>`, or a size and an optional pointer | destructor |
| `OpenGLBufferPtr<T>` | `std::shared_ptr<OpenGLBuffer<T>>` | | last copy destroyed |
| `OpenGLBuffer<T>::Mapping` | mapping | `map ()`: `glMapNamedBuffer (GL_READ_WRITE)` | destructor: `glUnmapNamedBuffer` |
| `OpenGLTexture`, `OpenGLTexturePtr` | 2D texture | `glTexImage2D`, linear filter, `GL_REPEAT`, no mipmaps | destructor |
| `OpenGLVertexArray<T>` | vertex array | lazily, at the first `bind`, which calls `object->setupVertexAttributes ()` | destructor, or `operator=` |
| index buffers of `drawElements` | buffer | first use of a list of indices; process-wide map keyed by the list | `glStop` |

`OpenGLBuffer::bind (target, index)` binds to the generic target when `index` is 0, and to the
indexed binding point otherwise. `OpenGLTexture::bind` accepts only unit 0.

The copy constructor of `OpenGLVertexArray` is private and empty; its `operator=` deletes the
vertex array, which is rebuilt at the next `bind`. An object that holds one is thus copied without
its vertex array, which is right, since vertex arrays are not shared between contexts. Buffers and
textures are shared through `shared_ptr`: a copied field, or a cloned window, uses the same GL
buffers.

`Mapping` is used to fill buffers on the CPU, often in OpenMP loops: the geometries (coordinates,
indices), the masks of `Field`, the heights of the landscape. `Buffer<T>` (`Buffer.h`) is a plain
heap array; `GLGRIB_CHECK_BOUNDS` enables bound checks in both.

## 1.6 Contexts, start and stop

- `glStart (opts)` loads and starts the backend plugin (`Backend.h`, studied in
  `share/doc/single-build`). `glStop` deletes the index buffers, clears the caches of geometries,
  fonts and programs, and stops the backend.
- Each `Render` (a GLFW `Window` or an EGL `Batch`) owns a context. The first one is created alone;
  a clone (`Render::clone`, `WindowDiffSet`) shares the objects of the context it is cloned from.
  `Batch` asks for `EGL_CONTEXT_MAJOR_VERSION`/`MINOR_VERSION` from `--render.opengl.version`
  (default 4.3), `Window` asks GLFW for a forward-compatible core profile.
- `glInit` sets the state of a new context: depth test (`GL_LESS`), blending
  (`SRC_ALPHA, ONE_MINUS_SRC_ALPHA`), back-face culling, multisampling, black clear colour.
- `glSetupDebug` prints vendor, renderer, versions and extensions with `--render.info.on` or
  `--render.debug.on`. With `--render.debug.on` the context is created with the debug flag and
  a callback prints the messages to `stdout`, except four NVIDIA notification ids.
- Offscreen frames (`Render::framebuffer`) are drawn in a framebuffer created for the frame:
  a 4-sample texture and a `GL_DEPTH24_STENCIL8` renderbuffer, resolved into a second
  framebuffer when antialiasing is on (the default); a texture and a `GL_DEPTH32F_STENCIL8`
  renderbuffer otherwise. `snapshot` reads the pixels as RGBA and drops the alpha channel.

## 1.7 Objects and render order

`Object` holds a `ready` flag and `reSize (const View &)`. `Object2D` adds
`render (const glm::mat4 &)` and a side (left or right). `Object3D` adds
`render (const View &, const OptionsLight &)`, `getScale` (the radius of the sphere on which it is
drawn) and visibility.

| Base | Classes |
|---|---|
| `Object3D` | `World` (`Field` and its 8 kinds, `Landscape`), `Polygon` → `Lines` → `Coast`, `Border`, `Rivers`, `Departements`; `Points` → `Cities`, `GeoPoints`; `Grid`, `Land`, `String3D`, `Test` |
| `Object2D` | `Colorbar`, `Image`, `Mapscale`, `ArrowKey`, `Ticks`, `String2D` |

`Scene::render` draws one frame:

1. `glClear` of colour and depth; `Test::render` (returns at once).
2. The 3D objects: landscape, fields, geopoints, coast, borders, rivers, départements, grid, cities,
   land. They are sorted by increasing `getScale` with `std::sort`, so the inner spheres are
   drawn first. Each one is skipped if not ready or hidden. For plane projections the clip
   distances are enabled, and cylindrical projections draw each object in up to 3 passes.
3. The 2D objects, with the matrix of their side: image, colour bar, map scale, arrow key,
   message, pick panels of geopoints, date, title, ticks, texts.

Default scales: field, landscape, points, cities and land 1.0; coast, borders, rivers,
départements and grid 1.005.

## 1.8 Images and containers

- `ReadPng` reads any PNG as 8-bit RGBA with libpng, then copies it bottom row first into an RGB
  or RGBA buffer. Used by the landscape (`.png`) and the font atlases.
- `WritePng` writes an RGB image, bottom row first, with four text chunks: `Author`
  (`user@host`), `Creator`, `Options` (the options of the scene) and `Time`.
- `Bitmap` reads the 54-byte header of a BMP file, the width and height at offsets 18 and 22 and
  the data offset at 10, then `3 × width × height` bytes, and swaps BGR to RGB. Used by
  `--image.path`, BMP landscapes and the old bitmap fonts.
- `Container::create (file, keep)` returns a `containerFA` for an FA (LFI) file, and a
  `containerPlain` otherwise; with `keep`, the container is cached by file name.
  `containerPlain` indexes the messages by the values of 7 GRIB keys
  (`discipline="0",parameterCategory="0",...`); `containerFA` lists the articles that hold a
  grid-point GRIB2 message. Both iterate over these names, give the next and previous one, and
  return a `codes_handle` for a name. Used by `--diff`, `--review`, the shell `list` command and the
  loader.

# Part 2: problems

`tools/run.sh` builds two tools:

- `tools/probe.cc`, linked with `libglGrib.so` and the EGL backend, runs one case per problem;
- `tools/gltrace.cc`, a library preloaded with `LD_PRELOAD`, which watches the GL calls of glgrib.
  It names each program from its shader sources, logs the active uniforms of each program, every
  uniform looked up and its location, the messages of `GL_DEBUG_OUTPUT` (enabled in the first
  context, debug flag or not), the calls per frame and the live objects.

`tools/alltests.sh` runs the 207 tests of `scripts/runtest.pl` with `gltrace.so`, and
`tools/uniforms.pl` summarizes their traces. All 207 tests ran; every GL object was deleted at
exit; in multi-frame tests the number of live objects stays constant.

## O1: `getOpenGLVersion` misreads most versions

`getOpenGLVersion (float V)` takes the minor version from `int (1000 × (V − major))`, then strips
trailing zeros. A float such as 4.6 is 4.5999999, so:

| `--render.opengl.version` | major.minor asked | Result |
|---|---|---|
| 3.3 | 3.299 | |
| 4.1, 4.2 | 4.99, 4.199 | exit status 1: `Arguments are inconsistent` (`EGL_BAD_MATCH`) |
| 4.3 (default), 4.4, 4.5 | right | runs |
| 4.6 | 4.599 | exit status 1 |

Only 4.0, 4.3, 4.4 and 4.5 work. The option is a float, so "4.10" cannot be expressed either.

## O2: GL objects deleted in the wrong context

Vertex arrays belong to one context; their names are small integers, the same in every context.
The destructors of the wrappers call `glDelete*` in whatever context is current:

- `WindowSet::runShell` deletes a closed window with `delete w`, without making its context
  current.
- `Batch::~Batch` calls `clear ()`, destroys its context, then its scene is destroyed.
- `Window::~Window` destroys the GLFW window, and its context, before its scene is destroyed.
- `glStop` runs after `delete wset`, when the windows are gone.

`probe clone` draws the grid and the coast in a `Batch` A, clones it (B shares A's objects), makes
A current and deletes B. B's destructor deletes its two vertex arrays by name in A, where the same
names are A's two vertex arrays. A then draws nothing:
10,843 non-black pixels before, 0 after, and `gltrace` shows `GL_INVALID_OPERATION in
glBindVertexArray(non-gen name)` for `MONO` and `GRID`. With GLFW, the scene is destroyed after its
context: the deletions go to no context, or to the context of another window if one is current
(code reading).

## O3: caches shared by unrelated contexts

The program cache, the geometry cache, the font cache and the index buffers of `drawElements` are
process-wide. They are only right if all contexts share their objects. glgrib's own windows do,
since every window after the first is a clone. But `WindowSet::createWindow` is public, and a second
call creates an unshared context. `probe two` creates two `Batch` objects: the first draws 10,843
non-black pixels, the second 0, since it uses the programs and buffers of the first context.

## O4: field and landscape at the same depth

The default scale is 1.0 for fields and for the landscape. Both are drawn on the same sphere with
`GL_LESS`, so each pixel goes to the one that rounds closer. With `--field[0].path t850.grb
--landscape.on`, 65,013 of the 65,259 pixels of the globe differ from the field alone (mean
error 34%). With `--field[0].scale 1.001` the field covers the landscape (mean error 0.18%, at the
limb). The tests that draw a field over the landscape mostly set `--field[i].scale` above 1, or
`--landscape.scale 0.999`, by hand.

`std::sort` is not stable; objects of equal scale keep their order only because libstdc++ uses an
insertion sort for fewer than 16 elements.

![t850 over the landscape: same scale (left), field alone (middle), field at 1.001 (right)](fig/zfight.png){width=95%}

## O5: OpenGL version requirements

The code needs more than the context it asks for:

| Feature | Needs | Where |
|---|---|---|
| `#version 440 core` | GLSL 4.40 (GL 4.4) | all 55 shaders, through `version.h` |
| `glMapNamedBuffer`, `glUnmapNamedBuffer` | GL 4.5 (direct state access) | `OpenGLBuffer::Mapping`, 28 uses |
| compute shader, `glDispatchCompute` | GL 4.3 | particles |
| `glDrawElementsInstancedBaseInstance` | GL 4.2 | `drawElementsInstanced` |
| shader storage binding points 33 to 36 | 37 bindings; the minimum of GL 4.3 to 4.6 is 8 | palette, isofill |
| storage blocks in vertex shaders | the minimum of GL 4.3 to 4.6 is 0 | 7 vertex shaders: geometry, vertical, particles |

The default `--render.opengl.version` is 4.3. glgrib works because Mesa returns its highest core
version (4.6) when asked for 4.3, and gives 80 binding points and 16 vertex storage blocks. A driver
that returns exactly 4.3 would reject the shaders; one with fewer bindings would fail at link time.
The README lists Intel, AMD and NVIDIA GPUs as tested; only Mesa on Intel and llvmpipe were checked
here.

## O6: pixel alignment

`GL_UNPACK_ALIGNMENT` and `GL_PACK_ALIGNMENT` keep their default of 4: OpenGL expects each row of
an image to start at a multiple of 4 bytes. glgrib's RGB buffers are packed (3 × width bytes per
row). For a width that is not a multiple of 4, `glTexImage2D` reads each row one or more bytes off,
and reads up to 3 × height bytes past the end of the buffer. A 301 × 150 PNG with a vertical black
stripe, used as landscape in a lat/lon projection, gives a slanted stripe (first black column 30 at
the top, 125 at the bottom; 166 for both with a 300-pixel width).

![Landscape PNG with a vertical stripe: 300 pixels wide (left), 301 (right)](fig/align.png){width=70%}

All images shipped with glgrib have widths that are multiples of 4, so only user images are hit.
`Render::snapshot` reads RGBA "because GL_RGB does not work well with all combinations of
width/height": the same alignment.

## O7: `Bitmap`

- Rows of a BMP file are padded to 4 bytes; `Bitmap` reads `3 × width × height` contiguous bytes.
  A 3 × 2 image gets 3 wrong pixels of 6, a 5 × 2 image 5 of 10 (`probe bitmap`).
- The signature `BM`, the bit depth and the compression are not checked: a 32-bit BMP is read as a
  24-bit one, with no error.
- A negative height (top-down BMP) gives `std::bad_alloc`.
- `if (! fh.read (h, 54)) std::runtime_error (...)` lacks `throw`. A 2-byte file then goes on with
  an uninitialised header: `std::bad_alloc` in one run, `Cannot seek BMP file` in another.

## O8: `Png`

- `WritePng` sets `mess` when `fclose` fails and returns without throwing. Writing to `/dev/full`
  succeeds silently, though the data was lost.
- On an error, `WritePng` destroys its write structure with `png_destroy_read_struct`, which is
  for read structures (code reading; valgrind sees no error with libpng 1.6.43).
- `ReadPng` creates `Buffer` objects after `setjmp`. When libpng fails, it `longjmp`s past their
  destructors (undefined behaviour in C++). A truncated 256 × 256 PNG leaks 264,192 bytes
  (valgrind). `fp` is changed after `setjmp` without `volatile`, so its value after the jump is
  indeterminate.
- `ReadPng` with a format other than `GL_RGB` or `GL_RGBA` throws before destroying the libpng
  structures: 9,781 bytes leaked (valgrind).

## O9: `Program` error paths

- `Program::load ("NOSUCH")` throws `Cannot open /shaders/NOSUCH.vs`, but the entry stays in the
  map. A second `load` returns it with no exception and `programID` uninitialised (0 in the
  probe, `glIsProgram` false). The message shows the unresolved path.
- When a stage fails to compile or link, the shader objects already created and the program are not
  deleted (code reading).
- The message gives the program name but not the stage, and the line numbers refer to the expanded
  file in `share/glgrib/shaders`, not to the sources.
- `Program` is copyable and its destructor deletes the GL program. The cache only copies programs
  before they are compiled, so it is safe today, but nothing prevents a double delete.
- `shaderLog` and `programLog` use variable-length arrays, a GNU extension.

## O10: `Container`

- `containerPlain::getNextExt` loops up to `index.size () - 1`. For an empty index this is
  `SIZE_MAX`, and the loop reads out of bounds. `glgrib --review.on --review.path notgrib.txt`
  dies with a segmentation fault (exit status 139); so does `probe container`.
- `Container::clear` empties the cache of kept containers without deleting them.
- `containerPlain::getHandleByExt` does not stop at the first match; with duplicate names it
  opens the file again and leaks the previous handle. `searchHandleByExt` throws on a malformed
  selector with the file open and the handle not freed. `containerFA::getHandleByExt` throws with
  the LFI unit open (code reading).
- `Container::iterator` owns a raw pointer and deletes it, but is copyable: a copy would delete it
  twice (code reading; the code only uses temporaries).

## O11: `expand.pl`

- The script writes the files it expands, and never removes others. After deleting
  `src/TEST.gs`, the installed `TEST.gs` remains. `Program::read` would still link it, since the
  geometry stage is optional; likewise a stale `.cs` would turn a program into a compute program.
- An include cycle (`a.h` includes `b.h`, which includes `a.h`) makes the script loop and grow
  until it is killed (20 s timeout in `run.sh`).
- A header included twice is pasted twice; there is no guard.
- No `#line` directive: compiler messages point into the expanded file.
- `make` rewrites the 55 files at every run; the script does not create `share/glgrib` and does not
  check its writes.

## O12: offscreen framebuffer per frame

`Render::framebuffer` creates and deletes, at every frame, 2 framebuffers, 2 textures and one
renderbuffer when antialiasing is on (1, 1 and 1 otherwise). The trace of a 3-frame run shows
`genTex=2 delTex=2` at every frame. A framebuffer that is not complete throws without deleting
them. The depth buffer is 24 bits with antialiasing and 32 bits float without, so depth ties (O4)
may resolve differently.

## O13: redundant calls

- `Program::use` calls `glUseProgram`, then calls it again for the same program when switching.
  Half the `glUseProgram` calls are redundant: 6 of 12 per frame for a field with coast, grid and
  colour bar.
- `drawElements` and `drawElementsInstanced` build a `std::vector` from the initializer list, look
  it up in a `std::map` keyed by vectors, query `GL_ELEMENT_ARRAY_BUFFER_BINDING` with
  `glGetIntegerv`, bind, draw and restore, at each call.
- Each `set` builds a `std::string` and looks it up in a `std::map`; 78 uniforms per frame in the
  same run.

These costs are small next to the drawing on this machine; the uniform locations are cached
(`glGetUniformLocation` is called only at the first frame). No buffer is uploaded again from frame
to frame, except where the data changes (interpolation: 1.6 MB per frame).

## O14: no GL error check

No `glGetError` call exists in the sources. Errors appear only with `--render.debug.on`, and then
on `stdout`, mixed with the program output, with no hint of the object drawn. The traces of the 207
tests found one error: `GL_INVALID_VALUE in glDrawArraysInstanced` in the `CONTOUR` program, in 8
tests (`contour_diff`, `mercator`, `precipeurope`, ...). `isoline_t::render` draws
`d.size = data.size () - 1` instances, which is -1 for an isoline with no point. The error is
harmless, but nothing reported it.

`OpenGLBuffer::map` does not check for a null pointer either.

## O15: uniform names

A misspelt uniform is silently ignored (location -1). Over the 207 tests, these (program, uniform)
pairs are looked up and absent from the linked program:

| Program | Uniform | In the source | Tests | Origin |
|---|---|---|---|---|
| `FONT` | `texture` | no | 92 | `String.cc` sets `texture`; the sampler is `tex`, set by `Font` |
| `SCALAR_POINTS` | `reliefLight` | no | 5 | `FieldScalar` sets it for the 3 scalar programs |
| `POINTS`, `STREAM` | `valmin` | declared, unused | 29, 8 | dead declaration |
| `VERTICAL` | `Nz` | declared, unused | 17 | dead declaration |
| `MONO` | `light` | no | 108 | generic `set (OptionsLight)` |
| `ISOFILL`, `LANDSCAPE` | `lreverse` | no | 1, 2 | generic `set (OptionsLight)` |
| `GRID`, `MONO` | `proj_kc` | no | 21, 24 | generic `View::setMVP` |

The last three rows are expected: generic code sets every uniform a program might have. The first
four are dead code or a missing feature (relief light for scalar points). No uniform type mismatch
was found (it would give `GL_INVALID_OPERATION`).

## O16: `GL_EXTENSIONS` in a core profile

`glSetupDebug` prints `glGetString (GL_EXTENSIONS)`, which a core profile does not support. The
call returns NULL and raises `GL_INVALID_ENUM`; `printf ("%s", NULL)` is undefined behaviour, and
glibc prints `(null)`. The extensions are listed with `glGetStringi (GL_EXTENSIONS, i)`.

## O17: dead code

- `Test::setup` and `Test::render` start with `return;`. `Scene` still holds a `Test`, calls both
  each frame, and `TEST.vs/gs/fs` are installed (they compile, but are never loaded).
- `OpenGLBuffer (size_t, const T *)` has an `if (0)` branch that passes the size in elements to
  `glNamedBufferData`, which expects bytes.
- `Program::hasUniform`, the public default constructor, the two private constructors and the
  `active` flags are unused or useless.
- `OpenGLTexture::bind (target)` names a texture unit `target` and throws for any unit but 0.
- `Clear.h` ends its namespace with `};`.

## O18: metadata of the snapshots

`WritePng` stores `Author` = `user@host` and `Time` in every image. Two runs give different files
for the same pixels, so references cannot be compared byte for byte. Images shared outside
also carry the login and host name.

# Part 3: proposals

## Fixes that need no decision

### OP1: parse the version as text (O1)

Read `--render.opengl.version` as a string `"M.m"` (or round: `minor = lround (10 × (V − major))`).
Check that the context returned has at least the version asked for (`GL_MAJOR_VERSION`,
`GL_MINOR_VERSION`), and say which version failed when the backend refuses it.

### OP2: delete objects in their own context (O2, O3)

- `Render` gets a `destroyScene ()` that makes its context current and destroys the scene. `Batch`
  and `Window` call it first in their destructors, before the context is destroyed.
- `WindowSet` makes the context of a window current before deleting it.
- `glStop` clears the caches while a context is still current: `main` calls it before deleting
  the last window, or the backend keeps a hidden root context until `stopBackend`.
- Every new context shares with that root context (`eglCreateContext (..., root, ...)`,
  `glfwCreateWindow (..., root)`), so the caches of O3 are always right.

### OP3: pixel alignment (O6)

Call `glPixelStorei (GL_UNPACK_ALIGNMENT, 1)` and `glPixelStorei (GL_PACK_ALIGNMENT, 1)` in
`glInit`. `snapshot` can then read RGB directly.

### OP4: a correct BMP reader (O7)

Check `BM`, a 40-byte or larger info header, 24 bits, no compression. Read row by row with the
padded stride, handle a negative height, and throw on every read error. About 40 lines.

### OP5: `Png` without `setjmp` (O8)

Use the simplified API of libpng 1.6 (`png_image_begin_read_from_file`,
`png_image_finish_read`, `png_image_write_to_file`): it reports errors by return value, needs no
`setjmp`, and reads directly as RGB or RGBA with a negative stride for the bottom-up order. Throw
when `fclose` or the write fails. The text chunks need the classic API; keep it for writing, with
`png_destroy_write_struct` and all C++ objects created before `setjmp`.

### OP6: `Program` (O9, O13)

- Store `std::unique_ptr<Program>` in the cache; delete the copy constructor and assignment.
- Erase the entry when `read` or `compile` throws; delete the shaders and the program on errors.
- Put the stage and the resolved file in the message.
- `use` calls `glUseProgram` once, and only when the program differs from the current one of the
  context (a per-context current id, since O2 makes contexts explicit).
- Replace the variable-length arrays by `std::string (len, '\0')`.

### OP7: `Container` (O10)

Return `empty` at once for an empty index; delete the containers in `clear`; break at the first
match; close the file and free the handle before throwing (a small RAII guard); make `iterator`
move-only.

### OP8: `expand.pl` (O11)

- Expand into a temporary directory, then replace the installed directory, so that removed sources
  disappear. With CMake, list the outputs and remove the others.
- Keep a stack of the files being expanded: an include already on the stack is an error, and a
  header already expanded in this file is skipped (an implicit guard).
- Emit `#line 1 N` after each `// start include` and `#line L 0` after each end, and write the table
  of file numbers in a comment at the top, so that `Shader.cc` can translate driver messages back to
  source files.
- Do not rewrite a file whose content has not changed, so that `make` stays quiet.

### OP9: persistent offscreen framebuffer (O12)

Create the framebuffer at the first frame and when the size or the antialiasing changes; delete it
in the destructor of the `Render`. Use the same depth format in both paths (`GL_DEPTH32F_STENCIL8`
if O4 keeps depth ties). Delete the objects before throwing.

### OP10: cheaper draws (O13)

Give each object that uses `drawElements` its own element buffer in its vertex array, created with
the vertex array, and drop the global map and the `glGetIntegerv`. Optionally, key uniforms by
`const char *` or by an enum resolved once per program.

### OP11: check GL errors (O14, O16)

- A `glCheck (where)` helper that loops on `glGetError` and throws with the name of the object;
  called after each object is drawn, and after each frame, when `--render.debug.on` is set (zero
  cost otherwise).
- The debug callback writes to `std::cerr`, prefixed with the program in use; with
  `--render.debug.on`, `GL_DEBUG_OUTPUT` is enabled even if the context has no debug flag (Mesa
  supports it).
- Skip `isoline_t::render` when `d.size <= 0`.
- List extensions with `glGetStringi`.
- `Mapping` throws when `glMapNamedBuffer` returns NULL.

### OP12: check uniform names (O15)

With `--render.debug.on`, `getUniformLocation` warns once for each (program, name) that is absent,
unless the name belongs to the generic set of `View::setMVP` and `set (OptionsLight)`. The tests
then flag typos. Remove `set ("texture", 0)` from `String.cc`, the unused `valmin` and `Nz`
declarations, and decide whether `SCALAR_POINTS` should support `reliefLight` or stop receiving it.
`tools/uniforms.pl` can run in the test suite meanwhile.

## Decisions for the maintainer

### OP13: which OpenGL version to require (O5)

Question: what is the minimum GL version, and should glgrib check it?

| Option | Consequences |
|---|---|
| A. Require 4.5 core, default `--render.opengl.version 4.5`; check the limits (bindings, vertex storage blocks) at start-up | matches what the code uses; clear message on old drivers; drops pure 4.3/4.4 drivers (very old by now) |
| B. Stay at 4.3: `#version 430`, bind buffers before `glMapBuffer` instead of DSA, binding points below 8 | wider support in theory; work in the shaders and in 28 mappings; the vertex storage blocks still need a driver above the minimum |
| C. Keep as is | works on Mesa, NVIDIA and AMD drivers that return their highest version; fails obscurely elsewhere |

Recommendation: A. Renumber the binding points 33–36 below 16 at the same time; that is a change in
`buffer_index.h` and the palette and isofill headers only.

### OP14: depth of objects at the same scale (O4)

Question: how should objects that share a sphere be drawn?

| Option | Consequences |
|---|---|
| A. Default field scale 1.001 (or slightly above the landscape) | one line; changes the default of an option and the images of runs that relied on it; several fields at 1.0 still fight |
| B. Draw in a stable order and use `GL_LEQUAL`, so the last object drawn at equal depth wins (fields after the landscape, in the order given) | images follow the order of the objects; no option change; ties broken by rounding still give some noise for slightly different meshes |
| C. A depth offset per object (`glPolygonOffset` or a small bias in the shaders) by rank | exact; most code |

Recommendation: B with `std::stable_sort`, plus A for the field defaults, since a field drawn
under the landscape is never wanted.

### OP15: the `Test` object (O17)

Remove `Test.h`, `Test.cc` and the `TEST` shaders, or keep them as a debugging aid behind an
option (`--scene.test.on`). Recommendation: remove; the trace tools of this report are a better
debugging aid. The other dead code of O17 can go without a decision.

### OP16: metadata of the snapshots (O18)

Options: keep `Author` and `Time`; drop them; or keep them behind an option
(`--render.offscreen.metadata.on`). Recommendation: keep `Creator` and `Options`, drop `Author`
and `Time` by default. References would then compare byte for byte.

## Order

1. OP1, OP11, OP3: small, and they make errors visible for the rest.
2. OP2: correctness of multi-window sessions; needed by OP6's per-context state.
3. OP4, OP5, OP7: file readers, independent of each other.
4. OP6, OP8, OP12: shader pipeline and uniform checks.
5. OP9, OP10: performance, last.
6. Decisions: OP13 first (it fixes the target of OP6 and OP10), then OP14 (changes reference
   images; do it in a separate commit), OP15 and OP16.
