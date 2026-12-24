---
title: "glgrib windows, interaction and display modes: technical documentation and proposals"
subtitle: "master (18049ab8)"
date: 2026-12-24
---

# Summary

glgrib draws into one or more *renders*. `glGrib::Render` (`Render.h`, `Render.cc`, 415 lines)
holds a `Scene`, the render options and the snapshot code. It has two implementations, loaded as
backend plugins: `Window` (GLFW, `Window.h`, `Window.cc`, 1,188 lines) for interactive windows, with
its subclass `WindowOffscreen` for a hidden window, and `Batch` (EGL, 257 lines) for offscreen
rendering. A `WindowSet` (a `std::set<Render*>`) runs the main loop. Two subclasses add the
interactive modes: `WindowReviewSet` (`--review`, go through the fields of an FA file) and
`WindowDiffSet` (`--diff`, compare two files in two windows). The window reacts to 82 key bindings
written as one macro per key, to three mouse clicks and to the scroll wheel.

The structure is simple, and the offscreen path used by the 207 tests is sound. The interactive
side has aged:

- 63 of the 82 key bindings, the cursor callback and the master window run without an OpenGL
  context: one of them crashes glgrib, two others break the vector arrows;
- diff mode hangs at start when the first field of the first file is missing from the second;
- some keys do nothing, and the help does not say what most of them really do;
- the main loop, the event callbacks and the shell thread share the scenes without a common lock.

Part 1 documents the code. Part 2 lists the problems. Each one was reproduced on master by
`tools/run.sh` (output in `tools/run.out`), unless marked *read from code*. There is no screen
here, so the GLFW cases run in a virtual X server (Xvfb, Mesa llvmpipe) and are driven by
`xdotool`. Part 3 proposes fixes.

| # | Problem | Severity | Effort | Decision |
|---|---------------------------------|------|------|-----|
| W1 | OpenGL calls without a current context: `T` then a mouse move with the colour bar on gives a segmentation fault; `Alt-S` and `Ctrl-L` erase the vector arrows | high | small | no |
| W2 | Diff navigation: a field missing from the second file sends back to the first field; glgrib hangs at start if the first field is missing, later fields cannot be reached | high | small | no |
| W3 | Dead bindings: `Ctrl`-arrows are bound three times, so the light keys and `fixlandscape` keys are never reached; `Ctrl-TAB` (light rotation) does nothing | medium | small | yes |
| W4 | `Page Up`/`Page Down` rebuild the field from the command-line options: changes made with keys or the shell are lost | medium | small | no |
| W5 | Event callbacks, master window, field navigation and window creation and deletion run without the shell lock; the shell thread calls GLFW functions reserved to the main thread (*read from code*) | medium | medium | no |
| W6 | Diff mode windows: height computed from the screen width, render size ignored, the second window cannot be moved, identical fields drawn black, master chosen by memory address | medium | small | yes |
| W7 | Errors abort: uncaught exceptions for a wrong `--diff.path` or `--review.path`; any GLFW error calls `abort` | medium | small | no |
| W8 | Offscreen review and diff: the hidden GLFW window renders the first field only (2 images instead of 29); windows found by fixed ids 0 and 1; the loops are written twice | medium | medium | yes |
| W9 | Scroll: after one scroll, a short `Escape` is missed (sticky keys left off); a horizontal scroll zooms; scroll up zooms out | low | small | yes |
| W10 | Keys do not bound the view: field of view 0 gives a black window, a negative one a mirrored image | low | small | no |
| W11 | `Ctrl-S` "Save current palette" saves all field options (scale included) to the first `glGrib.db` found; errors are ignored and nothing is printed | low | small | yes |
| W12 | Help (`Alt-H`): wrong or duplicate descriptions, `Escape`, mouse and scroll missing, US key names | low | small | no |
| W13 | Window life cycle: a clone reports 0 frames/s, has no debug output and opens on top of its original; the scene outlives its context; a hidden window gets id 1 | low | small | no |
| W14 | Main loop: renders without pause (about 4 cores busy for a still image), the master view is set again at every frame, `S` reads the back buffer after the swap | low | medium | yes |

# Part 1: how windows work

## 1.1 Classes

