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

Then the decisions X4 and TP9 were implemented (section "Decisions X4 and TP9"): a check mode
`CHECK=1`, multisampling off and exact comparison with a baseline. With it, every test
reproduces exactly; the only exception found, the particles, was a data race, now fixed.

Last, the items left without a decision were done (section "Remaining items"): no colon in the
frame name of `offscreen_format`, tests for `review` and `arrowkey`, and a check script for the
GLFW window under Xvfb.

| # | Problem | Status | How |
|---|---------------------------|----------|---------------------------------------|
| T1 | `mpihalo` random; `streammotion` follows the wall clock | fixed | `srand (1)`; offscreen, time = frame / `stream.motion.fps` (default 25) |
| T1 | MSAA noise of 20 tests | done (X4, TP9) | check mode `CHECK=1`: MSAA off, exact comparison; documentation images keep MSAA |
| T1 | `particle_stream` divergence | fixed (X4, TP9) | a data race in `FieldParticle` (`std::vector<bool>` written by OpenMP threads) |
| T2 | no automatic check | done (TP9); TP10 deferred | `CHECK=1 BASE=<dir>` in `runtest.pl` and `renderall.sh` |
| T3, T4 | stale references, weight | deferred (TP10) | |
| T5 | missing field, bad selector, no image: exit status 0 | fixed in `runtest.pl` | a test fails on a non-zero status, on `Cannot load field`, or without image |
| T5 | `shell_batch` writes no image; `shell` does not run the shell | fixed | both run a script (`scripts/tests/*.in`) with `snapshot` |
| T5 | `fatal.on` aborts (status 134) | left to windows (W7) | test `fatal_missing` accepts any failure |
| T6 | `Author`/`Time` in the PNG | done on opengl-fixes (X2) | comes with the merge; `runtest.pl` passes `--render.offscreen.metadata.off` there (Q5) |
| T7 | no CI | deferred (TP11) | |
| T8 | `HELP=1` stops at `0`; `die` exit statuses; deletes `TEST*.png` in the current directory; `NAME=all` stops at the first failure; `die` without name; `convert` unchecked; dead code; `glGrib.db` / `~/.glGribrc` | fixed | each test in `test.run/<name>`, `HOME` set there, `Resolve` reads `$HOME` |
| T8 | the 207 declarations in one Perl list | left | moving them is a change of layout, not a fix; not asked by TP4 |
| T9 | hand-made GPU lines lost; `gauss_greenwich` missing; `MPI.md` changes | fixed | `share/doc/glgrib/gpus.md`; pages regenerated; seed |
| T10 | `debug`, `shell` test nothing | fixed | `debug` checks its output; `shell` runs a script |
| T11 | no test for `POLAR_SOUTH`, `rotate_earth`, `field[3]`, `%D`/`%F`, `fatal.on`, bindings | fixed | 5 tests, `scripts/tests/bindings.sh` |
| T11 | `arrowkey`, `review` | fixed | 2 tests |
| T11 | GLFW window | fixed outside `runtest.pl` | `scripts/tests/window.sh DISPLAY` (Xvfb); in CI: TP11, deferred |
| T11 | Tk interface | left | needs a display and a script of Tk events; not in TP8 |
| T11 | `:` in the name of the `offscreen_format` frame | fixed | the colons of `%D` are removed after the check of the name |
| T12 | AE −1 on size change; lost frames; `Cannot load field` dropped | fixed | `scripts/tests/{renderall.sh,mkreport.pl}` |

Shared problems: the exit status 134 of `fatal.on` (an uncaught exception in `main`) belongs to
windows W7 and is not changed here. glgrib exits with status 1 when a field cannot be loaded on
branch shell-fixes (HD3); this branch also detects the message in the driver (TP3), which stays
useful with the merge.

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
| `offscreen_format` | `--render.offscreen.format TEST_%N_%F_%D.png`; the name must be `TEST_0000_SURFNEBUL.TOTALE_2019:01:03_12:00:00.png` (renamed afterwards, see "Remaining items") |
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

# Decisions X4 and TP9

The maintainer chose an exact check (AE 0) with multisampling off, against a baseline rendered the
same way from the base commit; the documentation images keep MSAA (X4, TP9).

## The check mode

`scripts/runtest.pl`:

| Variable | Effect |
|---|---|
| `CHECK=1` | `AUTO=1`, and `--render.antialiasing.off` added at the end of each command of a test |
| `BASE=<dir>` | with `CHECK=1`: the frames of each test are compared with `<dir>/<test>/TEST_*.png` |
| `SAVE=<dir>` | the frames of each test are copied to `<dir>/<test>/` (a baseline, with `CHECK=1`) |

