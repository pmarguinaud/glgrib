---
title: "glgrib windows, interaction and display modes: fixes"
subtitle: "branch windows-fixes"
date: 2026-12-25
---

# Summary

This branch fixes the problems of `WINDOWS.pdf` that need no decision, with proposals WP1 to WP11.
The decisions WP12 to WP17 were then taken by the maintainer (X3 for WP12, X1 for WP16, WP13,
WP14, WP15, WP17); they are implemented in the last section, "Decisions X3, WP13, WP14, WP15,
WP17", except X1, done on fields-fixes. Two parts belong to other topics: the `Ctrl-TAB` light
rotation (animation) and the missing value of identical fields in diff mode (loading).

The two parts of W13 and W14 left out of WP9 and WP17 (shared objects deleted after the last
context, `S` after the swap, framebuffer objects for each image) are fixed in the section "Items
left: W13, W14".

`tools/check.sh` checks each fix (90 cases, all passing; `NEW_ONLY=1` runs the 27 cases of the
decisions and the 18 of the items left, `LEFT_ONLY=1` the 18 of the items left only). It starts two Xvfb screens of its own
(displays `:357` and `:358`, 1600×1000 and 2560×1080), drives the GLFW windows with `xdotool`, and
reads the state back from the `Options` chunk of `D` snapshots, as `tools/run.sh` does.

| # | Problem | Status | How |
|---|------------------------|------------------|------------------------|
| W1 | OpenGL calls without a context: crash after `T`, arrows lost after `Alt-S` and `Ctrl-L` | fixed | each callback takes the context of its window (WP1); nested guards restore the previous context |
| W2 | diff navigation sends back to the first field; hang at start | fixed | `Container::getNextCommonExt`, used by `WindowDiffSet` and `Batch` (WP2) |
| W3 | dead bindings; `Ctrl-TAB` does nothing | fixed (X3); `Ctrl-TAB` fixed in animation-fixes | a duplicate key is detected; light on `Alt`-arrows, `render.fixlandscape` removed (X3) |
| W4 | `Page Up`/`Down` rebuild the field from the command line | fixed | the current options of the field, with the new slot (WP3) |
| W5 | no common lock on the main thread; GLFW called from the shell thread | fixed | the shell lock is held for each pass but the swap; `set --render.*` applied on the main thread (WP10) |
| W6 | diff windows: size, master by address, identical fields black, only window 0 steers | fixed; black fields left for loading-fixes (L5) | height from the screen height, command-line size kept, last master wins (WP6); the window with the last input steers (WP13) |
| W7 | uncaught exceptions; GLFW errors abort | fixed | `main` catches and returns 1 (`fatal.on` included); GLFW errors printed; window creation throws (WP5) |
| W8 | offscreen review and diff with GLFW | fixed | first hidden window is `#0`; review and diff sets keep pointers (WP9); one offscreen loop for EGL and GLFW (WP14) |
| W9 | scroll: sticky keys lost, horizontal scroll zooms, direction | fixed | no sticky-key switch, modifiers from the key callback, `1.05^yoffset` (WP7); scroll up zooms in (WP15) |
| W10 | keys do not bound the view | fixed | fov ×/÷ 1.05 in [0.01, 170], distance ≥ 0.1, scale ≥ 0.01 (WP8) |
| W11 | `Ctrl-S` saves all options to the first base found | decision X1, done on fields-fixes | the help says that the key saves the palette into `~/.glGribrc/glGrib.db` (6bbdfab6); the code is on fields-fixes |
| W12 | help wrong, incomplete, dots, US names; auto-repeat | fixed | help from the key table, local key names, `glgrib --help-keys`; toggles ignore auto-repeat (WP4, WP11) |
| W13 | clone: 0 frames/s, no debug, on top of its original; scene and shared objects outlive their context | fixed | `clone` sets `t0`, calls `glSetupDebug`, opens 30 pixels away; `~Window` clears the scene in its context (WP9); shared objects deleted with the last context |
| W14 | continuous rendering, master view set at every frame, `S` after the swap | fixed | swap interval 1, render on demand (WP17); view copied when it changes (WP13); `S` reads the frame before the swap; framebuffer objects created once per size |

