---
title: "glgrib tests: technical documentation and proposals"
subtitle: "master (18049ab8)"
date: 2026-12-24
---

# Summary

glgrib has one test driver, `scripts/runtest.pl` (528 lines, 116 KB). It declares 207 tests,
each a glgrib command line with a kind, a description and a name. With `AUTO=1`, the driver
runs `glgrib` offscreen and moves the images to `test.run/<name>/`. With `README=1`, it writes
the documentation pages `README.md` and `share/doc/glgrib/<KIND>.md`. Each page shows the
reference image of each test, taken from `share/doc/glgrib/samples/` (355 files, 265 MB,
tracked in git). Nothing compares a new image with its reference automatically. There is no CI,
and the Debian package skips the tests. Before each merge, the maintainer renders every test
twice with two untracked scripts, `renderall.sh` and `mkreport.pl`, and reads a PDF of the
differences.

That practice works. It found real regressions in PRs #11 to #39. Its weak points are the
following:

- 22 tests change from one run to the next;
- a test that loses its data still "passes";
- the references weigh 1.1 GB in the history and go stale;
- the merge tools are outside the repository.

Part 1 documents the current system. Part 2 lists the problems. `tools/run.sh` reproduces each
one on master (output in `tools/run.out`). Part 3 proposes fixes in two groups: those that need
no decision, and the decisions for the maintainer.

| # | Problem | Severity | Effort | Decision |
|---|---------------------------------|------|------|-----|
| T1 | 22 tests are not reproducible. 20 differ by 1 to 54 pixels: 4x multisampling (MSAA) of the Intel driver, gone with `--render.antialiasing.off`. `mpihalo` uses Perl `rand` without a seed (up to 14,001 pixels per frame). `streammotion` reads the wall clock (206,000 pixels per frame). `particle_stream` diverged once in 9 runs | high | small | partly |
| T2 | No automatic check: `COMP=1` writes a mean error to `test.log` and never fails; GIF-only references (8 tests) cannot be compared; the merge tools are untracked | high | medium | yes |
| T3 | References are updated by hand and go stale: after PR #40, 77 tests (219 frames) will no longer match; 8 animations cannot be checked at all | medium | small | yes |
| T4 | Repository weight: references 265 MB in the tree, 1,080 MB in the history (62 commits; one full refresh is 206 MB); test data 3.3 GB | medium | medium | yes |
| T5 | Silent failures: a missing or unreadable field gives exit status 0 and an image without the field; `shell_batch` writes no image and passes; `shell` does not test the shell in `AUTO` mode | high | small | no |
| T6 | Images never byte-identical: PNG text chunks `Time` and `Author` (`user@host`); every re-render changes every file for git | low | small | yes |
| T7 | No CI: no `.github/`, `dh_auto_test` empty, only `bufr2nc` has a `ctest`. Software rendering (llvmpipe) works and is deterministic. It is about 2 times slower here and differs from the GPU images by 1% to 32% of the pixels | medium | medium | yes |
| T8 | Fragile driver: `HELP=1` stops at the first option equal to `0`; runs in the current directory and deletes `TEST*.png` there; two runs in one directory clobber each other; `NAME=all` stops at the first failure; `die` without a message; `convert` not checked; results depend on `glGrib.db` found in the current directory or `~/.glGribrc` | medium | small | no |
| T9 | Generated pages drift: a regeneration drops 2 lines added by hand to `README.md`; `gauss_greenwich` is not on any page; `MPI.md` changes at each regeneration | low | small | no |
| T10 | Redundant tests: `bw`, `debug`, `optionsfile`, `select_grib` and `shell` give the same image | low | small | no |
| T11 | Missing coverage: no test for the GLFW window, the shell in batch, `POLAR_SOUTH`, `scene.rotate_earth`, `arrowkey`, `review`, `render.offscreen.format` with `%D`/`%F`, `field[3]` and above, the Perl, Python and Tk bindings | medium | medium | no |
| T12 | `mkreport.pl` subtracts 1 from the total when two frames have different sizes; `renderall.sh` keeps only `^Warning` lines and misses `Cannot load field` | low | small | no |