For each test, the comparison looks at the names of the frames (a frame on one side only is a
difference), their sizes (`identify`), then the pixels (`compare -metric AE`, must be 0). A
difference fails the test, with one line per frame; `NAME=all` lists them again at the end, with
the tests that have no baseline (a new test: reported, not failed). The exit status is 1 if a
frame differs or a test fails.

```
Test rotate_earth differs from the baseline: TEST_0001.png: AE 1
Differs from the baseline: rotate_earth/TEST_0001.png: AE 1
Failed tests: rotate_earth
```

`scripts/tests/renderall.sh` passes `CHECK` and `BASE` on: `CHECK=1` makes an MSAA-off render
(a baseline), `CHECK=1 BASE=<dir>` also compares. The frames that differ are listed in
`OUT/DIFFERS` (their frames are kept), the failed tests in `OUT/FAILED`; both are printed at the end
and the exit status is 1 if either is not empty. The relative paths given are made absolute.

The baseline is best rendered with the tests of the tree being checked and the glgrib of the base
build: a glgrib reads its shaders and `glGrib.db` next to its binary, and the test data from the
tree it runs in, so

```
CHECK=1 scripts/tests/renderall.sh $PWD /base/bin/glgrib-egl /base/lib /tmp/base
CHECK=1 BASE=/tmp/base scripts/tests/renderall.sh $PWD $PWD/bin/glgrib-egl $PWD/lib /tmp/new
```

where `/base` is a build of the base commit (a `git worktree`). The options of the tests are then
the same on both sides, and a base commit older than the check mode can be used.
`share/doc/glgrib/TESTING.md` (new, linked from `README.md`) and `HELP=1` document the variables.
Without `CHECK=1` nothing changes. `mkreport.pl` needed no change: it compares any two renders.

## Two renders with MSAA off

All tests were rendered twice with `CHECK=1` (`renderall.sh`, MSAA off) on this build, then twice
more after the fix below, each compared with the first: **212 tests (211 with frames, `fatal_missing` writes none), 632 frames, all identical
(AE 0)** in the four renders, including every test known to be noisy with MSAA: `citylight`,
`mpihalo`, `palette_values`, `palette_values_grad`, `particle_stream`, `ssmigeopointlatlon`,
`ssmigeopoints`, `ssmigeopointspolar`, the `stream_*` tests, `streammotion`, `ptypefixed`,
`isofill_level`, `obspickheight`, `precipeurope`, `verticaltkelevel`.

The 23 noisy tests (those above and the 5 `particle_*` tests) were then run 3 more times against
the first render. Two runs differed, each in one test: `particle_stream` once, `particle_latlon`
once, from the second frame on (AE 2,300 to 6,000 at frame 1, growing to 150,000 at frame 19).
Run alone, `particle_latlon` differed in 2 of 12 runs, `particle_stream` in 1 of 12, also with
`--field[0].particle.even.off`: not the counts of the even density, not MSAA. This is the
divergence of `particle_stream` seen once in 9 runs in the study (T1), and it happened with MSAA
on too: the first normal render of this work had `particle_latlon` diverging (222,000 pixels at
frame 19).

## Fix: a data race in the particles

`FieldParticle` builds the wind texture in an OpenMP loop that writes `valid[i]`, the mask of the
points where the wind is defined. `valid` was a `std::vector<bool>`: its elements are bits of
shared words, and two threads writing neighbouring bits at the boundary of their chunks can lose
one of the writes. A point then looks undefined, the texture has a hole, and the particles that
cross it respawn elsewhere (the first frame shows no trail yet, hence the divergence from frame 1).
`valid` is now a `std::vector<char>`. No other `std::vector<bool>` is written in a parallel loop.

After the fix, each `particle_*` test was run 25 times in check mode (125 runs): all identical
to the first render, which therefore had the correct mask.

## Checks

`tools/check.sh` gains 24 checks (62 in all, 0 failure): in check mode the PNG options hold
`--render.antialiasing.off` (not in `AUTO` mode); a frame of `CHECK=1` equals a direct run with
`--render.antialiasing.off` and differs from the MSAA frame; `HELP=1` documents `CHECK`, `BASE`,
`SAVE`; a baseline made by `SAVE`; `bw`, `rotate_earth`, `citylight`, `stream_lambert` and
`palette_values` pass against it; a baseline frame altered by one pixel gives exit status 1 and
names that frame only; a frame of another size, a frame missing on either side are reported; a
test without baseline passes and is reported; `renderall.sh` with `CHECK=1 BASE` gives 0 on an
identical render, 1 with an altered frame, lists it in `DIFFERS` and keeps the frames, and
renders without MSAA; no `std::vector<bool> valid` in `FieldParticle.cc`, and 8 runs of
`particle_latlon` identical to the first.

