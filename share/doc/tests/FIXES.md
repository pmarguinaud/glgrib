---
title: "glgrib tests: fixes"
subtitle: "branch tests-fixes"
date: 2026-12-25
---

# Summary

This branch fixes the problems of `TESTS.pdf` that need no decision: the seed of `mpihalo` and
the clock of `streammotion` (T1), the silent failures (T5), the fragile driver (T8), the drift of
the generated pages (T9), the two tests that tested nothing (T10), the missing tests (T11) and
the merge tools (T12). The decisions (T1 MSAA, T2, T3, T4, T6, T7) are left for the maintainer.

`tools/check.sh` checks each fix (38 cases, all passing). A full render of the 212 tests (207 +
5 new) has no failed test. Its only changes beyond the known noise are those of the fixes.

| # | Problem | Status | How |
|---|---------------------------|----------|---------------------------------------|
| T1 | `mpihalo` random; `streammotion` follows the wall clock | fixed | `srand (1)`; offscreen, time = frame / `stream.motion.fps` (default 25) |
| T1 | MSAA noise of 20 tests | decision (TP9, TP12) | |
| T1 | `particle_stream` divergence | not reproduced | once in 9 runs in the study; never seen here |
| T2 | no automatic check | decision (TP9, TP10) | |
| T3, T4 | stale references, weight | decision (TP10) | |
| T5 | missing field, bad selector, no image: exit status 0 | fixed in `runtest.pl` | a test fails on a non-zero status, on `Cannot load field`, or without image |
| T5 | `shell_batch` writes no image; `shell` does not run the shell | fixed | both run a script (`scripts/tests/*.in`) with `snapshot` |
| T5 | `fatal.on` aborts (status 134) | left to windows (W7) | test `fatal_missing` accepts any failure |
| T6 | `Author`/`Time` in the PNG | decision (TP13, O18) | |
| T7 | no CI | decision (TP11) | |
| T8 | `HELP=1` stops at `0`; `die` exit statuses; deletes `TEST*.png` in the current directory; `NAME=all` stops at the first failure; `die` without name; `convert` unchecked; dead code; `glGrib.db` / `~/.glGribrc` | fixed | each test in `test.run/<name>`, `HOME` set there, `Resolve` reads `$HOME` |
| T8 | the 207 declarations in one Perl list | left | moving them is a change of layout, not a fix; not asked by TP4 |
| T9 | hand-made GPU lines lost; `gauss_greenwich` missing; `MPI.md` changes | fixed | `share/doc/glgrib/gpus.md`; pages regenerated; seed |
| T10 | `debug`, `shell` test nothing | fixed | `debug` checks its output; `shell` runs a script |
| T11 | no test for `POLAR_SOUTH`, `rotate_earth`, `field[3]`, `%D`/`%F`, `fatal.on`, bindings | fixed | 5 tests, `scripts/tests/bindings.sh` |
| T11 | GLFW window, `arrowkey`, `review`, Tk | left | need a display (CI decision TP11) or were not in TP8 |
| T12 | AE −1 on size change; lost frames; `Cannot load field` dropped | fixed | `scripts/tests/{renderall.sh,mkreport.pl}` |

Shared problems: the exit status 134 of `fatal.on` (an uncaught exception in `main`) belongs to
windows W7 and is not changed here. Whether glgrib itself should exit with a non-zero status
when a field cannot be loaded is a behaviour choice; this branch detects the message in the
driver instead (TP3), and glgrib still exits with 0.

# Changes

## T1: `mpihalo` and `streammotion`

`mpihalo` shuffles the 80 tasks with `rand`. The shuffle now starts with `srand (1)`: the
10 frames, and `MPI.md`, are the same at each run.

`FieldStream::render` took the time of the waves from `gettimeofday`. A field now knows whether
it is drawn offscreen (`Field::setOffscreen`, called by `Scene::setFieldOptions` from
`render.offscreen.on`). Offscreen, the time is `(frame − 1) / fps`, with the new option
`--field[i].stream.motion.fps` (default 25); the first frame is at time 0. Windows keep the wall
clock. Two renders of `streammotion` now differ by 1 pixel in 2 of 36 frames (MSAA), instead of
206,000 pixels in every frame.

## T5: failures are failures

In `AUTO` mode, `runtest.pl` reads the output of glgrib (and copies it to its own). A test fails
when glgrib exits with a non-zero status or a signal, when it prints `Cannot load field`, or when
it writes no image. The message names the test and the reason:

```
Test bw failed: Cannot load field : Could not open share/glgrib/testdata/nonexist.grb ...
```

A table `%check` declares what else a test must do: `fail` (an expected failure),
`output` (a pattern its output must match) and `images` (a pattern for the names of its images).

`shell_batch` used a script of the test data with a `sleep 5` and no `snapshot`: in `AUTO` mode it
ran without the offscreen options and wrote nothing. It now runs
`--shell.on --shell.script scripts/tests/shell_batch.in` (load a field, `snapshot`). `shell`
runs `scripts/tests/shell.in`: a `snapshot`, `set --grid.on --coast.on`, a second `snapshot`.
`AUTO` keeps `--shell.on` when there is a script. The images of the shell command `snapshot`
(`snapshot_NNNN.png`) are renamed `TEST_NNNN.png`.

## T8: the driver

