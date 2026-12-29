# Line layers read in the background (NP14 E)

## Problem

With `--*.lines.resolution auto`, a line layer (coast, borders, rivers, départements) is read again
when the view crosses a resolution threshold or leaves its box. The read ran in the frame
(`Scene::update` → `updateLinesAuto` → `setup`), so the window froze for its duration. A frame at
60 frames per second has 16.7 ms. With the index of NP14 D, the reads after the first one are a
few ms at `f`, but the first read of each file still takes 30–60 ms, and the départements 20–40 ms
(measured below, on Xvfb).

## What is done

- **The read on another thread.** `Lines::setup` copies what the readers need (options of the
  reader, selector, GSHHG masks, extra shapefiles) into a request, and `Lines::read` runs
  `GSHHG::read` or `ShapeLib::read` on it. These touch no OpenGL. When the layer is in background
  mode, `setup` starts `read` with `std::async` and returns at once. The `std::future` is kept in
  the layer with a generation number.
- **The current lines stay.** The layer keeps drawing its lines (coarser, or of the previous box)
  until the new ones arrive.
- **Collect between frames.** At each `Scene::update`, `collectLines` asks each layer for the reads
  that have finished (`wait_for (0)`, never blocking). The result of the latest request is uploaded
  on the main thread, which owns the OpenGL context (`Lines::upload`: `LineStrips::setup`, which now
  also makes its vertex array again). The results of older requests are dropped: the view has moved
  on. A read that fails prints `Error: ...` and the layer keeps its lines.
- **Wake the window.** The reader thread calls `Backend::postEmptyEvent` when it ends, and
  `Render::needsFrame` is true while a read has finished. With render on demand, an idle window
  draws the new lines without waiting for input (the wait of the main loop is also bounded by
  0.1 s).
- **Where it applies.** Only in a window (`Scene::update (realtime)`, that is `Window::renderFrame`),
  after the first frame, and only for a layer that already has lines. Offscreen renders
  (`--render.offscreen.on`, EGL), the synchronous shell, the first frame and option changes read in
  the frame, as before. `Render::framebuffer` (offscreen frames, shell `snapshot`) first waits for
  the reads running and uploads them, so a written image always has the lines of its view.
- **Copies and exit.** A `std::future` of `std::async` is not copyable, and destroying it waits for
  its thread. The list of reads is a member whose copy starts empty, so a layer can still be copied
  (window `clone`), and a layer that is destroyed or cleared first waits for its reads: no thread
  outlives its layer. A copy made while a read was running reads again (`Lines::isStale`: the lines
  drawn are not those of its state).
- **Thread safety of the readers.** The cache of the GSHHG index has a mutex per file (NP14 D);
  `ShapeLib` and `DBase` have no shared state; `Resolve` only reads.
- **Log.** With `GLGRIB_LINES_LOG=1`, a read in the background is marked `background`; `total_ms`
  is what the frame waited (the upload only).

About 200 lines: `Lines.h`, `Lines.cc`, `LineStrips.cc`, `Scene.h`, `Scene.cc`, `Render.h`,
`Render.cc`.

## Measures

A window on Xvfb (llvmpipe, 800 × 600), coast, borders and départements in `auto`, a zoom over
Brittany from 60° to 0.12° of field of view, then a pan of 5°, driven by a shell script
(`tools/zoom.sh`):

| File | Read (ms) | Frame waited (ms) |
|:--|--:|--:|
| `gshhs_i.b` (first read) | 17.1 | 2.0 |
| `gshhs_h.b` (first read) | 29.6 | 0.0 |
| `gshhs_f.b` (first read) | 57.2 | 0.1 |
| `gshhs_f.b` (next boxes) | 3.9 – 7.2 | 0.0 – 0.1 |
| `departements-20180101.shp` | 22.6 – 41.1 | 0.3 – 1.2 |
| all 24 reads in the background | 0.4 – 57.2 | at most 2.0 |

Before, the frame waited for the whole read. The three reads of the first frame are in the frame,
as before (0.3–0.6 ms at `c`).

A second run, with the machine busy (a build on 16 cores at the same time): the départements took
140–160 ms to read, and the frames waited at most 1.3 ms.

## Checks

- The final snapshot of the window is identical (0 pixels differ) to the same run with the
  background reads off (`tools/zoom.sh`).
- With EGL (synchronous shell) no read is in the background.
- `share/doc/lines/tools/check.sh` (105), `share/doc/coast-domain/tools/check.sh` (122),
  `share/doc/lines-resolution/tools/check.sh` (77), `share/doc/lines-index/tools/check.sh`: no
  failure.
- The regression tests, in check mode (`CHECK=1`, EGL, antialiasing off) against a build of
  master (e3ae1d9b): the frames of the 225 tests are identical, no failure.
- With `AUTO=1 COMP=1` against the reference images: no failure; the same small differences as on
  master (antialiasing, particles drawn at random).

## Limits

- After a threshold, the lines sharpen a fraction of a second later; a coarse version is drawn
  meanwhile.
- No prefetch of the next resolution (left out, as proposed).
- Reads are not cancelled: a read that is no longer wanted runs to its end, and its result is
  dropped. Two reads of the same GSHHG file wait for each other (mutex of the index).
- Clearing a layer (new options) waits for its reads running, at most the duration of one read.
