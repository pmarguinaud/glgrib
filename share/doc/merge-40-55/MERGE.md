---
title: "Merge of the fix PRs #40 to #55 (decision Q14 b)"
date: 2026-12-27
---

# Branch

`master+40+41+45+46+47+48+49+51+52+54+55`, from master 18049ab8 (not pushed). It merges the eleven
open fix PRs, one `git merge --no-ff` commit each, then fixes the problems that come from the
combination, adapts the report checks, and re-renders the reference images once from the merged
tree.

Each merge has its report in `<PR>/merge.pdf`: the test images before and after the merge, with
the reason of each change (column *why*) and the noise of the test (the state before the merge
rendered twice). `<PR>/intro.tex` and `<PR>/desc.txt` are the inputs of
`share/doc/merge-tools/mkreport.pl`; its figures are not kept (in the PDF only, made smaller).

# Order

| # | PR | branch | merge commit | why here |
|---|---|---|---|---|
| 1 | #45 | opengl-fixes | 05adc62d | plugin interface, root context, `GL_UNPACK_ALIGNMENT` (for #51), PNG metadata option (for #52) |
| 2 | #41 | windows-fixes | 1b7396b6 | largest overlap with #45 (contexts, framebuffer, element buffers) |
| 3 | #46 | loading-fixes | f09ffc4c | before #48 (crash of the interpolation, L1) and #47 (vector difference) |
| 4 | #40 | palette-fixes | 962f6647 | before #47 (`glGrib.db`) and #49 (`OptionNumberFormat`) |
| 5 | #47 | fields-fixes | 777dcd22 | |
| 6 | #49 | decorations-fixes | f135b12e | |
| 7 | #48 | animation-fixes | 2b3361de | |
| 8 | #54 | perltk-kd2 (with #43, #44, #53) | 098bba95 | after #41 (command queue over render on demand) and #40 (Tk crash fixed by #44) |
| 9 | #51 | landscape-fixes | e5dce41f | test data (`Z.grb` of T479 and T1798) |
| 10 | #55 | lines-resolution (with #42, #50) | f5c50f31 | line readers |
| 11 | #52 | tests-fixes | d3770e09 | particle data race, test driver, new tests |

# Conflicts and their resolution

The full list is in the message of each merge commit.

- **#41 with #45**: the same problems fixed twice (shared objects, offscreen framebuffer,
  element buffers). Kept: the root context of #45 (`glStop` makes it current and clears the
  caches), `offscreen_t`, `OpenGLElements`; dropped: `glContextCreated`/`Destroyed` and
  `drawElements` of #41. Caches never destroyed at exit (#41). `Batch`: setup of #45 inside the
  `try` of #41; review and diff loops in `Render::renderOffscreen` (#41). Plugin interface:
  `makeRootCurrent`, `getKeysHelp`, `backendABI` 2.
- **#46**: `Container` walked by position (`size`, `getExt`; `getNextExt` and `getPrevExt` gone);
  diff and review window sets: ranks (#46) and window pointers (#41).
- **#40**: `runtest.pl` and `MPI.md` (`mpihalo`): scales of #45 with `cold_hot`; key table of #41;
  `STREAM.fs` without unused uniforms.
- **#47**: `glGrib.db` rebuilt from the dump of #40 with the changes of #47 (preferences with
  `cold_hot` and `cloud_auto`); palette range of #47 in the `try` of #40; vector loads with the
  request of #46; `userDir` without passwd entry; saving a palette without home is an error.
- **#49**: a silent duplicate of `OptionNumberFormat::check` removed.
- **#48**: frame numbers in `renderOffscreen` (whole timeline when `offscreen.frames` is 0);
  `RUN_%N` and `--render.offscreen.metadata.off` in `runtest.pl`; `cold_hot` in the new tests;
  `Scene`: stable sort, view version, slot clamp, `getDate`.
- **#54**: command queue of #43 in `Shell::execute`; the shell locks of #41 (WP17) removed from
  `WindowSet::run`, `Window::run` and the GLFW callbacks, which would deadlock with the queue
  (`executeLine` holds the shell lock while it waits for the command); `main` returns the exit
  status of the shell; plugin interface `postEmptyEvent`.