- `help` loops with `defined`; `HELP=1` and `README=1` exit with 0.
- Each test runs in `test.run/<name>`, with links `share` and `scripts` to the tree (removed
  after the run). The driver deletes only the images of that directory. Two tests can run at the
  same time, and a `TEST_0000.png` left in the current directory no longer shifts the numbering.
  `renderall.sh` and `repeat.sh` work unchanged.
- `NAME=all` goes on after a failure, then prints `Failed tests: ...` and exits with 1. An unknown
  test is a failure with its name.
- `convert` (GIF) is checked. The `fork` of `compare` is replaced by a pipe; `thumb_` and `$ext`
  are gone. `COMP=1` still only writes `test.log` (an automatic check is decision TP9).
- `HOME` is set to the test directory, and `Resolve` now reads `$HOME` before `getpwuid` (the
  usual rule of Unix programs). A `glGrib.db` in the current directory or in `~/.glGribrc` can no
  longer change the images; `glGrib.db` of the installation is used.

## T9: pages

The GPU list is read from `share/doc/glgrib/gpus.md`, which holds the 6 lines of `README.md`,
including the A100 and GH200 lines added by hand. The pages are regenerated: `POINTS.md` gains
`gauss_greenwich`, `SHELL.md` gains `shell_batch`, `MISC.md`, `PROJECTION.md` and `CLOUD.md` gain
the new tests, and tests made of several commands say "First of N commands". Expected failures
are not shown. `check.sh` regenerates the pages and compares them with the tracked ones.

## T10, T11: tests

`debug` must print `GL_RENDERER`. New tests:

| Test | What |
|---|---|
| `polar_south` | `POLAR_SOUTH` projection |
| `rotate_earth` | `scene.rotate_earth`, 2 frames |
| `t1198_4f` | 4 fields (`field[3]`): the 3 cloud layers of `t1198_3l` and orography contours |
| `offscreen_format` | `--render.offscreen.format TEST_%N_%F_%D.png`; the name must be `TEST_0000_SURFNEBUL.TOTALE_2019:01:03_12:00:00.png` |
| `fatal_missing` | missing file with `fatal.on`: must fail |

`scripts/tests/bindings.sh` loads a field with the Perl and the Python bindings under EGL, takes
two snapshots and checks them.

![`shell_batch`, `shell` (second frame, after `set`), `polar_south`, `t1198_4f`](fig/newtests.png)

## T12: merge tools

`renderall.sh` and `mkreport.pl` are copied into `scripts/tests/` (the copies of the
maintainer's tree are unchanged). `renderall.sh` keeps the `Cannot load field` lines in
`WARNINGS`, and writes the run time of each test in `TIMES`. `mkreport.pl` counts a frame whose
size changed (`compare` fails, or compares the common part only and gives 0) or that exists on
one side only as a difference of all its pixels.

# Checks

`share/doc/tests/tools/check.sh`, run from the top of the tree, works in a scratch directory:
38 checks, 0 failure. They cover: two runs of `mpihalo`; `streammotion` with MSAA off (identical
runs, moving lines, `fps 50` frame 2 = `fps 25` frame 1); a missing file, a bad selector and a
test without image fail (through `tools/wrap.sh`); `shell_batch`, `shell`, `fatal_missing`;
`HELP=1`; an unknown test; the test directory; a private `~/.glGribrc` read by glgrib but not by
the tests; `debug`; the pages; the new tests; the bindings; `mkreport.pl` on a size change and
a lost frame; `renderall.sh` `TIMES`.

# Render comparison

All tests rendered with the branch (`renderall.sh`, 212 tests) and compared with the master
render `options-fixes` (`compare -metric AE`, and with `-fuzz 3%`):

- failed tests: none (`fatal_missing` passes as an expected failure and has no image);
- changed by the fixes: `mpihalo` (seed, 84,154 pixels over 10 frames), `streammotion` (time,
  7.4 M pixels over 36 frames), `shell` (a second frame; the first one is identical), and
  `shell_batch` (an image, none before);
- new: `polar_south`, `rotate_earth`, `t1198_4f`, `offscreen_format` (and `fatal_missing`, no
  image);
- noise only: `citylight`, `isofill_level`, `obspickheight`, `palette_values`,
  `palette_values_grad`, `particle_stream`, `precipeurope`, `ptypefixed`, `ssmigeopointlatlon`,
  `ssmigeopoints`, `ssmigeopointspolar`, `stream_eurat01`, `stream_glob025`, `stream_lambert`,
  `verticaltkelevel` (1 to 31 pixels);
- all the other tests are identical.

# Reference images

Updated: `mpihalo` and `streammotion` (frames and GIF), `shell` (2 frames and a GIF). Added:
`shell_batch`, `polar_south`, `rotate_earth` (with GIF), `t1198_4f`, `offscreen_format`. 8 tests,
58 files.

# What is left

- Decisions: MSAA for checks and documentation (TP9, TP12), automatic check (TP9), references
  (TP10), PNG metadata (TP13, also O18), CI (TP11).
- `fatal.on` exits by an uncaught exception (status 134): windows W7.
- glgrib still exits with 0 when a field cannot be loaded; the driver catches it.
- `offscreen_format` puts colons in a tracked file name (the date of `%D`, as glgrib writes it):
  fine on Linux, not on Windows file systems.
- The tests are still one Perl list; the GLFW window, `arrowkey`, `review` and the Tk interface
  have no test.
- `particle_stream`: the divergence of the study was not seen again.