| Class | Files | Role |
|---|---|---|
| `Render` | `Render.h/.cc` | abstract: `Scene scene`, `OptionsRender opts`, flags (`closed`, `cloned`, `cleared`, `master`, `next`, `prev`, `start_shell`), `id_`, `snapshot`, `framebuffer`, `reSize` |
| `Window` | `Window.h/.cc` (plugin `glfw.so`) | a GLFW window: keys, mouse, picking, full screen, clone |
| `WindowOffscreen` | `WindowOffscreen.h/.cc` (plugin `glfw.so`) | hidden GLFW window; `run` renders `offscreen.frames` images and closes |
| `Batch` | `Batch.h/.cc` (plugin `egl.so`) | surfaceless EGL context; `run` renders the frames, or every field in review and diff modes |
| `WindowSet` | `WindowSet.h/.cc` | `std::set<Render*>`; main loop, master window, field navigation, clone and close |
| `WindowReviewSet` | `WindowReviewSet.h/.cc` | one window; `Page Up`/`Down` load the next or previous field of an FA or GRIB file |
| `WindowDiffSet` | `WindowDiffSet.h/.cc` | two windows: the difference, and the field of the second file |
| `BackendGLFW`, `BackendEGL` | `Backend*.cc` | `createRender`: `Window`, `WindowOffscreen` or `Batch`; `isInteractive` |

## 1.2 Start-up

`main` (`glGrib.cc`, 67 lines) parses the options, starts the backend (`glStart`), builds the window
set, starts the shell if asked, runs the loop, waits for the shell and stops:

```
opts.parse ; glStart (opts.render)          // backend: glfw, egl, or auto
wset = WindowSet::create (opts)              // creates the first render(s)
if shell.on : shell.start (wset) ; if not synchronous : wset->run (&shell)
else        : wset->run ()
shell.wait () ; delete wset ; glStop ()
```

`render.backend auto` chooses GLFW when there is a display and no `offscreen.on`, else EGL
(`No display, using EGL` on stderr). `WindowSet::create` then chooses the set:

| Backend | `--diff` | `--review` | otherwise |
|---|---|---|---|
| GLFW (`isInteractive`), window or hidden | `WindowDiffSet` | `WindowReviewSet` | `WindowSet` |
| EGL | `WindowSet`; `Batch::run` loops on the common fields | `WindowSet`; `Batch::run` loops on the fields | `WindowSet` |

Two shortcuts of `Options::parse` lead here: `glgrib FILE` opens a whole FA file in review mode
(with title, colour bar, grid and coasts), and `glgrib --diff F1 F2` starts diff mode. Without a
display both run in batch: `glgrib arpege.123.fa` silently writes 29 `snapshot_%N.png` files in the
current directory.

## 1.3 The main loop

`WindowSet::run` loops while the set is not empty:

| Step | Code | What it does |
|---|---|---|
| 1 | `handleMasterWindow` | the first master window found (set order) keeps the flag; its `OptionsView` is copied to every window, itself included |
| 2 | `updateWindows` | `Page Up`/`Down` (flags `next`, `prev`): the slot of the current field ±1, rebuilt with `setFieldOptions`; overridden in review and diff sets |
| 3 | `runShell` | for each render: start the shell if `U` was pressed; `w->run (shell)`; delete it if closed, clone it if `cloned` (then `break`), clear it if `cleared` |

`Window::run` renders one frame (`renderFrame`: shell lock, context, `scene.update`,
`scene.render`, `glfwSwapBuffers`) and then calls `glfwPollEvents`, which runs the callbacks. A
pressed `Escape`, a close request, or a closed shell closes the window. `Batch::run` and
`WindowOffscreen::run` render everything at once and close, so the loop ends after one pass. When
the shell is synchronous (EGL), `main` does not call `run` at all: the shell commands render.

## 1.4 Contexts and locks

| Lock | Taken by | Notes |
|---|---|---|
| `GLFWContext` (one `std::recursive_mutex` for all windows) | `Window::getContext`: lock, then `glfwMakeContextCurrent (window)`; the guard releases with `glfwMakeContextCurrent (nullptr)` | so no context is current between two guards, in particular during `glfwPollEvents` |
| `Batch::getContext` | `eglMakeCurrent` only, no lock | the EGL shell is synchronous |
| Shell mutex (`ShellRegular::lock`) | the shell thread around each command; `renderFrame` around one frame | not taken by callbacks, `handleMasterWindow`, `updateWindows`, `runShell` |

The key macro has a last argument `ctx`: 1 takes the window context around the action, 0 does
not. The mouse macro has the same argument. `zoom` and `zoomSchmidt` take the context themselves;
the cursor callback does not.

## 1.5 Keys

`Window::onkey` expands `glGribWindowIfKey (mods, key, description, action, ctx)` once per binding.
In help mode the macro prints the line, otherwise it compares `key` and `mods` exactly and returns
after the first match. Keys act on `GLFW_PRESS` and `GLFW_REPEAT`. `Escape` is not in the table:
`Window::run` tests it with `glfwGetKey`. `tools/keys.pl` extracts the table (82 bindings). Grouped:

| Keys | Help text | What the code does | Context |
|---|---|---|---|
| `Up` `Down` `Left` `Right` | Move north/south/west/east | `View::move`: 5° (globe) or 10% of the height (plane projections) | yes |
| `Ctrl`-arrows | Rotate camera up/down/left/right | pitch, yaw ±1° | yes |
| `Ctrl`-arrows (again) | Move light north/south/west/east | never reached (W3) | no |
| `Shift-Left` `Shift-Right` | Roll camera | roll ±1° | yes |
| `W` `Q` | Increase / decrease field of view | fov ±1° | yes |
| `6` `=` | Increase / decrease size of current field | **camera distance** ±0.1 | yes |
| `G` `Ctrl-G` | Increase / decrease size of current field | field scale ±0.01 | no |
| `Space` | Reset view | default `OptionsView`, projection and transformation kept | yes |
| `Ctrl-P` `Shift-P` | Try next projection / transformation | XYZ, POLAR_NORTH, POLAR_SOUTH, MERCATOR, LATLON; perspective/orthographic | no |
| `P` | Make earth flat / show orography | landscape `flat.on` | yes |
| `Y` | Display landscape or current field as wireframe | field: wireframe, points, normal in turn | no |
| `L` | Turn on/off the light | `scene.light.on` | no |
| `TAB` `Ctrl-TAB` | Enable/disable earth / light rotation | `rotate_earth.on`; light: no effect (W3) | no |
| `F1`…`F10`, `Shift-F1`…`F10` | Select field / geopoints #n | current rank (the other kind set to −1) | no |
| `Ctrl-F1`…`F10` | Show only field #n | hide all, select, show | no |
| `H` `Ctrl-H` | Show/hide selected field; show all fields | | no |
| `V` `Ctrl-V` | Hide/show vector arrows / norm | vector fields only | no |
| `Alt-S` | Resample current field | `FieldVector::reSample` (new GL buffers) | no |
| `Page Up` `Page Down` | One field forward / backward | flags read by the window set | no |
| `T` | Hide/show location & field value at cursor position | installs the cursor callback (1.6) | yes |
| `S` `D` | Write a snapshot; use a framebuffer and generate a snapshot | `snapshot ()` reads the window; `framebuffer ()` renders again into an FBO (1.7) | yes |
| `Ctrl-S` | Save current palette | `Field::saveOptions` (W11) | no |
| `Ctrl-C` `Ctrl-L` | Clone current window; make current window master | flags `cloned`, `master` (toggle) | no |
| `Ctrl-F` | Toggle full screen mode | window resized to the primary monitor, moved to 0,0 | no |
| `U` `Alt-H` | Start shell; show help | flag `start_shell`; help on stdout | no |
| `Escape` | (not in the help) | closes the window | |

The key names are GLFW's, named after the US layout: they are physical positions. On a French
keyboard `W` and `Q` are the keys labelled Z and A, and `6` and `=` the keys `-` and `=`.

Mouse (`Window::onclick`, on press): left button centres the view on the point and moves the cursor
there (context: yes); `Ctrl`+left puts the light above the point (yes); `Alt`+left prints the
triangle and its vertices under the cursor on stdout (no). Scroll (`Window::scroll`): the field of
view is multiplied by 1.05 (scroll up) or divided by 1.05, within 0.01°–170°; with the left `Ctrl`
held, the Schmidt stretch of `view.zoom` is multiplied by 1.01 or 0.99, centred on the view.

## 1.6 Cursor position and picking

With `T`, `displayCursorPosition` runs at each cursor move. `getLatLonFromCursor` turns the cursor
position (y flipped with `render.height`) into a latitude and longitude. For the current field,
`getNearestPoint` and `getValue` give a line `lat lon index value...`; for the current geopoints,
`GeoPoints::pickAt` gives the report of the observation under the cursor. The text becomes the
window title and, through `Scene::setMessage`, the message drawn under the colour bar (only when the
colour bar is on). Off the globe, the title comes back.

## 1.7 Snapshots

| Way | Code | Image |
|---|---|---|
| `S` | `Render::snapshot ()` | `glReadPixels` of the current read buffer (the window) |
| `D`, shell `snapshot` | `Render::framebuffer ()` | the scene rendered again into a framebuffer (multisampled when `antialiasing.on`, the default), then `snapshot` |
| Offscreen | `Batch::run`, `WindowOffscreen::run` | `framebuffer (offscreen.format)` for each frame or field |

The name comes from a format (`snapshot_%N.png` by default, `render.offscreen.format` offscreen):
`%D` is the date, `%F` the field name, `%N` a 4-digit counter, increased until the file does not
exist. The PNG holds, in a text chunk `Options`, the options of the scene that differ from the
defaults (`tools/pngopts.pl` prints them). `tools/run.sh` uses this to read back the state of a
window after keys: the view, the field scale, the slot, the file shown.

