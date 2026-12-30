# Running the tests

The tests are declared in `scripts/runtest.pl`; `HELP=1 perl scripts/runtest.pl` lists them
with their options. Each test runs in `test.run/<test>`, from the top of a built tree.

```
NAME=bw perl scripts/runtest.pl                 # one test, in a window
NAME=all AUTO=1 perl scripts/runtest.pl         # every test, offscreen
```

| Variable | Effect |
|---|---|
| `NAME` | a test, or `all` (goes on after a failure, lists the failed tests at the end) |
| `AUTO=1` | offscreen: the frames are written in `test.run/<test>/TEST_*.png` |
| `COMP=1` | mean absolute error against the reference images `share/doc/glgrib/samples`, in `test.run/test.log` |
| `CHECK=1` | check mode: `AUTO=1` with `--render.antialiasing.off` |
| `BASE=<dir>` | with `CHECK=1`: compare each frame exactly with `<dir>/<test>/TEST_*.png` |
| `SAVE=<dir>` | copy the frames of each test to `<dir>/<test>/` |
| `GLGRIB_BIN` | the glgrib to run (default `bin/glgrib`; `bin/glgrib-egl` without display) |
| `NOMOVIE=1` | no `TEST.png` (animated PNG of the frames, 256 colors, made with `ffmpeg` when there are several) |
| `GDB=1` | run glgrib under `gdb` |
| `README=1` | regenerate `README.md` and the pages `share/doc/glgrib/*.md` |

A test fails when glgrib exits with a non-zero status or a signal, prints `Cannot load field`,
or writes no image; the exit status of `runtest.pl` is then 1.

## Check mode

Multisampling (MSAA) is not reproducible on some drivers: two runs of the same glgrib can differ
by a few pixels on the edges of lines. The reference images of `share/doc/glgrib/samples` are
documentation images, rendered with MSAA (the default), and are compared with a tolerance only
(`COMP=1`).

The check mode compares frames exactly. With `CHECK=1`, every command of a test gets
`--render.antialiasing.off` (last, so that it wins); without MSAA, two runs give the same frames.
The baseline is a render made the same way, with the glgrib to compare with:

```
# Baseline: the tests of this tree, run with the glgrib of the base build
CHECK=1 SAVE=/tmp/base GLGRIB_BIN=/path/to/base/bin/glgrib-egl \
  LD_LIBRARY_PATH=/path/to/base/lib NAME=all perl scripts/runtest.pl

# Check: the same tests with this build
CHECK=1 BASE=/tmp/base GLGRIB_BIN=bin/glgrib-egl LD_LIBRARY_PATH=lib NAME=all perl scripts/runtest.pl
```

A glgrib finds its shaders and its `glGrib.db` next to its binary (`../share/glgrib`), and the
test data in the tree it runs from: the base build only needs to be built, at the base commit (a
`git worktree` for instance). Running the tests of the current tree on both sides keeps the
options of the tests the same; a test that is new has no baseline and is reported, not failed.

For each test, `BASE` mode compares the names of the frames, their sizes (`identify`) and their
pixels (`compare -metric AE`, which must give 0). A difference fails the test:

```
Test bw differs from the baseline: TEST_0000.png: AE 1
...
Differs from the baseline: bw/TEST_0000.png: AE 1
Failed tests: bw
```

The same with `scripts/tests/renderall.sh`, which renders every test, one at a time, and copies
the frames to `OUT/<test>/`:

```
CHECK=1 scripts/tests/renderall.sh $PWD /path/to/base/bin/glgrib-egl /path/to/base/lib /tmp/base
CHECK=1 BASE=/tmp/base scripts/tests/renderall.sh $PWD $PWD/bin/glgrib-egl $PWD/lib /tmp/new
```

The second command lists the frames that differ in `/tmp/new/DIFFERS` (their frames are kept in
`/tmp/new/<test>/`), the failed tests in `/tmp/new/FAILED`, prints both, and exits with 1 if
either is not empty.

Without `CHECK=1`, nothing changes: the frames are rendered with MSAA, as the documentation
images.
