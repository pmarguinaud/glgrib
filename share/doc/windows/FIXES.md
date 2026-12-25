---
title: "glgrib windows, interaction and display modes: fixes"
subtitle: "branch windows-fixes"
date: 2026-12-25
---

# Summary

This branch fixes the problems of `WINDOWS.pdf` that need no decision, with proposals WP1 to WP11.
The decisions WP12 to WP17 are left for the maintainer, and the parts of W3, W6, W8, W9 and W14
that depend on them are left as they were. Two parts belong to other topics: the `Ctrl-TAB` light
rotation (animation) and the missing value of identical fields in diff mode (loading).

`tools/check.sh` checks each fix (45 cases, all passing). It starts two Xvfb screens of its own
(displays `:357` and `:358`, 1600×1000 and 2560×1080), drives the GLFW windows with `xdotool`, and
reads the state back from the `Options` chunk of `D` snapshots, as `tools/run.sh` does.

| # | Problem | Status | How |
|---|------------------------|------------------|------------------------|
| W1 | OpenGL calls without a context: crash after `T`, arrows lost after `Alt-S` and `Ctrl-L` | fixed | each callback takes the context of its window (WP1); nested guards restore the previous context |
| W2 | diff navigation sends back to the first field; hang at start | fixed | `Container::getNextCommonExt`, used by `WindowDiffSet` and `Batch` (WP2) |
| W3 | dead bindings; `Ctrl-TAB` does nothing | help fixed; key choice left (WP12); `Ctrl-TAB` fixed in animation-fixes | the dead lines are commented out and a duplicate key is detected; the light keys wait for WP12 |
| W4 | `Page Up`/`Down` rebuild the field from the command line | fixed | the current options of the field, with the new slot (WP3) |
| W5 | no common lock on the main thread; GLFW called from the shell thread | fixed | the shell lock is held for each pass but the swap; `set --render.*` applied on the main thread (WP10) |
| W6 | diff windows: size, master by address, identical fields black, only window 0 steers | size and master fixed; black fields left for loading-fixes (L5); steering left (WP13) | height from the screen height, command-line size kept, last master wins (WP6) |
| W7 | uncaught exceptions; GLFW errors abort | fixed | `main` catches and returns 1 (`fatal.on` included); GLFW errors printed; window creation throws (WP5) |
| W8 | offscreen review and diff with GLFW | ids and window pointers fixed; the rest left (WP14) | first hidden window is `#0`; review and diff sets keep pointers (WP9) |
| W9 | scroll: sticky keys lost, horizontal scroll zooms, direction | fixed but the direction (WP15) | no sticky-key switch, modifiers from the key callback, `1.05^yoffset` (WP7) |
| W10 | keys do not bound the view | fixed | fov ×/÷ 1.05 in [0.01, 170], distance ≥ 0.1, scale ≥ 0.01 (WP8) |
| W11 | `Ctrl-S` saves all options to the first base found | left (WP16) | only the help says what the key does today |
| W12 | help wrong, incomplete, dots, US names; auto-repeat | fixed | help from the key table, local key names, `glgrib --help-keys`; toggles ignore auto-repeat (WP4, WP11) |
| W13 | clone: 0 frames/s, no debug, on top of its original; scene outlives its context | fixed | `clone` sets `t0`, calls `glSetupDebug`, opens 30 pixels away; `~Window` clears the scene in its context (WP9) |
| W14 | continuous rendering, master view set at every frame, `S` after the swap | left (WP17, WP13) | |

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
and `1.01^yoffset` for the stretch, so a touchpad zooms smoothly. Scroll up still widens the
field of view (WP15).

## Bounds (W10, WP8)

`W` and `Q` multiply and divide the field of view by 1.05, within 0.01°–170°, like the scroll
wheel (constants `Window::fovFactor`, `fovMin`, `fovMax`). `=` keeps the camera distance at 0.1 at
least, `Ctrl-G` the field scale at 0.01 at least.

![W10: field of view 2°, then two Q, then two more Q. Top: master (0°, then −2° mirrored), bottom: branch (1.81°, 1.65°).](fig/fixes/w10-fov.png){width=75%}

## Key table and help (W3, W12, WP4, WP11)

The 82 macro lines of `Window::onkey` become a static table, `Window::getKeyBindings ()`, of
`{mods, key, name, repeat, description, action, fixlandscape}`, the action being a
`std::function<void (Window &)>`. Dispatch and help read the same table. A key bound twice
throws at the first use of the table (a message and status 1 through `main`).

- The 8 dead lines (`Ctrl`-arrows for the light, and for the landscape with
  `render.fixlandscape.on`) are commented out, with a reference to WP12; the light has no key until
  that decision, as before. The `Alt`-arrows of `render.fixlandscape.on` stay, with descriptions.
- `6` and `=` say "Move camera away/closer". `Ctrl-S` says what it does today: "Save the options of
  current field as preferences (glGrib.db)" (what it should do is WP16).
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

# What is left

- Decisions: WP12 (`Ctrl`-arrows: camera, light or landscape), WP13 (which diff window steers),
  WP14 (offscreen review and diff with GLFW render the first field only), WP15 (scroll
  direction), WP16 (`Ctrl-S`), WP17 (render on demand, `glfwSwapInterval`).
- Other topics: `Ctrl-TAB` (animation-fixes, A6); black images of identical fields in diff mode
  (loading-fixes, L5).
- Not done: `glStop` still deletes shared buffers after the last context is gone (W13, not in
  WP9); `S` still reads the back buffer after the swap and `framebuffer` still creates its objects
  for each image (W14, with WP17).