# Changes

## Contexts (W1, WP1)

The five GLFW callbacks of `Window.cc` (key, mouse button, scroll, cursor, resize) take the context
of their window before calling the method. The `ctx` column of the key and mouse macros is gone.
`handleMasterWindow` takes the context of each window whose view it sets.

`GLFWContext::unlock` used to make no context current. Since the lock is recursive, an inner guard
(for example `zoom` inside the scroll callback, or `framebuffer` inside `WindowOffscreen::run`) left
the outer guard without a context. The lock now keeps a stack of the contexts that were current,
and each unlock restores the previous one.

`T` followed by mouse moves with the colour bar on now exits with status 0; `Alt-S` and `Ctrl-L`
keep the arrows.

![W1: vector field over France, at start, after Alt-S, after Ctrl-L. Top: master, bottom: branch.](fig/fixes/w1-arrows.png){width=90%}

## Diff navigation (W2, WP2)

`Container::getNextCommonExt (cont1, cont2, ext, step)` returns the next (or previous) field of
file 1 that file 2 also has, skipping the others without starting again. `WindowDiffSet` and
`Batch::run` both use it. If the two files have no common field, interactive diff mode stops with
a message (batch writes no image, as before). With file 1 = orography + cloud cover and file 2 =
cloud cover, the windows open; with N I Z / N Z, `Page Up` reaches the orography.

## Field navigation (W4, WP3)

`WindowSet::updateWindows` starts from `Field::getOptions ()` of the current field and changes
the slot only. The scale set by `G`, a palette set by the shell, a wireframe or a hidden field
stay. Options set by the shell are in `seen` (options report, P4), so the database preferences do
not override them; key changes that the database also sets (a scale, for instance) are still
overridden. The review and diff sets keep building the next field from the command line, as the
report recommends.

## Thread safety (W5, WP10)

`WindowSet::run` holds the shell lock for a whole pass: master window, field navigation, event
callbacks, creation and deletion of windows. `Window::run` releases it around `glfwSwapBuffers`,
so that the shell thread runs its commands there and between passes (the swap also leaves time to
the waiting thread to take the lock). `renderFrame` no longer takes the lock itself. When `U`
starts the shell during a pass, `runShell` takes the lock at once, so that the end of the pass
releases a lock it holds. The lock order is always shell lock, then context.

`Window::setOptions`, called by the shell thread (`set --render.width ...`), stores the options; the
next `Window::run`, on the main thread, applies them. A call from the main thread (diff set) still
applies them at once. A shell `get --render.width` just after a `set` returns the old value until
the next frame.

## Diff windows (W6, WP6, part)

Each window is half the screen width and the screen height (1280×1080 on a 2560×1080 screen,
instead of 1280×1280); a `--render.width` or `--render.height` given on the command line (a value
other than the default) is kept. `Render::setMaster` numbers the windows as they become master,
and `handleMasterWindow` keeps the last one: `Ctrl-L` in window 1 makes it steer window 0.
Whether both windows should steer is WP13. The black images of identical fields come from the
missing value of the diff loader, which is fixed in loading-fixes (L5).

## Errors (W7, WP5)

`main` catches `std::exception` around the creation of the window set, the main loop and the
shell, prints the message and returns 1. This covers a wrong `--diff.path` or `--review.path`, a
window that cannot be created, and a field that fails with `--field[i].fatal.on` (status 134
before). `Batch::run` requires `review.path` like `WindowReviewSet`. The GLFW error callback prints
the error and no longer aborts; `createGFLWwindow` throws when `glfwCreateWindow` fails
(`--render.opengl.version 4.9`: message and status 1).