# Part 1: how the tests work

## 1.1 Declaring a test

`@test` (`runtest.pl:142-390`) is a flat list of 4-tuples:

```perl
 'CONTOUR', "Low-res contour", contour1 => '--render.width 1024 --render.height 1024
    --landscape.on --field[0].path share/glgrib/testdata/contour/t0049.grb --field[0].type CONTOUR',
```

| Element | Use |
|---|---|
| kind (`CONTOUR`) | Page of the documentation, `share/doc/glgrib/CONTOUR.md` |
| description | Title of the section on the page; `HELP=1` |
| name (`contour1`) | `NAME=contour1`, `test.run/contour1/`, `samples/contour1/` |
| options | A string split by `Text::ParseWords::quotewords`, or a Perl sub |

A sub is called with 0, 1, 2... until it returns `undef`. Each value is one glgrib command. Three
tests use a sub: `tharmonic4` (40 commands), `mpitrans` (24) and `mpihalo` (10). A duplicate name
is fatal. The 207 tests by kind: SATELLITE 34, CONTOUR 23, VERTICAL 18, MISC 16, VECTOR 16,
SCALAR 13, STRING 12, MPI 11, ISOFILL 9, STREAM 7, SPECTRAL 6, HEIGHT 5, LAND 5, PARTICLE 5,
POINTS 5, CLOUD 3, GRID 3, LAMBERT 3, LANDSCAPE 3, PALETTE 3, PROJECTION 3, DIFF 2, SHELL 2.

## 1.2 Running a test

The driver is controlled by environment variables:

| Variable | Effect |
|---|---|
| `NAME=t` | Run test `t`; `NAME=all` runs every test in name order |
| `AUTO=1` | Offscreen: adds `--render.offscreen.on --render.offscreen.format TEST_%N.png`, removes `--shell.on` |
| `GLGRIB_BIN` | Binary (default `bin/glgrib`); `renderall.sh` uses `bin/glgrib-egl` |
| `NOMOVIE=1` | No `TEST.gif` (otherwise `convert -delay 20` of all the frames when there is more than one) |
| `COMP=1` | `compare -metric MAE` against `share/doc/glgrib/samples/t/`, appended to `test.run/test.log` |
| `GDB=1` | Run under `gdb` |
| `HELP=1`, `README=1` | List the tests; write the pages (both end with `die`, exit status 255 and 2) |

In `AUTO` mode the driver deletes `TEST*.png` in the current directory. It then runs each command
with `system (...) and die`. glgrib numbers the snapshots: `%N` takes the first free number, so
the 40 commands of `tharmonic4` give `TEST_0000.png` to `TEST_0039.png`, plus one final frame.
The driver then moves the images to `test.run/<name>/`. The test data paths are relative
(`share/glgrib/testdata/...`), so the driver must run at the top of the tree.

Multi-frame tests come from `--render.offscreen.frames N` (11 tests) or from a sub (3 tests): 14
tests, 14 GIF references. 192 tests make one image. `shell_batch` makes none: its argument is a
script, not an option, so `AUTO` is turned off.

Run times on the Intel Meteor Lake GPU of the development machine (quiet machine, one run of each
test, `tools/repeat.sh`):

| | |
|---|---|
| Total, 207 tests | 245 s |
| Median | 0.7 s |
| Under 1 s / 1-3 s / 3-10 s / over 10 s | 124 / 74 / 6 / 3 tests |
| Longest | `tharmonic4` 22.1 s, `mpitrans` 12.9 s, `interpolation` 11.1 s, `travelling` 8.4 s |

## 1.3 Documentation pages