## 1.8 Several windows

- **Clone** (`Ctrl-C`, shell `clone`): `runShell` calls `clone`. `Window::clone` creates a GLFW window
  sharing the context of the original, copies the render options and the scene
  (`Scene::operator=` clones the fields and rebuilds the vertex arrays). `Batch::clone` creates a
  shared EGL context.
- **Close**: `Escape` or the close button (GLFW), `shouldClose` from the shell; the render is deleted
  by `runShell`. The program ends when the set is empty.
- **Master** (`Ctrl-L`): toggles the flag. At each pass, the view of the first master in the set is
  copied to all windows.
- **Identity**: `Window` ids come from a global counter of `Window.cc`, `Batch` ids from another one.
  The shell selects windows by id (`window N`); review and diff sets use ids 0 and 1.

## 1.9 Review and diff modes

| | Interactive (GLFW) | Batch (EGL) |
|---|---|---|
| Review | `WindowReviewSet`: field[0] = `review.path%ext`; `Page Up`/`Down` load the next/previous `ext` of the container, from the command-line options of field[0] | `Batch::run`: one image per field |
| Diff | `WindowDiffSet`: window 0 shows `path1%ext − path2%ext` (`field.diff.on`, palette `cold_hot`, no preferences), window 1 the field of file 2; window 0 is master; windows side by side, each half the screen width | `Batch::run`: one image of the difference per common field |

The `ext` of an FA file is the field name; that of a GRIB file is a list of keys (`discipline`,
`parameterCategory`, `parameterNumber`, `level`...). In diff mode the loader computes `v1 − v2` and a
range symmetric around 0.

## 1.10 Options

| Option | Default | Used by |
|---|---|---|
| `render.width`, `height`, `position.x/y`, `title` | 800, 800, −1, "" | window creation; shell `set` (`Window::setOptions`) |
| `render.fullscreen.on`, `.x.on`, `.y.on` | off | window size from the primary monitor |
| `render.antialiasing.on`, `samples` | on, 4 | GLFW hint, multisampled framebuffer |
| `render.offscreen.on`, `frames`, `format` | off, 1, `snapshot_%N.png` | `WindowOffscreen`, `Batch`, backend `auto` |
| `render.statistics.on` | off | frames per second printed when a window closes |
| `render.opengl.version`, `debug.on`, `info.on` | 4.3, off, off | context creation |
| `render.fixlandscape.on` (hidden) | off | `Ctrl`/`Alt`-arrows move the landscape (dead, W3) |
| `render.backend`, `egl.*` | auto | backend choice |
| `review.on`, `review.path`; `diff.on`, `diff.path` | off | modes of 1.9 |

# Part 2: problems

`tools/run.sh`, run from the top of the tree, starts two Xvfb screens (1600×1000 and 2560×1080),
runs glgrib with the GLFW backend in them, types keys with `xdotool`, reads back the state through
`D` snapshots, and runs the batch cases with EGL. `tools/keys.pl` lists the bindings.

## W1: OpenGL calls without a current context

No context is current during `glfwPollEvents` (1.4). The callbacks that need OpenGL must take
it, and three do not:

- **Cursor callback.** With `T`, every cursor move calls `displayCursorPosition`, which calls
  `Scene::setMessage`, which maps the vertex buffers of the message string. Without a context the
  mapping returns a null pointer. With the colour bar on, the first mouse move after `T` gives a
  **segmentation fault** (exit status 139; gdb: `String::do_update` ← `Window::displayCursorPosition`
  ← `libglfw`). Without the colour bar the message is not drawn, so nothing crashes.
- **`Alt-S`** (resample, `ctx` 0) creates the compact arrow buffers of `FieldVector::compact`
  without a context. The arrows disappear: 1,716 white pixels before, 8 after.
- **`Ctrl-L`** (master): `handleMasterWindow` calls `setViewOptions` on every window at every pass,
  outside any context. `Scene::reSize` resamples the vector fields: the arrows disappear in the
  same way, at the first frame.

![Vector field over France: at start (left), after Alt-S (middle), after Ctrl-L (right).](fig/w1-arrows.png){width=100%}

The other 60 bindings with `ctx` 0 only change options, so they work today, but any of them breaks
as soon as its action creates a buffer. The `ctx` column has to be right for each line, and
nothing checks it.

## W2: diff navigation sends back to the first field

`WindowDiffSet::getNextExt` looks for the next field of file 1 that file 2 also has:

```cpp
e = cont1->getNextExt (e);
if (e == "") break;
if (cont2->hasExt (e)) break;
e = "";                         // the search starts again from the first field
```

When a field is missing from file 2, `e` is reset, and `getNextExt ("")` returns the *first* field
of file 1. `getPrevExt` has the same flaw. `Batch::run` has the right loop (`continue`).

- File 1 = orography + cloud cover, file 2 = cloud cover: the first field is missing, the loop
  never ends. glgrib hangs before opening a window (killed by `timeout`, status 124). The batch
  diff of the same files writes the image of the cloud cover.
- File 1 = N I Z, file 2 = N Z (cloud cover, land-sea mask, orography): two `Page Up` and a `D`
  each show the cloud cover (`parameterCategory 6, parameterNumber 1`). The orography, common to
  both files, cannot be reached.

## W3: dead bindings

- `Ctrl`-arrows are bound three times: camera rotation (line 229), then, under
  `if (opts.fixlandscape.on)`, the landscape moves, else the light moves. The macro returns at the
  first match, so only the camera turns. `keys.pl` finds the 8 dead lines. With the light on,
  `Ctrl-Up` then `D` gives `--view.pitch 1` and the light where it was. The help lists
  `CONTROL-UP` twice, once as "Move light northwards". The hidden `render.fixlandscape.on` still
  has its `Alt`-arrows.
- `Ctrl-TAB` "Enable/disable light rotation" sets `light.rotate.on` in a copy of `OptionsScene` and
  passes it to `Scene::setSceneOptions`, which copies `rotate_earth`, `lon_at_hour`, `travelling`,
  `select` and `center`, but not `light`. `Ctrl-TAB` then `D`: no `--scene.light.rotate.on`.
  `TAB` works (`--scene.rotate_earth.on`).

## W4: field navigation restarts from the command line

`WindowSet::updateWindows` builds the new field from `opts.field[rank]`, the options given at start,
and sets only the slot. Every change made since then is lost. Field with two slots, `G` three times,
`D`: `--field[0].scale "1.03"`. Then `Page Up`, `D`: `--field[0].slot "1"` and the scale back
to 1. A palette set with the shell, a wireframe, a hidden field, are lost too. The field is also
rebuilt through `Field::create`, so the preferences of `glGrib.db` come back. The review and diff
sets do the same, which is reasonable there: the next field is another parameter.

## W5: thread safety (read from code)

With an interactive shell, the shell thread runs each command under the shell lock and the window
context. On the main thread, only `renderFrame` takes the shell lock. The rest does not:

- key and mouse callbacks change the scene (`setViewOptions`, `setFieldOptions`...) while a shell
  command may be changing it; those with `ctx` 1 are serialised by the context lock, the 63 with
  `ctx` 0 are not;
- `handleMasterWindow`, `updateWindows` (which rebuilds fields) and the cursor callback, likewise;
- `runShell` inserts and erases renders in the `std::set` and deletes closed renders, while the
  shell thread iterates over the set (`getWindowById`, `window`) and may hold a pointer to the
  render it is working on;
- the shell thread calls `Window::setOptions` (`set --render.width ...`), that is
  `glfwSetWindowSize`, `glfwSetWindowTitle` and `glfwSetWindowPos`. GLFW documents these functions
  as callable from the main thread only.

None of this showed up in the runs, which do not type keys while the shell works, but nothing
prevents it.

## W6: diff mode windows

- **Size.** `opts1.render.height = maxWidth / 2` (and the same for window 2): the height comes
  from the screen width. On a 2560×1080 screen both windows are 1280×1280, taller than the
  screen, and their lower part is cut (figure). `--render.width 300 --render.height 300` is
  ignored.
- **Only window 0 steers.** Window 0 is master, and its view is copied to window 1 at every pass.
  Three `Up` in window 1 change nothing (`D` in window 1: latitude 0). Three `Up` in window 0
  move both windows (`--view.lat "15"`).
- **Identical fields are black.** The diff loader takes 0 as the missing value; if a difference is
  0 somewhere it takes `1.1 × max` instead. When the fields are identical, the maximum is 0, so the
  missing value is 0 and every point is missing. In the batch diff of the test pair
  `ICMSHFCST+0001/0002`, 3 of 13 images are entirely black (`SURFALBEDO HISTO`, `SURFZ0.FOIS.G`,
  `SURFALBEDO`). Black reads as "no data", not "no difference".
- **Master by address.** `Ctrl-L` toggles the flag. If two windows are masters, the one that comes
  first in the `std::set<Render*>`, ordered by memory address, wins. `Ctrl-L` on a second window
  can thus be undone at once, or not, depending on the addresses (*read from code*).