## Life cycle (W8, W13, WP9)

`Window ()` no longer takes an id; `create` and `clone` do, so the first hidden window
(`WindowOffscreen`) is `Window #0`. The constructor of `WindowOffscreen` still calls `create`
itself: calling `Window (opts)` would run `Window::setHints` instead of the hidden one, since
virtual calls do not reach the subclass from a base constructor. `clone` sets `t0`, calls
`glSetupDebug` and opens the new window 30 pixels right and down from its original. `~Window`
clears the scene with its context current before destroying the window. `WindowReviewSet` and
`WindowDiffSet` keep pointers to their windows, checked against the set at each pass, instead of
looking for ids 0 and 1; in diff mode, navigation goes on in the remaining window when the other
one is closed.

## Scroll (W9, WP7)

The sticky-key switch is removed: a short `Escape` after a scroll closes the window. The key
callback records the modifiers held (a modifier key pressed is added, since GLFW passes the state
before the event), and the scroll uses them, so either `Ctrl` key selects the Schmidt zoom. A
horizontal scroll (`yoffset` 0) does nothing; the factor is `1.05^yoffset` for the field of view
and `1.01^yoffset` for the stretch, so a touchpad zooms smoothly. Scroll up still widened the
field of view; decision WP15 inverted it (below).

## Bounds (W10, WP8)

`W` and `Q` multiply and divide the field of view by 1.05, within 0.01°–170°, like the scroll
wheel (constants `Window::fovFactor`, `fovMin`, `fovMax`). `=` keeps the camera distance at 0.1 at
least, `Ctrl-G` the field scale at 0.01 at least.

![W10: field of view 2°, then two Q, then two more Q. Top: master (0°, then −2° mirrored), bottom: branch (1.81°, 1.65°).](fig/fixes/w10-fov.png){width=75%}

## Key table and help (W3, W12, WP4, WP11)

The 82 macro lines of `Window::onkey` become a static table, `Window::getKeyBindings ()`, of
`{mods, key, name, repeat, description, action, fixlandscape}` (the last field went with X3), the action being a
`std::function<void (Window &)>`. Dispatch and help read the same table. A key bound twice
throws at the first use of the table (a message and status 1 through `main`).

- The 8 dead lines (`Ctrl`-arrows for the light, and for the landscape with
  `render.fixlandscape.on`) are commented out, with a reference to WP12; the light has no key until
  that decision, as before. The `Alt`-arrows of `render.fixlandscape.on` stay, with descriptions.
  Decision X3 then gave the `Alt`-arrows to the light and removed `render.fixlandscape` (below).