`README=1` writes `README.md` and `share/doc/glgrib/GLGRIB.md`. These start with a hard-coded
list of tested GPUs and the first test of each kind. It also writes one page per kind (23 pages,
205 sections). A test appears with `samples/<name>/TEST.gif` if it exists, otherwise with
`TEST_0000.png`. Its options come from the first command only, wrapped at 70 columns. Tests whose
first word is not an option are skipped (`shell_batch`). The pages show 205 of the 355 reference
files: 191 first frames and 14 GIFs. The other 150 files (87 MB) are only there for
comparisons.

## 1.4 References

`share/doc/glgrib/samples/<name>/` holds the frames `TEST_NNNN.png` and, for animations,
`TEST.gif`. `*.png` is in `.gitignore`, so a new reference is added with `git add -f`. No script
updates the references. The maintainer copies `test.run/<name>/*` by hand. The last commits:
`478a1908` (75 images, 41 MB, on branch `palette-fixes`), `8a9fc996` (5 images), `115bbe5d` (all
images recreated, 206 MB).

| | Files | Size |
|---|---:|---:|
| `TEST_NNNN.png` | 341 | |
| `TEST.gif` | 14 | |
| Total in the tree | 355 | 265 MB |
| Largest: `streammotion`, `offscreen`, `tharmonic4`, `travelling`, `particle_latlon` | | 36, 32, 26, 21, 19 MB |
| History of `samples/` reachable from HEAD | 1,578 blobs | 1,080 MB |

One test has no reference (`shell_batch`). Eight animations have only a GIF and no frames:
`citylight`, `interpolation`, `mpitrans`, `particle_glob025`, `particle_lambert`,
`particle_stream`, `particle_t1198c22`, `travelling`. The test data (`share/glgrib/testdata`, 2,616
files) is tracked too: 3.3 GB at HEAD.

## 1.5 The merge practice: `renderall.sh` and `mkreport.pl`

The two scripts are in `share/doc/merge-tools/` of the maintainer's tree, untracked.

`renderall.sh TREE GLGRIB_BIN LIBDIR OUT [LIST]` runs every test (or a list) with
`NAME=t AUTO=1 NOMOVIE=1`, a 300 s timeout and `MESA_SHADER_CACHE_DISABLE=true`. It copies the
frames to `OUT/<t>/`, records failing tests (non-zero exit) in `OUT/FAILED`, and keeps the
`^Warning` lines in `OUT/WARNINGS`.

`mkreport.pl --base B --new N [--base2 B2] --out DIR` compares each frame with
`compare -metric AE` (number of differing pixels). With `--list`, it prints the tests that differ.
These are rendered a second time on the base (`--base2`) to measure their noise. A test is
"noise" when its difference is at most 10 pixels per frame, or at most twice its noise, unless
`--desc` announces a change for it. For each changed test it writes the before, after and
difference images, plus a zoom on the densest cluster of changed pixels, into a LaTeX report.

The flow for a merge is: render the base, render the branch, `--list`, render the listed tests
again on the base, then the report (`share/doc/merge-*/merge.pdf`). It compares two renders made
on the same machine. It does not use the references.

# Part 2: problems

Every number below was measured on master 18049ab8 with `bin/glgrib-egl` on the Intel GPU
(Mesa), unless "code reading" is said. "Render" means one full run of the 207 tests. Four renders
were used: `options-fixes` and `pr29-36` by the maintainer, one by `tools/repeat.sh`, and the
references themselves.

## T1: tests that are not reproducible