![Diff mode on a 2560×1080 screen (top: after three Up in window 1, bottom: after three Up in window 0). Left: the difference, right: the second file. The windows are cut at the bottom.](fig/w6-diff.png){width=60%}

## W7: errors abort

The exceptions thrown by `WindowSet::create` and `Batch::run` are not caught in `main`:

| Command | Result |
|---|---|
| EGL `--diff.on --diff.path one.grb` | `terminate called after throwing ... requires two arguments`, abort (134) |
| EGL `--review.on --review.path nonexistent.fa` | `terminate ... Could not open`, abort (134) |
| GLFW `--review.on` (no path) | `terminate ... Option --review.path is required`, abort (134) |
| EGL `--review.on` (no path) | status 0, one image of an empty scene: the check is missing |
| GLFW `--render.opengl.version 4.9` | `Error: 65543 GLX: Failed to create context`, abort (134) |

`BackendGLFW` installs an error callback that calls `abort ()` on any GLFW error. The `if (window
== nullptr)` branch of `createGFLWwindow`, which prints and returns (and would then crash on the
null window), is therefore dead.

## W8: offscreen review and diff

- With GLFW and `--render.offscreen.on`, `WindowSet::create` builds a `WindowReviewSet` of
  `WindowOffscreen`, whose `run` renders `offscreen.frames` images of the first field and closes.
  The review of `arpege.123.fa` gives 2 images (frames 2) with GLFW and 29 with EGL. Diff mode
  likewise renders the first field only.
- `WindowOffscreen (opts)` runs the default constructor `Window ()`, which takes an id, then
  `create`, which takes another: the first hidden window is `Window #1`.
- `WindowReviewSet` and `WindowDiffSet` find their windows with `getWindowById (0)` and `(1)`. A
  clone (id 2) does not follow `Page Up`; if window 0 is closed, navigation stops.
- The review and diff loops exist twice, in `Batch::run` and in the two sets, and only one of the
  two diff loops has the bug of W2.

## W9: scroll

- `Window::scroll` turns sticky keys off, then each `ifScroll` line does `action; return;`. The line
  that turns them back on is never reached. Sticky keys are what let `Window::run` see an
  `Escape` pressed and released between two polls. After one scroll, a short `Escape` is ignored
  (the window stays open); a long one works. Without a scroll, a short `Escape` closes the window.
- Only the left `Ctrl` selects the Schmidt zoom. Sticky keys were turned off so that a `Ctrl`
  released long ago does not count, but the key state is not the right tool: GLFW passes the
  modifiers to the key callback.
- `yoffset > 0` widens, anything else narrows: a horizontal scroll (`yoffset` 0) zooms in
  (fov 20 → 19.05). The size of the step ignores `yoffset`, so a touchpad zooms by fixed steps.
- Scroll up zooms out. Map programs usually zoom in on scroll up (*a choice*, see WP15).

## W10: unbounded view

`W`/`Q` change the field of view by 1°, `6`/`=` the distance by 0.1, `G`/`Ctrl-G` the scale by
0.01, without limits (the scroll wheel clamps to 0.01°–170°). From a field of view of 2°, two `Q`
give 0° and a black window, two more give −2° and a mirrored image. A distance or a scale below
zero is accepted in the same way (*read from code*). One degree is also a large step at 2° and a
small one at 60°.

![Field of view 2° (left), 0° after two Q (middle), −2° after two more (right, mirrored).](fig/w10-fov.png){width=75%}

## W11: Ctrl-S

`Ctrl-S` is described as "Save current palette". It calls `Field::saveOptions`, which writes **all**
the options of the field that differ from the defaults into `glGrib.db`, as the preference of its
FA name and of its GRIB2 parameter. After `G` (scale 1.01) and `Ctrl-S`, the preference of the
cloud cover is `--scale "1.01" --palette.name "cloud" ...`: every later cloud cover field is drawn
at 1.01. The base is the first `glGrib.db` that `Resolve` finds: the current directory, then
`~/.glGribrc`, then the installed one. In a source tree that is the database under version
control; in an installed package it is read-only. `SQLite::stmt::execute` ignores the result of
`sqlite3_step`, so with a read-only base nothing is saved and nothing is printed. Even on success
the user gets no message.

## W12: help

`Alt-H` prints 74 lines on stdout:

- `6`/`=` say "Increase/Decrease size of current field", like `G`/`Ctrl-G`; they move the camera;
- `CONTROL-UP` and the other `Ctrl`-arrows appear twice (W3); `Ctrl-S` says "palette" (W11);
- `Escape`, the three mouse clicks and the two scroll actions are missing;
- spaces become dots, and the names are those of the US layout (1.5);
- the help goes to the terminal, which may be hidden behind the window, and there is no
  `--help-keys` to read it without a window.