- `6` and `=` say "Move camera away/closer". `Ctrl-S` first said what it did then ("Save the
  options of current field as preferences (glGrib.db)"); since decision X1 (6bbdfab6) it says
  "Save the palette of current field (~/.glGribrc/glGrib.db)", the behaviour being changed on
  fields-fixes.
- Toggles, snapshots, clone, full screen and shell ignore `GLFW_REPEAT`: holding `D` writes one
  snapshot. Moves, zoom, scale and `Page Up`/`Down` still repeat.
- The help keeps the spaces, names the keys `Ctrl-Up`, `Page up`..., adds the key of the current
  layout (`glfwGetKeyName`: `W` is `z` on a French keyboard), and lists `Escape`, the three clicks
  and the two scroll actions. `Alt-H` prints it; `glgrib --help-keys` prints it without a window
  (through a new `Backend::getKeysHelp` of the glfw plugin; the plugin interface version becomes 2).
- `Ctrl-TAB` (light rotation through `setSceneOptions`) is fixed in animation-fixes (A6).

# Checks

`share/doc/windows/tools/check.sh`, run from the top of the tree after the build:

| Problem | Cases |
|--|----------|
| W1 | `T` + mouse moves with colour bar: status 0; arrows kept after `Alt-S` and `Ctrl-L` (white pixels) |
| W2 | windows open when the first field is missing; N I Z / N Z: cloud cover, then orography; batch: 2 images |
| W7 | status 1 and a message for one diff path, missing review file, review without path (EGL, GLFW), OpenGL 4.9, `fatal.on`, no common field |
| W3, W12 | `--help-keys` status 0; each key once; `Ctrl-Up` once; `6` text; Escape, mouse, scroll; no dots; `Alt-H` same help; `D` held: one snapshot |
| W4 | `G G G`, `Page Up`: scale 1.03 kept, slot 1 |
| W5 | shell script `set --render.width 400 --render.height 200` while keys and mouse moves arrive: 400×200 snapshot, status 0, `set --view.lat` applied |
| W6 | 2560×1080: windows 1280×1080 side by side; `Ctrl-L` + `Up` in window 1 moves window 0; `--render.width/height 300` kept |
| W9 | short `Escape` after a scroll closes; horizontal scroll: fov unchanged; right `Ctrl` + scroll: Schmidt zoom |
| W10 | 4 `Q` from 2°: 2/1.05⁴; `Q` held: fov in [0.01, 0.1]; `=` from 0.3: 0.1 |
| W13 | clone 30 pixels away, frames/s > 0; hidden window is `#0` |

# Rendering

All 207 tests were rendered with the branch (EGL) and compared with the render of master. No test
failed and there is no new warning. Of the 626 frames:

| Frames | Count | Tests |
|----|--|------------|
| identical | 518 | |
| within 3 % | 11 | `citylight`, `particle_stream`, `glob025verticaltke`, `joachim`: 1 to 4 pixels |
| beyond 3 % | 97 | `streammotion`, `mpihalo`, `palette_values`, `palette_values_grad`, `ptypefixed`, `citylight`, `particle_stream`, `particle_latlon` |

All but `particle_latlon` are tests known to vary from run to run on master. `particle_latlon`,
rendered again alone twice with the branch, is identical to master: the difference came from the
first render, made while `check.sh` was loading the machine. As the report expected, no test image
changes: the tests use EGL and the interactive code is not involved; the batch changes (diff
navigation, review without path) concern cases the tests do not have.

**Reference images.** None updated.

# Decisions X3, WP13, WP14, WP15, WP17

The maintainer's decisions of 2026-12-25 (`share/doc/decisions`), one commit each.

| Decision | Problem | Change | Commit |
|---|---|------------------|---|
| X3 (WP12) | W3 | camera on `Ctrl`-arrows, light on `Alt`-arrows, `render.fixlandscape` removed | 57e1d218 |
| WP15 | W9 | scroll up zooms in (**visible change**) | 1905cff9 |
| WP13 | W6, W14 | in diff mode the window with the last input steers; view copied once, when it changes | c29e6986 |
| WP14 | W8 | one offscreen loop for EGL and GLFW | 955988be |
| WP17 (a) | W14 | `glfwSwapInterval (1)` | a9449ee2 |
| WP17 (b) | W14 | render on demand: dirty flag, `glfwWaitEventsTimeout (0.1)` when nothing moves | 115fd179 |

## X3: keys of the light

`Ctrl`-arrows keep rotating the camera. The four light functions (`rotateLightNorth`...) are bound
again, to `Alt`-arrows: 5° per step, auto-repeat on, as the commented-out lines had. `Alt` was
free once the landscape keys went: the hidden option `render.fixlandscape.on`, its four `KEYFIX`
bindings (and the macro), the `fixlandscape` field of `KeyBinding` and `Window::fixLandscape` are
removed. The landscape position is still set by `--landscape.lonlat.position.*`, on the command
line or with the shell `set`. `--render.fixlandscape.on` is now an unknown option. The key help
and `glgrib --help-keys` list `Alt-Up` "Move light northward" ... and no landscape key. The light
can still be put above a point with `Ctrl`+click.

## WP15: scroll direction (visible change)

**Scroll up now zooms in** (narrower field of view), as in QGIS and web maps; scroll down zooms
out. The factor is unchanged (`1.05^-yoffset`). `Ctrl`+scroll (Schmidt zoom) follows: a larger
stretch shrinks the area at the view centre (checked by rendering stretch 1 and 2), so the
stretch is now multiplied by `1.01^-yoffset`. The help says "Zoom (scroll up : zoom in, narrower
field of view)" and "Schmidt zoom (view.zoom) at the view center (scroll up : zoom in)". Users
used to the old direction will notice: this belongs in the change log.