## Normal render

A normal render (MSAA on) of all tests with this branch, compared with the render of
`tests-fixes` before this work: no failed test, no new or lost frame; 38 frames of 18 tests
differ by 1 to 38 pixels, all MSAA noise of the known tests (`citylight`, `ptypefixed`,
`particle_stream` 1 pixel, `stream_*`, `palette_values*`, ...); with `-fuzz 3%` the largest is
38 pixels (`ptypefixed`). No reference image changes.

# Remaining items

The items of the first "What is left" that needed no decision.

## The name of the `offscreen_format` frame

glgrib writes the date of `%D` with colons (`2019:01:03_12:00:00`), and its format codes (`%N`,
`%D`, `%F`) cannot choose another date format. The colons were in the name of a tracked reference
file: fine on Linux, not on the file systems of Windows. `runtest.pl` still checks the name that
glgrib wrote (`%check`, `images`: `TEST_0000_SURFNEBUL.TOTALE_2019:01:03_12:00:00.png`), then
removes the colons from the names of the frames, before the GIF, `SAVE`, `BASE` and `COMP`. The
reference is now `TEST_0000_SURFNEBUL.TOTALE_20190103_120000.png` (`git mv`, same image) and
`MISC.md` follows. glgrib itself is not changed.

## `review`, `arrowkey`

| Test | What |
|---|---|
| `review` | `--review.on --review.path share/glgrib/testdata/uv200.grib`: one frame per field of the file (u and v, 2 frames) |
| `arrowkey` | the vector field of the test `vector` with `--arrowkey.on --arrowkey.units m/s`: the reference arrow, bottom right |

The pages `MISC.md` and `VECTOR.md` are regenerated. With a GRIB file, `review` writes as title
the extension of the field in its index (`255/255/255` for this file); the test
does not turn the title on. This is the existing behaviour, not changed here.

![`review` (2 frames), `arrowkey`](fig/newtests2.png)

## The GLFW window

`scripts/tests/window.sh DISPLAY [WORK]` (model: `bindings.sh`) tests the GLFW backend on an X
display. If no server answers on `DISPLAY`, it starts `Xvfb` there and stops it at the end.

- The window, driven by a shell script (`snapshot`, `sleep 4`, `snapshot`, `close`): exit
  status 0, two snapshots of 800 × 800 with more than 1000 colours, identical.
- The same with three `Right` keys sent by `xdotool` (`windowfocus --sync`) after the first
  snapshot: the view moves, the snapshots differ (skipped if `xdotool` is missing).
- The GLFW offscreen backend (`--render.backend glfw --render.offscreen.on`): one frame.

It takes 14 s, and passed 8 runs out of 8 on `:357` and `:358` (Mesa llvmpipe under Xvfb). It is
not a test of `runtest.pl`, and nothing runs it automatically: running it in CI is part of TP11,
deferred. The Tk interface still has no test (it would need a script of Tk events).

## Checks

`tools/check.sh` gains 5 checks and one is changed (67 in all, 0 failure): the frame of
`offscreen_format` is `TEST_0000_SURFNEBUL.TOTALE_20190103_120000.png`; with a format without
`%D` the test fails (`unexpected image names`); `review` passes with 2 different frames;
`arrowkey` passes, and its frame differs from the same run with `--arrowkey.off`;
`window.sh` on `${WINDOW_DISPLAY:-:357}` passes.

## Render

A normal render (MSAA on) of all tests, compared with the render of `tests-fixes` before this
work: 214 tests (2 new), 635 frames, no failed test. The frame of `offscreen_format` has its new
name and is identical (AE 0); the new tests add 3 frames. 44 frames of 20 tests differ by 1 to 44
pixels: the known MSAA noise (`citylight`, `particle_stream`, `ptypefixed`, `stream_*`,
`palette_values*`, `ssmigeopoint*`, ...); the changes are in the driver and cannot change pixels.
No reference image changes; the references of `review` and `arrowkey` are added.

# What is left

- Deferred by the maintainer: the references (TP10) and CI (TP11), with the automatic run of
  `window.sh` and `bindings.sh`.
- With the merge of other branches: the PNG metadata (`Author`, `Time`) is done on opengl-fixes
  (X2), where `runtest.pl` passes `--render.offscreen.metadata.off` (Q5); glgrib exits with
  status 1 when a field cannot be loaded on shell-fixes (HD3); the exit status of `fatal.on`
  (an uncaught exception, 134) is windows W7.
- The Tk interface has no test.
- The 207 declarations stay one Perl list (layout only, not wanted).
- The check mode needs a baseline rendered on the same machine: frames without MSAA are exact
  run to run, not across drivers or GPUs.