Two renders of the same code differ in 18 or 19 tests (the maintainer's renders `options-fixes` and `pr29-36` also differ in `cities*` and `text_overlap`, a real change of PR #38 between them). Across the four renders, 22 distinct tests
differ. `tools/repeat.sh` ran each of them 3 times:

| Test | Differing frames | Pixels per frame (max) | Cause |
|---|---:|---:|---|
| `streammotion` | 36/36 | 206,637 | Wall clock: `FieldStream.cc:794`, `timea = getTime () - d.time0` (`gettimeofday`) drives the waves |
| `mpihalo` | 10/10 | 14,001 | `runtest.pl:267`: Perl `rand ()` without `srand` picks the 80 tasks |
| `ptypefixed` | 1/1 | 54 | MSAA |
| `stream_lambert`, `stream_eurat01`, `stream_glob025` | 1/1 | 24, 19, 9 | MSAA |
| `palette_values`, `palette_values_grad` | 1/1 | 4, 13 | MSAA |
| `ssmigeopoints`, `ssmigeopointlatlon`, `ssmigeopointspolar` | 1/1 | 1, 10, 12 | MSAA |
| `isofill_level`, `precipeurope`, `precipfixed` | 1/1 | 13, 2, 4 | MSAA |
| `citylight` | 13-15/36 | 4 | MSAA |
| `particle_stream` | 5-11/20 | 1 | MSAA; once, a divergence (below) |
| `obskmglobe`, `obstrackaircraft`, `obstrackbuoy`, `joachim`, `glob025verticaltke`, `verticaltkelevel` | 1/1 | 1 | MSAA (seen in 1 of 4 renders) |

Experiments:

- **OpenMP is not the cause.** With `OMP_NUM_THREADS=1`, `ptypefixed`, `stream_lambert`,
  `palette_values_grad`, `ssmigeopointlatlon`, `stream_eurat01` and `particle_stream` still differ
  by the same amounts.
- **Multisampling is.** With `--render.antialiasing.off` (through `tools/wrap.sh`), 3 runs of
  `ptypefixed`, `stream_lambert`, `palette_values`, `palette_values_grad`, `ssmigeopointlatlon`,
  `ssmigeopointspolar`, `stream_eurat01`, `isofill_level`, `precipfixed` and `citylight` are identical. Mesa's
  `glthread` is not involved: `mesa_glthread=false` changes nothing. With 8 samples, `ptypefixed`
  differs by 80-87 pixels instead of 35-54.
- glgrib renders into a 4-sample texture (`Render.cc:157`, `glTexImage2DMultisample`, `GL_RGB`)
  and resolves it with `glBlitFramebuffer`. It uses no sample shading and no alpha-to-coverage.
  The differing pixels are edge pixels where a class colour meets a transparent class
  (`#008BFF` vs `#1580C6` in `palette_values`), or one unit in one channel on a blended line
  (`#53C253` vs `#53C252` in `stream_lambert`). The variation is inside the driver. glgrib code
  cannot remove it while MSAA is on.
- **llvmpipe is deterministic.** With `LIBGL_ALWAYS_SOFTWARE=1`, 2 runs of `bw`, `ptypefixed`,
  `stream_lambert` and `isofill` are identical, with MSAA on.
- **`mpihalo` is fixed by a seed.** Two runs with `perl -e 'srand (1); do "./scripts/runtest.pl"'`
  are identical. The same `rand` makes `MPI.md` change at each regeneration (T9).
- **`particle_stream`: cause not found.** With MSAA off, 1 run diverged from frame 1 on
  (2,755 pixels in frame 1, 110,301 in frame 19). The other particle tests never differed in 4
  renders. The particle positions come from `std::mt19937 (opts.particle.seed)`, the respawns
  from a hash of (particle, frame, seed), and the cell counts are integer atomics. The buffers are
  initialised, and a `GL_SHADER_STORAGE_BARRIER_BIT` follows the dispatch (`FieldParticle.cc:502`).
  The divergence is rare: once in 9 runs with MSAA off, never in 16 runs with MSAA on.

Severity high: the noise forces a second render of the base for every merge, and it hides
changes of a few pixels. Effort small for `mpihalo` and `streammotion`. MSAA needs a decision.

## T2: no automatic comparison

- `COMP=1` runs `compare -metric MAE ref new diff_*.png` and appends the output to
  `test.run/test.log`. It never looks at the value: the driver's exit status does not depend on
  it. Without `AUTO`, `COMP` does nothing. It compares PNG frames only, so it skips the 8 GIF-only
  references (code reading).
- `renderall.sh` and `mkreport.pl` do the real work, but they are untracked. They live in one
  working copy. No other contributor can run them.
- `mkreport.pl` compares two fresh renders, not the references. Its threshold is fixed at 10
  pixels per frame or twice the noise. Its output is a PDF for a human to read.

Severity high, effort medium. Where references live, and how tolerant the check is, are
decisions (TP9, TP10).

## T3: stale references

At master, the references match a fresh render: 187 tests are identical, and the other 19 differ
by noise only (T1). The branch `palette-fixes` (PR #40) changes 149 tests. Its commit `478a1908`
updates 75 of them. 77 tests (219 frames) will then differ from their references, by 44% of the
pixels in the median case (colours moved by one level). The 3 particle tests updated by
`478a1908` are GIF-only, so a tool cannot even tell whether the update was needed. Nothing warns
that a reference is out of date. Severity medium, effort small. The fix depends on T4.

## T4: repository weight

- 265 MB of references in the tree, 1,080 MB of reference blobs in the history (1,578 blobs,
  62 commits). The pack is 3.4 GB in all.
- One full refresh (`115bbe5d`) adds 206 MB. Updating the 77 stale tests of T3 would add about
  84 MB.
- The test data, 3.3 GB, is tracked too. A clone costs over 4 GB before any build.
- 150 of the 355 reference files (87 MB) are not shown in any page. They are later frames of
  animations, used only for comparisons.

Severity medium, effort medium, decision (TP10).

## T5: tests that fail silently

- A field that cannot be loaded is not an error. `Field.cc:231` prints `Cannot load field : ...`
  to stdout and goes on. `glgrib-egl --field[0].path nonexist.grb` and a malformed GRIB selector
  both give exit status 0 and an image without the field. `runtest.pl` and `renderall.sh` only
  look at the exit status. A test whose data is renamed would keep passing, and the merge PDF
  would show a "change". `--field[0].fatal.on` exists, but no test uses it, and it aborts glgrib
  (status 134, uncaught exception) instead of exiting cleanly.
- Other errors do stop glgrib: an unknown option or palette (status 1), a missing landscape BMP
  or a missing netCDF file (status 134).
- `shell_batch` writes no image in `AUTO` mode. It still "passes", and it takes 5.8 s, mostly the
  `sleep 5` of its script.
- `AUTO` removes `--shell.on`, so `shell` renders the same image as `bw` (AE 0). No test runs the
  shell.
- Today no test prints `Cannot load field` (checked in the logs of a full render).

Severity high (a regression can hide), effort small.

## T6: images never byte-identical

`WritePng` (`Png.cc:216-235`) stores 4 text chunks: `Author` (`user@host`), `Creator`, `Options`
and `Time` (local time of the run). Two renders of `bw` one second apart have AE 0, but the files
differ. Each copy of a render into `samples/` changes every file for git, even when no pixel
changed. The commits also publish the user and host name of whoever made the reference. Severity
low, effort small. Whether to keep `Author` and `Time` is a decision (TP13).

## T7: no continuous integration

- There is no `.github/` directory. `packaging/debian/rules` empties `override_dh_auto_test`
  ("The tests render images with OpenGL and need a GPU"). The only `ctest` is `bufr2nc`.
  `scripts/check-backends.sh` checks the plugin loading, run by hand.
- Software rendering works. With `LIBGL_ALWAYS_SOFTWARE=1`, `glgrib-egl` renders `bw` in 2.1 s
  (GPU 1.1 s), `ptypefixed` and `stream_lambert` in 2.0 s (1.2 and 1.1 s), and `isofill` in 0.7 s
  (0.4 s), on the 14 cores of the development machine with nothing else running. It is about 2
  times slower, so about 8 minutes for the 207 tests here, more on a runner with fewer cores. It is
  deterministic.
- The llvmpipe images differ from the GPU ones: AE 205,951 of 640,000 pixels for `bw` (32%),
  85,979 for `ptypefixed`, 131,080 for `stream_lambert`, 9,328 for `isofill`. The GPU references
  cannot be used as they are. A CI would need its own references, or would compare a base and a
  branch rendered on the same runner, as `mkreport.pl` does.
- A CI runner also needs the 3.3 GB of test data.

Severity medium, effort medium, decision (TP11).

## T8: fragile parts of `runtest.pl` (code reading, checked where marked)

- `help` loops with `while (my $o = shift (@o))`. It stops at the first option equal to `0`, so
  `HELP=1` shows `palette_values` up to `--values` (checked). `readme` uses `defined`.
- The driver works in the current directory. It deletes every `TEST*.png` there. Two runs in the
  same tree share `TEST_%N.png` and number their frames into each other. A `TEST_0000.png` left by
  a killed run shifts the numbering.
- `system (@cmd) and die` stops `NAME=all` at the first failure, with "Died at line 481" and no
  test name.
- `convert` (GIF) and `compare` are not checked. The `fork`/`exec` of `compare` and the `thumb_`
  and `$ext` code are dead or half-dead.
- `HELP=1` exits with 255 and `README=1` with 2 (checked).
- glgrib resolves `glGrib.db` from the current directory, then `~/.glGribrc/`, then the prefix
  (`Resolve.cc:17-45`). The database holds the user preferences of each field (16 tests set
  `user_pref.off`, the others read them). A preference saved interactively, or a private database
  in `~/.glGribrc`, changes the test images. `bw` has no palette option and gets
  `--field[0].palette.name cloud` from the database (seen in its PNG `Options` chunk).
- The 207 declarations are one Perl list with lines of up to 2,042 characters. A test cannot be
  declared elsewhere, for example next to its feature or in a data file.

Severity medium, effort small.

## T9: generated pages drift (checked)

Running `README=1` in a scratch copy and comparing:

- `README.md` loses 2 GPU lines (NVIDIA A100 and GH200) added by hand after the last generation;
- `POINTS.md` gains `gauss_greenwich`, which is missing from the tracked page;
- `MPI.md` changes at each generation (the `rand` of `mpihalo`);
- the pages show only the first command of `tharmonic4`, `mpitrans` and `mpihalo`.

Severity low, effort small.

## T10: redundant tests (checked)

No two tests have the same options. But 5 tests give the same image (AE 0): `bw`, `debug`
(`--render.debug.on` changes nothing visible), `optionsfile` (the same options from a file),
`select_grib` (the same field through a selector) and `shell` (T5). The first frame of `mpitrans`
is the image of `myproc`. Three of the five make sense: they test the parsing path, not the
image. `shell` and `debug` test nothing in `AUTO` mode. Severity low.

## T11: missing coverage (code reading; counts of tests using an option)

| Feature | Tests |
|---|---:|
| GLFW backend (interactive window); the shell | 0 (only `AUTO`, EGL) |
| `POLAR_SOUTH` | 0 (`POLAR_NORTH` 11, `LATLON` 17, `MERCATOR` 4, `XYZ` 1) |
| `scene.rotate_earth`, `arrowkey`, `review`, `render.antialiasing` | 0 |
| `render.offscreen.format` with `%D` or `%F` | 0 |
| `field[3]` to `field[9]` | 0 (`field[2]`: 6) |
| `--field[i].fatal.on`, error paths (missing file, bad option) | 0 |
| Perl (`libglgrib-glfw-perl`), Python (`python3-glgrib-glfw`), Tk GUI | 0 |
| FA format | 1 (`fa`); `scene.interpolation`, `scene.travelling`, `palette.fixed.on`: 1 each |

Severity medium (the bindings are packaged without a test), effort medium.

## T12: details of the merge tools (code reading)

- `mkreport.pl`: `ae` returns -1 when `compare` fails, for example on frames of different sizes.
  The loop counts the frame but adds -1 to the total, so a test with a size change and no other
  difference shows AE -1.
- `mkreport.pl` compares PNG frames only. Tests are matched by directory, so a test whose frames
  disappeared (glgrib crashed after the copy) is "identical".
- `renderall.sh` keeps only `^Warning` lines, so `Cannot load field` (stdout) is lost with the log
  of a passing test.

Severity low, effort small.

# Part 3: proposals

## Fixes that need no decision

### TP1: seed `mpihalo` (T1, T9)

Replace `rand` by a fixed permutation, or call `srand (1)` in the sub. The images and `MPI.md`
become stable (checked with `srand (1)`). The reference of `mpihalo` changes once.

### TP2: deterministic time for `streammotion` (T1)

In offscreen mode, take the animation time from the frame number: `timea = frame / fps` with a
fixed rate (for example `opts.stream.motion.fps`, default 25). Keep `gettimeofday` for the
window. The reference changes once.

### TP3: make lost fields fail (T5, T12)

- In `AUTO` mode, `runtest.pl` captures the output and fails the test on `Cannot load field`.
- Make `fatal.on` exit with a message and status 1, not an uncaught exception.
- `shell_batch`: run its script with `--shell.script` in `AUTO` mode and make it write an image,
  or mark it as interactive and skip it in `AUTO`. Same for `shell`: add a `--shell.script` with a
  `set` and a `snapshot`, so that it tests the shell.

### TP4: a sturdier `runtest.pl` (T8)

- `help`: `while (defined (my $o = shift (@o)))`.
- Run each test in its own directory `test.run/<name>/`, with the data paths made absolute (or
  `GLGRIB_PREFIX` set). No more deletion in the current directory, and parallel runs become safe
  (`xargs -P`).
- `die ("Test $name failed: $?")`; `NAME=all` goes on and reports a list of failures with exit
  status 1.
- Exit 0 after `HELP` and `README`; check `convert`; remove the `thumb_`, `$ext` and `fork` code.
- Set `GLGRIB_PREFIX` and a private `HOME` (or an option that ignores `~/.glGribrc`), so that the
  user's database cannot change the images.

### TP5: track the merge tools (T2, T12)

Move `renderall.sh` and `mkreport.pl` to `scripts/tests/`. Fix the AE of -1 (count a size change
as a full-frame difference), compare the number of frames, and keep the `Cannot load field`
lines. Write the run time of each test in `OUT/TIMES`.

### TP6: regenerate the pages (T9)

Move the GPU list to a file read by `readme` (for example `share/doc/glgrib/gpus.md`), then
regenerate. `gauss_greenwich` appears, and the hand-made lines survive. Run the generation in a
check: regenerate and `git diff --exit-code`.

### TP7: remove or repair the redundant tests (T10)

`debug` should check something visible, or go. `shell` is covered by TP3.

### TP8: add the missing tests (T11)

Add one test each for `POLAR_SOUTH`, `scene.rotate_earth` (2 frames), `field[3]`, `%D`/`%F` in the
offscreen format, a missing file with `fatal.on` (expected failure), and a smoke test of the Perl
and Python bindings (load a field, take a snapshot) under EGL. The GLFW window can be tested only
with a display (Xvfb); keep it for the CI decision.

## Decisions for the maintainer

### TP9: an automatic check and its tolerance (T1, T2)

Add `CHECK=1` to `runtest.pl` (or to the tracked `renderall.sh`). It compares each frame with
`compare -metric AE` and fails above a threshold. Three choices:

1. **Exact (AE 0) with MSAA off in check mode.** Pass `--render.antialiasing.off` when `CHECK=1`.
   Every test then reproduces exactly on one machine (checked for 10 noisy tests). The check images
   look different from the documentation images, so the check needs its own baseline, rendered
   from the base commit as `mkreport.pl` does.
2. **Tolerance with MSAA on:** fail above 100 pixels per frame (the worst noise is 54), or above
   a per-test value kept next to the declaration. This is simple, but a real change of a few
   pixels passes.
3. **Fuzz:** `compare -fuzz 2%` ignores the one-unit differences but not the edge pixels of
   `palette_values`.

Recommendation: 1 for the check, with TP1 and TP2. Keep MSAA on for the documentation images.
Cost: one option in the driver. The 9 other noisy tests (`stream_glob025`, `ssmigeopoints`... seen once or with 1 pixel) should be checked once with MSAA off.

### TP10: where to keep the references (T3, T4)

| Choice | Clone | History growth | Stale risk | Work |
|---|---|---|---|---|
| a. Git, as now | 265 MB + 1.1 GB history | about 40-200 MB per refresh | high (manual) | none |
| b. Git LFS | small; images fetched on demand | on the LFS server (a GitHub quota; storage and bandwidth beyond it are billed) | high | migration rewrites the history, or starts now |
| c. Separate repository (`glgrib-samples`) | small for the code | in the other repository | medium | a script to update both |
| d. No stored references: compare base and branch renders (current `mkreport.pl` practice) | small | none | none | the check must render twice |

Recommendation: **d for the checks, plus a reduced a for the documentation.** Keep in git only
the images shown in the pages (205 files): first frames, GIFs at a smaller size or as a few
frames. Stop tracking the 150 later frames (87 MB). Do not refresh the pages' images at each
change, only at releases. The checks use base/branch renders (TP9), which never go stale. Moving
the 3.3 GB of test data out of the main repository (option c, or a download step) would help
clones more than any reference choice. That is a separate decision.

### TP11: CI on GitHub (T7)

A GitHub-hosted runner has no GPU. llvmpipe works and is deterministic, but it needs its own
images.

- Job: build with CMake, fetch the test data (3.3 GB: cache it, or keep a smaller subset for CI),
  render the base and the branch with `LIBGL_ALWAYS_SOFTWARE=1`, run `mkreport.pl --list`, fail
  if a test fails or differs without being announced, and attach the PDF as an artifact.
- Cost: two renders per pull request. On a 4-core runner, guess 15 to 30 minutes each (2 times
  the GPU time of 245 s here, times the ratio of cores; not measured on GitHub), free for a public repository. The Actions cache is limited in size per repository (10 GB at the time of writing), so the data must fit in it or be fetched at each run.
- Cheaper start: only the failure check (TP3) and the 30 fastest tests, plus `ctest` and
  `check-backends.sh`.
- Alternative: a self-hosted runner on a machine with a GPU (the maintainer's or an HPC GPU
  node). It is faster and uses the real driver, but needs a machine to maintain.

Recommendation: start with the cheap job (failures, a subset, llvmpipe). Extend it to all tests
once TP4 makes runs parallel.

### TP12: MSAA in the documentation images (T1)

Keep MSAA on for the documentation (it looks better), and use it off for checks (TP9). Or turn it
off everywhere and accept that lines look rougher. Recommendation: keep it on.

### TP13: PNG metadata (T6)

Drop `Author` and `Time` from the snapshots, or only in `AUTO` mode (an option
`--render.offscreen.metadata` with the default on). Keep `Options`, which is useful. Then a
re-render with no visual change leaves git clean. Recommendation: drop `Author` everywhere, keep
`Time` out of test runs.

## Order

1. TP1, TP2, TP3: the noise of `mpihalo` and `streammotion`, and the silent failures (small, no
   decision).
2. TP4 and TP5: a sturdy driver and the merge tools in the repository.
3. TP9 (check with MSAA off) and TP13: an exact automatic check.
4. TP10: decide where the references live before PR #40 updates 77 more tests (84 MB).
5. TP11: CI, starting small.
6. TP6, TP7, TP8: pages, redundant tests, new tests.