## WP13: which diff window steers

`Scene` keeps a view version, a number taken from a global counter each time the view changes:
`setViewOptions` (keys, mouse, shell `set --view`, `goto`), `centerOnCurrentField`, and
`updateView` when the earth rotation, the travelling or `lon_at_hour` actually move the view.
The projection keys (`Ctrl-P`, `Shift-P`), which changed the `View` directly, now go through
`setViewOptions`, and so does the shell `goto` (which also rebuilds what depends on the view).

`WindowDiffSet::handleMasterWindow` takes the window whose view version is the highest and above
the last copy, and copies its view to the other window, once; the copy itself raises the
version of the target, so the set then records the highest version as copied, and nothing goes
back. Three `Up` in window 1 move window 0, then `Up` in window 0 moves window 1, then `Right` in
window 1 moves window 0. `Ctrl-L` plays no part in diff mode any more (`WindowDiffSet` no longer
makes window 0 master). The generic master window (`Ctrl-L`, for clones) is copied when its view
changes or when it becomes master, no longer at every pass: the per-frame `setViewOptions` of W14
(and the `reSize` of arrows, ticks and map scale it caused) is gone.

## WP14: offscreen review and diff with GLFW

The review, diff and frames loops of `Batch::run` move to `Render::renderOffscreen`, in the core
library; `Batch::run` and `WindowOffscreen::run` both call it (the caller holds the context).
`WindowSet::create` builds the interactive review and diff sets only when `render.offscreen.on`
is off, so an offscreen GLFW run is a plain set with one hidden window, as with EGL. The review
of `arpege.123.fa` now writes 29 images with GLFW (2 before), and the diff of
`ICMSHFCST+0001/0002` 13, the same fields as EGL in the same order. The pixels differ by the
renderer only (Mesa llvmpipe in Xvfb for GLFW, the GPU for EGL): a plain field differs by the
same amount.

## WP17: swap interval and render on demand

**(a)** `createGFLWwindow` calls `glfwSwapInterval (1)` once the context is current: at most one
frame per screen refresh. Xvfb ignores the interval (a 50×50 window still draws 7000 frames/s), so
the check intercepts the call (`LD_PRELOAD`).

**(b)** Each `Render` has a dirty flag (initially set) and `needsFrame () = dirty ||
scene.isAnimated ()`. `Window::run` draws and swaps only when `needsFrame ()`, clearing the flag
before drawing; it always polls the events. After a pass, if no window needs a frame,
`WindowSet::run` releases the shell lock and waits in `glfwWaitEventsTimeout (0.1)`. During that
wait the GLFW callbacks take the shell lock themselves (`EventGuard`), so that the W5 rule (window
code under the shell lock) still holds while the shell thread may run its commands; after each
command, the shell wakes the main thread with `glfwPostEmptyEvent`. The lock order stays shell
lock, then context.

`Scene::isAnimated` is true with:

- earth rotation, light rotation, travelling, interpolation (`scene.rotate_earth.on`,
  `scene.light.rotate.on`, `scene.travelling.on`, `scene.interpolation.on`);
- a visible `PARTICLE` field, a visible `STREAM` field with `stream.motion.on`, a visible scalar
  field with `scalar.mask.on` (the mask uncovers the field frame after frame);