Keys also act on auto-repeat: holding `Ctrl-C` opens one window per repeat, holding `D` writes a
snapshot per repeat (*read from code*).

## W13: window life cycle

- `Window::clone` uses the default constructor, which does not set `t0`. With
  `--render.statistics.on` the clone reports `Window #1 rendered 0.000000 frames/sec`. The clone
  does not call `glSetupDebug`, so `render.debug.on` does not apply to it.
- The clone copies `render.position`: it opens exactly on top of its original (both at 0,0 here).
- `~Window` destroys the GLFW window, and only then is the scene destroyed (a member of `Render`),
  with no context current: its buffers and vertex arrays are not freed. `~Batch` clears the scene
  first, as it should (*read from code*). `glStop` likewise deletes buffers after the last context
  is gone.
- `WindowOffscreen` ids, see W8.

## W14: main loop

- The loop renders as fast as it can, even when nothing moves: a still 300×300 image keeps about 4
  cores busy with llvmpipe (`ps`: 387%, 19 frames/s); with a GPU, one core and the GPU stay busy.
  `glfwSwapInterval` is never called, so the rate depends on the driver.
- With a master window, `setViewOptions` runs on every window at every pass: `Scene::reSize`
  rebuilds what depends on the view (arrows, ticks, map scale...) at every frame.
- `S` reads the window after `glfwSwapBuffers`. The content of the back buffer after a swap is
  undefined in OpenGL. It works with Mesa (the image matches the screen), not necessarily
  elsewhere (*read from code*). `D` is always right.
- `framebuffer` creates and deletes a framebuffer, a texture and a render buffer for each image
  (72 times for a 72-frame test).

# Part 3: proposals

None of the proposals changes a test image: the tests use EGL and do not touch the interactive
code. WP6 changes the batch diff of identical fields, a case the tests do not have.

## A. Fixes that need no decision

**WP1: a context for every callback (W1).** The five static callbacks of `Window.cc` take the
context of their own window (`auto cg = gwindow->getContext ()`) before calling the method.
`glfwPollEvents` dispatches the events of all windows, so the guard must be per callback, not
around the poll. The `ctx` argument of the two macros goes away. `handleMasterWindow` takes the
context of each window it changes.

**WP2: one diff navigation (W2).** One function, `nextCommonExt (cont1, cont2, ext, step)`, skips
the fields missing from file 2 without resetting, and is used by `WindowDiffSet` and `Batch::run`.