- **#51**: `Png.cc`: reader of #45 (setjmp, RAII) with the RGB/RGBA decoding of #51;
  `LANDSCAPE.fs` and `FieldContour.cc`: heights in metres and relief normal (#51) with the light
  of #48; `fixLandscape` stays removed (#41).
- **#55**: `LandScape.cc`, renamed `Landscape.cc` by #51: the change of #55 ported; `Grid.cc` and
  `Image.cc` of #49; `CONTOUR.vs`: normal of #48 and far clipping of #55; build files
  (`glGribDBase2SQLite` removed by #55); `LineStrips.cc` used `drawElementsInstanced`, removed by
  #45: an `OpenGLElements` member.
- **#52**: `runTest` of #52 with the changes of #48 moved into it; `$HOME` first already in
  `userDir` (#47); `setFieldOptions` calls `reSize` (#48) and `setOffscreen` (#52).
- Reference images: those of the PR merged; all re-rendered at the end.

# Fixes after the merges

Problems that none of the PRs has alone (found by the checks of the reports):

| commit | problem | PRs |
|---|---|---|
| cd24a583 | `t1198_4f` used the palette `cloud`, removed by P4 | #52, #40 |
| a6c26501 | diff of two forecasts drew nothing (unique selectors with the step); crash when a diff window is closed | #46, #40, #41 |
| b39cfab0 | interpolation palette range -1 .. 1 (metadata-only loads give no range) | #48, #46 |
| bbf6e555 | `Unknown palette default` with an older `~/.glGribrc/glGrib.db` | #40, #47 |
| 9b9b23e4 | warnings of inactive uniforms (colour bar, thin lines) with `--render.debug.on` | #45, #40, #55 |
| 601bd019 | `runtest.pl` reported the exit status instead of the load error; `window.sh` sent the keys to the hidden root window | #52, #54, #45 |
| 81571c32 | report checks adapted (each change commented in the script) | all |

These fixes change no reference image: the render after them differs from the render at
d3770e09 (last merge) in 13 tests, all within the noise of the tests (at most 175 pixels in the
72 frames of `travelling`, whose noise is 173).

# Image changes per merge

| PR | tests | changed | references of the PR | same with the PR alone | other | noise only | added |
|---|---|---|---|---|---|---|---|
| #45 | 207 | 131 | 122 | 9 | | 9 | |
| #41 | 207 | 1 | | | `particle_stream`: particle noise | 16 | |
| #46 | 207 | 40 | 40 | | | 19 | |
| #40 | 207 | 155 | 75 | 79 | `particle_latlon`: colours of #40 and particle noise | 2 | |
| #47 | 207 | 2 | 1 | 1 | | 15 | |
| #49 | 207 | 6 | 4 | | `particle_latlon`, `particle_stream`: particle noise | 17 | |
| #48 | 210 | 5 | 5 | | | 15 | 3 |
| #54 | 210 | 0 | | | | 18 | |
| #51 | 210 | 84 | 79 | 1 | `lightdate`, `lightgrib`, `lonathour` (tests of #48): default landscape image of #51; `particle_glob025`: particle noise | 13 | |
| #55 | 217 | 59 | 53 | 4 | `lightdate`, `lonathour` (tests of #48): coastlines of #55 | 14 | 7 |
| #52 | 224 | 4 | 4 | | | 13 | 7 |

*Same with the PR alone*: the test changes in the same way between master and the branch of the
PR alone (renders of each branch), the PR did not update its reference. No change is left
unexplained.

**Noise**: the tests that differ between two renders of the same tree before #52: the particle
tests (data race of the particle update, fixed by #52), `citylight`, `mpihalo`,
`palette_values*`, `ssmigeopoint*`, `stream_*`, `streammotion`, `ptypefixed`, `precipeurope` and
`obstrack*`, a few pixels each.

# Reference images

e1714d96 "Reference images re-rendered from the merged tree": the 224 tests rendered once from the
merged tree (glgrib-egl), 383 files (PNG frames and GIF animations), and the pages generated by
`runtest.pl` (`README=1`: `README.md` and 7 pages of `share/doc/glgrib`) made again from the merged
test list.

A second render of the branch matches these references but in 12 frames of 12 noise tests (1 to
30 pixels: `ptypefixed`, `palette_values*`, `precip*`, `joachim`, `glob025verticaltke`,
`offscreen`, `offscreen_format`, `title`, `verticalground`, `z500t850`) and in `citylight` and
`travelling` (87 and 160 pixels over all frames). The particle tests are now the same at each
render (#52).

# Checks of the reports

Every `share/doc/*/tools/check.sh` of the merged tree, run on the final branch (glgrib-egl, and
GLFW on private Xvfb displays):

| report | ok | failed |
|---|---|---|
| options | 43 | 0 |
| palette | 50 | 0 |
| fields | 73 | 0 |
| decorations | 89 | 0 |
| loading | 106 | 0 |
| animation | 78 | 0 |
| opengl (with the GLFW case, private Xvfb) | 75 | 0 |
| landscape | 108 | 0 |
| lines | 105 | 0 |
| coast-domain | 122 | 0 |
| lines-resolution | 67 | 0 |
| tests | 67 | 0 |
| windows | 91 | 0 |
| perltk | 97 | 0 |
| shell | 98 | 0 |

First run, at d3770e09: palette 2 failures, fields 45, decorations 3, loading 18, animation 2,
tests 5; the opengl probes did not compile (API of #46) and the windows check stopped on a crash
(closed diff window). The causes: changes of one PR seen by the check of another (commit
81571c32) and the problems fixed above. The shell, windows and opengl lines are those after the
follow-ups (see below). The shell locks of WP17 removed by the merge of #54:
the windows check (WP17 cases included) and the GLFW cases of the shell check (200 set/get pairs
from a pipe and from a script, clone, close, window lists) pass.

# To test by hand (PENDING.md, section 3)

The interactive window cannot be checked on a virtual display:

- #41 (`share/doc/windows/FIXES.md`, "What to test by hand"): rotation, zoom and scroll direction,
  `Alt`-arrows for the light (and whether the window manager grabs them), animations, idle
  CPU/GPU, shell commands, resize, diff mode, cursor; `S` compared with `D`.
- #43 (`share/doc/shell/FIXES.md`, HD4 command queue): interactive shell with a window, `clone`,
  `close`, resize, Ctrl-C and exit at the prompt. On the merged branch, the shell locks of WP17
  are removed (see #54 above): the shell with a window is the first thing to try.
- #44, #53 and #54: `glgrib-tk` on a real display with a window manager: search box, index rows,
  Advanced panels, Clone.
- #52: `scripts/tests/window.sh :N` runs the GLFW window checks on any display.

# Follow-ups, done on the branch

- **Shell check** (`share/doc/shell/tools/check.sh`, #43): it built the bindings `glGrib.glfw` and
  `glGrib::glfw` from `glfw.cc` and `glfw.xs`, removed by KD2 (#54). It now uses the bindings built
  in the tree (`make` in `src/perl5/glfw` and `src/python3/glfw`) and tests `glGrib::shell` and
  `glGrib.shell`, plus one case for the deprecated name `glGrib::glfw`. The 18 failures of the
  first adaptation were not changes of behaviour: the Python extension has no rpath and could not
  load `libglGrib.so` (the check sets `LD_LIBRARY_PATH`), `_method_` is now `_execute_`, the
  prerequisite of `glgrib-tk` is `glGrib::shell`, `json` returns decoded arrays (KD2), and the
  window list of a GLFW clone comes in the order of a set of pointers (sorted). 98 ok.
- **`Window::wake`** removed (and `Render::wake`): the shell thread wakes the main loop with
  `Backend::postEmptyEvent` when it queues a command.
- **`Scene::isAnimated`** knows every animation of #48 (rotations, interpolation and timeline,
  travelling, particles, stream motion, scalar mask, geopoints time). The date light, the solar
  hour longitude and the date only change with the interpolation, which is already continuous.
  One fix: a travelling kept the window redrawing after its last frame; it is now animated only
  until then. New windows check: a travelling of 10 frames in 5 s draws 13 frames (about 110
  for a rotation). Offscreen rendering does not use `isAnimated`: no reference changes.
- **opengl check, GLFW case:** the EGL runs inherited `DISPLAY`; on Xvfb, EGL then goes through
  X and prints DRI3 warnings into the messages compared. The EGL runs now unset `DISPLAY`; the
  GLFW case passes on a private Xvfb display.
- **Plugin interface:** `backendABI` 2 is right as it is: master has 1, and no release had 2; the
  merged version 2 holds the additions of #45, #41 and #43 together.

# Status

Done on 2026-12-27: the eleven merges, the fixes of the merge, the references, the checks and
these reports. The branch is local (not pushed, no PR); the maintainer decides what to do with
it.