- geopoints with `time.on`.

 Travelling and interpolation
count as animations for as long as they are on, even after their last frame (simple and safe;
they could stop drawing at their end).

Setters of the dirty flag:

| Setter | Where |
|-----|-----|
| key callback (all keys, modifiers included) | `keyCallback`, `Window.cc` |
| mouse button callback (click: centre, light, triangle) | `mouseButtonCallback` |
| scroll callback (zoom, Schmidt zoom) | `scrollCallback` |
| cursor callback (`T`: position and value in the title and the message) | `cursorPositionCallback` |
| resize (framebuffer size callback; full screen, shell `set --render.width`) | `reSizeCallback` |
| exposure, restore after iconify (new refresh callback) | `refreshCallback` |
| options stored by the shell thread, applied on the main thread | `Window::run` |
| every shell command, for all windows (`set`, `goto`, `window`, `clone`, `close`, `snapshot`...) | `Shell::execute` |
| field navigation (`Page Up`/`Down`) | `WindowSet::updateWindows`, `WindowReviewSet::updateWindows`, `WindowDiffSet::updateWindows` (both windows) |
| view copied to another window | `WindowSet::copyView` (master and diff sets) |
| `clear` (shell) | `WindowSet::runShell` |
| new window, clone | initial value of the flag |

The key actions (toggles, field selection, scale, projection, light, wireframe, palette save,
shell start...) all come through the key callback, and the mouse actions through the mouse
callbacks, so no action needs a flag of its own. Nothing changes a scene without one of these
(fields are loaded on the main thread or by the shell). A missed setter would leave the old image
on the screen until the next event: the timeout of 0.1 s only bounds the wait, it does not draw.

`--render.statistics.on` now also prints the number of frames (`Window #0 rendered 0.57
frames/sec (3 frames)`). An idle 300×300 window draws 3 frames in 5 s and uses no CPU time (it
used about 4 cores with llvmpipe before, W14); an earth rotation draws 118 frames in 5 s.

Offscreen rendering is unaffected: `Batch` and `WindowOffscreen` have their own `run`, which
calls `renderOffscreen` and closes, and the wait is skipped when the set is empty.

## Checks of the decisions

| Decision | Cases |
|--|----------|
| X3 | `--help-keys`: 4 `Alt`-arrows "Move light", 4 `Ctrl`-arrows "Rotate camera", no landscape key; `--render.fixlandscape.on` unknown; `Alt-Up Alt-Up Alt-Left` then `D`: light at 10° N 5° W, view unchanged; `Ctrl-Up`: pitch 1, light unchanged |
| WP15 | scroll up: fov 20/1.05; scroll down twice: 20×1.05; help says "scroll up : zoom in" twice |
| WP13 | diff on 2560×1080: 3 `Up` in window 1, window 0 at 15° N; `Up` in window 0, window 1 at 20° N; `Right` in window 1, window 0 at 5° E; idle diff windows draw few frames |
| WP14 | GLFW and EGL offscreen review (29) and diff (13): same number of images, same field in each |
| WP17 | `glfwSwapInterval (1)` called; idle window: at most 10 frames in 5 s, no CPU time over 2 s; redrawn after a key, a shell command (`set --view.lat`) and a resize (400×200, globe in the middle); more frames than idle with earth rotation, light rotation and stream motion |

The check "N I Z / N Z, Page Up : orography", seen failing once by timing, now waits for each
snapshot file before the next key instead of sleeping a fixed time.

All 72 cases pass.

## Rendering of the decisions