**WP3: navigate from the current options (W4).** `updateWindows` takes `f->getOptions ()` and
changes the slot. The shell values then stay, and the preferences no longer come back (the
field's `seen` set would carry the shell options, see the options report, P4).

**WP4: dead or wrong bindings (W3, W12).** `toggleRotateLight` goes through `setLightOptions`, or
`setSceneOptions` copies `light.rotate`. The help texts of `6`, `=` ("Move camera closer/away"),
`Ctrl-S` and the dead lines are corrected (the key choice is WP12). The help lists `Escape`, the
mouse and the scroll, keeps the spaces, adds the local key name (`glfwGetKeyName`), and
`glgrib --help-keys` prints it. Toggles, clone and snapshots ignore `GLFW_REPEAT`.

**WP5: report errors (W7).** `main` catches `std::exception` around `WindowSet::create` and `run`,
prints the message and returns 1. `Batch::run` checks `review.path` like `WindowReviewSet`. The GLFW
error callback prints; `createGFLWwindow` throws when the window cannot be created.

**WP6: diff windows (W6, the parts without choice).** The height uses `maxHeight`; a
`--render.width`/`height` given on the command line is kept. The diff loader picks a missing value
outside the data (for example `max + 1` when `1.1 × max` is a value), so that identical fields give
a white image and a colour bar around 0. `handleMasterWindow` keeps the master that was set last,
not the first by address.

**WP7: scroll (W9, without the direction).** The sticky-key switch is removed. The key callback
records the modifiers, and the scroll uses them (either `Ctrl`). A scroll with `yoffset` 0 does
nothing, and the factor is `1.05^yoffset`.

**WP8: bounds (W10).** Field of view in [0.01, 170] for keys as for the scroll, by a factor (1.05)
rather than by 1°; distance and scale above a small positive minimum.

**WP9: life cycle (W13).** `clone` sets `t0`, calls `glSetupDebug`, and offsets the new window by
30 pixels. `~Window` makes its context current and clears the scene before
`glfwDestroyWindow`, like `~Batch`. `WindowOffscreen` calls `Window (opts)` instead of the default
constructor. The review and diff sets keep pointers to their windows instead of ids 0 and 1.

**WP10: one lock for the main thread (W5).** `WindowSet::run` holds the shell lock for a whole pass
except the swap (handle master, update, poll, insert, erase), so that the shell runs between
passes. `Window::setOptions`, called from the shell, stores the requested size, title and position;
`Window::run` applies them on the main thread.

**WP11: the key table as data (W3, W12).** A static table of `{mods, key, description,
std::function<void (Window &)>}` replaces the 82 macro lines. Help and dispatch read the same
table, a duplicate key is detected at start, and with WP1 there is no context column. The table
is also the place where configurable bindings could later be read.

## B. Decisions for the maintainer

**WP12: what `Ctrl`-arrows do (W3).**
Question: camera rotation, light movement and landscape adjustment all claim `Ctrl`-arrows.
Options: (a) keep the camera on `Ctrl`-arrows, move the light to `Alt`-arrows, remove the hidden
`render.fixlandscape.on` and its keys; (b) give `Ctrl`-arrows to the light, as the else branch
intended, and the camera to `Alt`-arrows; (c) keep fixlandscape on `Ctrl+Alt`-arrows.
Consequences: (a) keeps what users have today; the light gets keys for the first time. (b) changes
a habit. No test image changes in any case.
Recommendation: (a). The landscape position is an option and can be set with the shell.

**WP13: diff mode synchronisation (W6).**
Question: should both diff windows steer the common view?
Options: (a) keep window 0 as master; (b) the window that received the last input becomes the
source, and its view is copied to the other one once, when it changes; (c) no synchronisation.
Consequences: (b) needs a "view changed" flag per window, which also removes the per-frame reset
of W14.
Recommendation: (b).

**WP14: offscreen with GLFW (W8).**
Question: what should `--render.offscreen.on` do with the GLFW backend?
Options: (a) the review and diff loops move into one function used by `Batch` and
`WindowOffscreen` (or by `WindowSet` for any non-interactive render), so both backends write the
same images; (b) remove `WindowOffscreen`, offscreen always means EGL; (c) leave it.
Consequences: (a) keeps offscreen rendering where EGL is missing; (b) removes 54 lines but makes
EGL mandatory for offscreen work. No test changes.
Recommendation: (a), with WP2 as the shared navigation.

**WP15: scroll direction (W9).**
Question: should scroll up zoom in?
Options: (a) keep (scroll up zooms out); (b) invert, as in map programs (QGIS, web maps).
Consequences: (b) changes a habit of current users.
Recommendation: (b), announced in the change log.

**WP16: what `Ctrl-S` saves, and where (W11).**
Question: save the palette only, or all field options; and into which base?
Options: (a) save only the `palette` block, as the help says; (b) save all options and rename the
key "Save field options"; and for the place: (i) the first base found, as today; (ii) always
`~/.glGribrc/glGrib.db`, created from the installed one if missing.
Consequences: (a) matches the help and avoids storing a scale or a type by accident; (ii) never
writes into the source tree or a read-only installation. Both print what was saved, and errors.
Recommendation: (a) with (ii).

**WP17: render on demand (W14).**
Question: should a still window stop rendering?
Options: (a) keep rendering continuously; (b) a "dirty" flag set by input, the shell, resize and
field changes; when no animation is on (earth or light rotation, travelling, interpolation,
particles), the loop waits with `glfwWaitEventsTimeout (0.1)`; (c) only call
`glfwSwapInterval (1)` to cap the rate at the screen refresh.
Consequences: (b) frees the CPU and GPU when idle, but every setter must set the flag; a missed one
shows as a frame drawn late (within 0.1 s). (c) is one line, but does not help when a frame takes longer than the screen refresh.
Recommendation: (c) now, (b) after WP11 and WP13, which centralise the inputs.

## Suggested order

| Step | Proposals | Problems | Effort |
|---|---|---|---|
| 1 | WP1, WP2, WP5 | W1, W2, W7 (crash, hang, aborts) | small |
| 2 | WP3, WP4, WP7, WP8, WP9, WP6 | W4, W3 (part), W12, W9 (part), W10, W13, W6 (part) | small |
| 3 | WP12, WP15, WP16 (decisions on keys) | W3, W9, W11 | small |
| 4 | WP10 | W5 | medium |
| 5 | WP11, then WP13, WP14 | W3, W6, W8 | medium |
| 6 | WP17 | W14 | small (c) / medium (b) |

Steps 1 and 2 fit in one pull request, tested by `tools/run.sh`: after the fixes, W1 exits with
status 0, W2 opens its windows and reaches the orography, and W4 keeps the scale.