All 207 tests rendered again with the branch (EGL), compared with the render of master
(`merge-render/options-fixes`): no test failed, no warning. Of the 625 frames, 538 are identical,
10 differ by 1 to 22 pixels (within 3 %), and 77 differ beyond 3 %, all in tests known to vary from
run to run (`streammotion`, `citylight`, `particle_stream`, `mpihalo`, `palette_values`,
`palette_values_grad`, `ptypefixed`) except `glob025verticaltke`, `joachim` and
`verticaltkelevel`, which differ by one pixel each. No image changes, as expected: the tests are
offscreen EGL runs, whose loop (`renderOffscreen`) is the old `Batch::run` moved, and the other
decisions concern the interactive windows. **Reference images**: none updated.

## What to test by hand

On a real display (the checks run in Xvfb, which has no vertical sync and a software renderer):

- **Rotation**: arrows, `Ctrl`-arrows (camera), `Shift`-arrows (roll), click to centre; the
  window follows at once, without delay or extra frames.
- **Zoom**: `W`/`Q`, `6`/`=`; **scroll up zooms in**, scroll down zooms out; `Ctrl`+scroll
  (Schmidt zoom) in the same direction; a touchpad.
- **Light**: `L`, then `Alt`-arrows move it, `Ctrl`+click puts it above a point. Check that the
  desktop does not take `Alt`-arrows (some window managers do).
- **Animations**: `TAB` (earth rotation), `--scene.light.rotate.on`, travelling, interpolation,
  particles, stream motion: smooth, at the screen rate (swap interval 1); stopping `TAB` stops
  the drawing (CPU and GPU idle, e.g. with `top` or `nvidia-smi`/`intel_gpu_top`).
- **Idle**: a still window uses no CPU; covering and uncovering it, iconifying and restoring it
  redraw it.
- **Shell**: `U`, then `set --view.lat 30`, `set --field[0].palette.name ...`, `goto max`,
  `snapshot`, `clone`, `close`: each shows at once in the idle window.
- **Resize**: drag the border, `Ctrl-F` (full screen), shell `set --render.width 500`.
- **Diff mode**: move in either window, the other follows; `Page Up`/`Down` in either window
  changes both; close one, the other goes on.
- **Cursor**: `T`, then move the mouse: the title and the message follow.

# Items left: W13, W14

The parts of W13 and W14 that WP9 and WP17 did not cover, fixed without decision.

| Problem | Change | Commit |
|---|------------------|---|
| W13 | shared objects (programs, fonts, geometries, index buffers) deleted with the last context, while it is current | 1893b441 |
| W14 | `S` reads the frame just drawn, before the swap; framebuffer objects of `framebuffer` created once per size | ca067eac |

## Shared objects and the last context (W13)

`glStop` deleted the index buffers and cleared the program, font and geometry caches after the
window set was deleted, that is after the last GLFW window and its context were gone. An
`LD_PRELOAD` library, `tools/glnoctx.cc`, flags the OpenGL calls made with no current context (GLX
or EGL) and counts the objects created and deleted. Before the fix, closing a window showing a
field, the coasts, the grid and a colour bar made 8 calls without a context (`glDeleteProgram` 5,
`glDeleteBuffers` 2, `glDeleteTextures` 1), and a field error with `--field[0].fatal.on` 2 more
(the scene of the half-built window, freed after its context guard had ended).

- `glContextCreated` and `glContextDestroyed` (`OpenGL.cc`) count the contexts; `Window` and
  `Batch` call them when their context is created and, with the context current, before it is
  destroyed. All windows (and EGL renders) share one group of contexts, so the shared objects are
  deleted when the last context goes, after the last scene. `glStop` only stops the backend.
- The caches (`indexBuffers`, the geometry, font and program caches) are allocated once and never
  destroyed at exit, where no context is current; after an error, `glgrib.cc` leaves the window
  set (the shell thread may still use it), and its objects, shared or not, go with the process.
- A window, hidden window or `Batch` whose scene setup throws frees its scene in its own context
  (`Window::destroy`, `Batch::destroy`) before the exception goes on.
- `~Batch` makes its context current before clearing its scene (it used whichever was current),
  then releases it before `eglDestroyContext`: a current EGL context outlives its destruction.
- The shell `clear` runs in the context of its window (`WindowSet::runShell`).

A shell script that closes the windows after a clone, and closing a clone before its original,
make no call without a context; the original still draws after its clone is gone. A new window
opened after the last one is closed (`ShellInterpreter`) starts with empty caches, instead of
reusing names of a dead group of contexts.

## Snapshots (W14)

`S` read the window with `glReadPixels` from the key callback, that is after `glfwSwapBuffers`,
when the content of the back buffer is undefined (Mesa keeps it). The key now sets a request and
the dirty flag (`Window::requestSnapshot`); `Window::run` draws the frame, reads it from the back
buffer, then swaps. With render on demand (WP17), the frame is drawn for the snapshot even when
nothing moves. The help text is unchanged.

`Render::framebuffer` (`D`, shell `snapshot`, offscreen renders and tests) created and deleted
two framebuffers, two textures and a renderbuffer for each image (one of each without
antialiasing). They are now members of `Render`, created on first use and again only when the
width, the height or the antialiasing change, and deleted by `Render::clear` (in the context of
the render, when it is destroyed or on the shell `clear`). The OpenGL calls of an image are the
same as before, the creations aside, so the images do not change. 10 `D` in a window create 2
framebuffers (20 before); a 50-frame EGL render without antialiasing creates 1 (50 before).

`S` equals `D` and the offscreen render of the same view (GLFW, hidden window) when antialiasing
is off, except for 11 of 120000 pixels of coasts and grid: the depth buffer of the window has 24
bits, the one of `framebuffer` 32 bits (float). With antialiasing (the default), `S` differs more
in Xvfb, whose windows have no multisampling, while `framebuffer` has its own multisampled buffer:
this is a property of the display, not of the reading.

## Checks of the items left

| Problem | Cases |
|--|----------|
| W13 | no call without a context, programs and buffers all deleted: window closed by `Escape`; clone closed then original (which still draws with `D`); shell script `snapshot`, `clone`, `clear`; field error in a window, a hidden window (status 1) and EGL; EGL render of 3 frames |
| W14 | `S` = `D` = GLFW offscreen render (antialiasing off, within the 11 pixels of depth precision); `S` after `Up` shows the new view; one `glReadPixels` per snapshot; 10 `D`: 2 framebuffers, 1 renderbuffer; EGL, 50 frames: 1 framebuffer; shell `snapshot`, resize, `snapshot`: images 400×300 and 200×100, 2 framebuffers |

`LEFT_ONLY=1 tools/check.sh` runs these 18 cases. All 90 cases of `check.sh` pass. In a first
run, the W5 case "`set --view.lat` after keys" found 45 instead of 30: the `Up` keys sent by
`xdotool` reached the window after the shell `set`, a timing of the check; it passed in the run
after.

## Rendering of the items left

All 207 tests rendered again (EGL, `merge-render/windows-left`), compared with the render of the
decisions (`merge-render/windows-decisions`): no test failed, no warning. Of the 625 frames, 543
are identical, 12 differ within 3 %, and 70 beyond 3 %, in tests known to vary from run to run
(`streammotion`, `mpihalo`, `citylight`, `particle_stream`, `ptypefixed`, `palette_values`,
`palette_values_grad`) and in `precipeurope`, `precipfixed`, `glob025verticaltke` and `joachim`
(1 to 4 pixels), which, rendered again alone, are identical to the baseline. No image changes.
**Reference images**: none updated.

# What is left

- Decisions: none; X1 (`Ctrl-S`, WP16) is implemented on fields-fixes.
- Other topics: `Ctrl-TAB` (animation-fixes, A6); black images of identical fields in diff mode
  (loading-fixes, L5).
- The interactive changes need a test by hand on a real display (list in "What to test by hand",
  plus `S`, which now draws a frame before reading it).
