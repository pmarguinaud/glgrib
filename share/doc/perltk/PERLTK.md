---
title: "glgrib Perl bindings and Perl/Tk GUI: technical documentation, checks and proposals"
subtitle: "branch perltk-report (shell-fixes e6b76238, on master 18049ab8)"
date: 2026-12-25
---

# Summary

The Perl module `glGrib::glfw` (58 lines of XS, 69 lines of Perl) drives glgrib through the
shell commands of `ShellInterpreter`. The GUI `glgrib-tk` (33 Perl/Tk modules, 2,503 lines) is
built on it: one button per block of options, a panel per block, one widget per option chosen from
the option type given by the shell command `json`.

This study builds the module with both build systems, runs its tests, and drives `glgrib-tk` on
Xvfb with a script (`tools/tkdrive.pl`) that opens the 38 panels, changes values of every kind,
presses Apply, Reload, Clear and Text, uses the pickers, clicks with `xdotool`, closes the glgrib
window and quits. The same scenarios run on master 18049ab8 and, for one problem, on
`palette-fixes`.

**It works for the common use.** The 38 panels open on master and on the branch. Booleans,
integers, floats, angles, strings, colours, the palette picker, the projection menu, the title, the
colour bar all reach glgrib and show in the window. Real mouse clicks work. Quit and the window
manager's close button both exit with status 0.

**It has six bugs, three of them one-line fixes:**

| # | Problem | Effect | Fix |
|---|---|---|---|
| K1 | The `Field[i]` panels never use their own class since a rename in 2022 | No tabs per field type: all 158 options in one list | 1 line |
| K2 | Lists cannot be updated by the GUI (`Reload`, `Clear`, `Text`, `Select`) | Empty boxes; the next `Apply` is refused as a whole and the other changes of the panel are lost, silently | 2 lines |
| K3 | An option type unknown to the GUI makes its panel fail | With `palette-fixes` (PR #40, type `FORMAT`), the `Colorbar` panel no longer opens | 2 lines |
| K4 | Errors are silent | A wrong value is printed on stderr and the widget goes back to the old value without a word | bindings and GUI |
| K5 | After the glgrib window is closed, every button raises a Perl error | The GUI looks alive and does nothing | small |
| K6 | The colour picker drops the alpha | A transparent colour becomes opaque | small |

Proposal KP1 (K1, K2, K3) was tested with a scratch patch of five changed lines
(`tools/scratch-fixes.diff`, not committed): with it, every scenario passes.

The other findings: choice lists are still hard-coded and two field types are missing (K7);
the layout and usability problems of H17 and a few more (K8); one frame of latency per command and
continuous rendering at 560 % CPU when idle with software rendering (K9); the bindings API (K10);
build, tests and packaging (K11), including a stale XS module that corrupted the heap; and code
quality (K12).

**Maintainer decisions** (part 4.2): KD1 is HD1, the shape of the GUI. KD2 is HD2, the bindings API,
together with errors from `set`. KD3 is whether to keep the MakeMaker build.

\newpage

# Part 1: technical documentation

## 1.1 Components

| Component | Files | Size | Role |
|---|---|---|---|
| `glGrib::glfw` | `src/perl5/glfw/glfw.xs`, `lib/glGrib/glfw.pm` | 58 + 69 lines | XS wrapper around `ShellInterpreter::execute` |
| tests | `src/perl5/glfw/t/offline.t`, `t/window.t` | 18 + 23 lines | load the module, run a few commands |
| `glgrib-tk` | `src/glGribTk/bin/glgrib-tk` | 43 lines | creates `Tk::glGribMainWindow`, runs `MainLoop` |
| Tk modules | `src/glGribTk/lib/Tk/glGrib*.pm` | 33 files, 2,503 lines | main window, panels, 18 widget classes, pickers |
| `ShellInterpreter` | `src/glGrib/ShellInterpreter.cc`, `.h` | 201 + 65 lines | starts glgrib in a render thread, runs the commands |
| Python module (comparison) | `src/python3/glfw/glfw.cc` | 140 lines | same engine, other command set |

## 1.2 Build and installation

**Make.** `make` at the top runs `src/makefile`, which runs `src/perl5/glfw/makefile` and
`src/glGribTk/makefile`. Each runs `perl Makefile.PL` once (ExtUtils::MakeMaker), then the
generated `Makefile`. The XS module links `-lglGrib` from `<top>/lib` with an rpath and compiles
the prefix of the tree into `GLGRIB_PREFIX`. The result stays in `blib/`. The tree is used with
`perl -Mblib=src/perl5/glfw` (`src/glGribTk/tk.sh` does this). `Makefile.PL` still has branches
for a Debian build (`DEB_BUILD_ARCH`, `PREFIX debian/tmp/usr`). They no longer run, because the
package is now built with CMake.

**CMake.** `GLGRIB_WITH_PERL` (ON by default) adds `src/perl5` and `src/glGribTk`. CMake runs
`xsubpp` itself, without MakeMaker, and builds `<build>/perl5/auto/glGrib/glfw/glfw.so` with the
install prefix compiled in. It installs:

- in `/usr`: the module in Perl's vendor arch directory and the Tk modules in the vendor lib
  directory;
- elsewhere: both in `<prefix>/lib/perl5`;
- in both cases, `glgrib-tk` in `bin/` and the man pages `glGrib::glfw.3pm` and `glgrib-tk.1p`.

**Debian.** `libglgrib-glfw-perl` contains the module and depends on either backend.
`glgrib-tk` contains the script and the Tk modules (`/usr/share/perl5/Tk`). It depends on
`perl-tk`, `libimage-magick-perl`, `libdbi-perl`, `libdbd-sqlite3-perl`, `libjson-perl` and the
GLFW backend, and is `Architecture: any`.

Both builds work on the branch (section 2). The CMake install to a scratch prefix gives a
`glgrib-tk` that starts once `PERL5LIB=<prefix>/lib/perl5` is set.

## 1.3 The Perl API

```perl
use glGrib::glfw;
'glGrib::glfw'->start ('--field[0].path', 'Z.grb');   # opens the window (render thread)
'glGrib::glfw'->set ('--grid.on', '--grid.color', 'red');
my @v = 'glGrib::glfw'->get ('--grid.on');            # ('--grid.on')
my ($json) = 'glGrib::glfw'->json ('--grid.');        # one string
'glGrib::glfw'->snapshot ('grid_%N.png');
'glGrib::glfw'->stop ();
```

- **Methods.** `glfw.pm` defines ten class methods in its `import`: `start`, `stop`, `set`,
  `get`, `json`, `snapshot`, `window`, `list`, `resolve` and `clone`. Each calls the XSUB
  `_method_ (RETURN, COMMAND, ARGS...)`, which builds a `std::vector<std::string>` and calls
  `ShellInterpreter::execute`. When `RETURN` is true, it pushes `Shell::getList ()` on the stack.
  `help`, `sleep`, `close`, `clear`, `goto` and `pick` exist in the shell but not as methods. They
  can be reached through `&glGrib::glfw::_method_ (1, 'help')`.
- **Return values.** `get`, `window`, `list` and `resolve` return a list of words. `json` returns
  one JSON string. The other commands return nothing.
- **Errors.** Since `shell-fixes` (H3), C++ exceptions become `croak`: unknown command, wrong
  number of arguments, command before `start`, `start` with wrong options. `set` with a wrong
  option or value prints `Failed to parse options : ...` and returns normally. HD3 left this
  unchanged so as not to alter the bindings.
- **One instance.** `ShellInterpreter` is a singleton, so there is one glgrib per Perl process.
  `start` after `stop`, or after the window was closed, opens a new window.
- **Prefix.** The `BOOT` section sets `glGribPrefix` to the compiled-in prefix. `Resolve` looks
  in `~/.glGribrc`, then `$GLGRIB_PREFIX/share/glgrib`, then the compiled prefix, then next to
  the executable.
- **Strings.** Arguments are taken with `SvPV_nolen` and results are made with `newSVpv`, without
  the UTF-8 flag. So the bytes of a Perl string are passed as they are: `"Temp\x{e9}rature"`
  arrives as Latin-1 (`E9`), its UTF-8 encoding as `C3 A9`. Both titles rendered the same pixels
  in a test.

## 1.4 Threads, the lock and the command queue

With a window (GLFW), `start` creates a render thread that owns the GLFW window, its OpenGL
context and the main loop `WindowSet::run`. The Perl thread, which is Tk's thread in `glgrib-tk`,
never touches OpenGL.

- **master.** `execute` runs the command in the Perl thread under the shell lock, switching the
  OpenGL context between threads. `set` returns at once. `get` and `json` take about one frame.
- **branch (HD4).** `execute` checks the command, queues it with a `std::promise` and waits. The
  render thread runs the queue between two frames and returns the result or the exception. Every
  command therefore takes up to one frame, `set` included. `postEmptyEvent` wakes the GLFW loop.
- **Offscreen** (`--render.offscreen.on`, EGL): synchronous, the command runs at once.

Tk is blocked while a command waits. Nothing calls Tk from the render thread, so Tk needs no
thread safety. GLFW documents window creation and event processing as main-thread only. The
bindings break that rule, which works on X11 but would not on macOS.

Measured per command, average of 5, GLFW on Xvfb with llvmpipe:

| | master, no field | branch, no field | master, `Z.grb` | branch, `Z.grb` |
|---|---|---|---|---|
| `json --grid.` | 0.005 s | 0.005 s | 0.50 s | 0.50 s |
| `get --grid.on` | 0.005 s | 0.005 s | 0.31 s | 0.51 s |
| `set --grid.off` | 0.006 s | 0.005 s | 0.002 s | 0.53 s |

The 0.5 s is one frame of `Z.grb` (t1798) in software. On a GPU a frame takes about 16 ms. An
`Apply` makes three commands: `json`, `set`, `json`.

## 1.5 Structure of glgrib-tk

- **Main window** (`glGribMainWindow`). It calls `start (@ARGV)` and `json ('+base', '--')`. It
  turns the option list into a tree (`json2tree`: `--a.b.c` becomes nested `[name, subtree]`
  pairs) and makes one button per top-level block (38). `Select` (window menu) and `Quit` come
  last.
- **Panels.** A button calls `createPanel`, which reads `json ('--NAME.')` and calls
  `Tk::glGrib::create`. `create` picks a class for each node:
    - a class named after the block (`Tk::glGribField` for `field[i]`, K1);
    - otherwise, for a leaf, `Tk::glGrib<TYPE>`, with the non-letters removed from the type
      (`FLOAT-LIST` gives `glGribFLOATLIST`);
    - otherwise `glGrib_Panel` (a top-level window with a 400 × 400 scrolled area) or
      `glGrib_Frame` (a sub-block, with a title and an `on` box that shows or hides the rest).
- **Buttons.** `Apply` reads the current values (`json`), compares them with the widgets type by
  type (`eqOptions`), sends the differences with `set`, then calls `Reload`. `Reload` reads the
  values again and sets the widgets that differ (`setOptions`). `Clear` sets the widgets to the
  defaults (`json +base`) without applying them. `Text` opens an editor with the options that
  differ from the defaults; its `Apply` sends the text to `set`.
- **Widgets.** 18 classes, one per type. Each is bound to the element of the option array
  (`\$opts->[3]`). For a list, each element is bound to `\$list->[i]`:

| Type | Options | Widget |
|---|---|---|
| BOOLEAN | 918 | check box; the `on` of a block shows or hides the block |
| FLOAT, ANGLE, LATITUDE, LONGITUDE | 1,144 | entry |
| INTEGER | 180 | entry, digits only |
| STRING, DATE | 231 | entry |
| SCALE | 31 | slider 0.95 to 1.05 |
| COLOR | 317 | coloured button: click for an RGB/HSV picker, Ctrl-click for the colours of `glGrib.db` |
| PALETTE-NAME | 21 | button with the palette image: picker of the `PALETTES` table of `glGrib.db` |
| PATH, FIELD-REF | 117 | entry + `Browse` (Tk::FileSelect); FIELD-REF adds `Field`: menu of `list FILE` |
| FIELD-TYPE | 10 | radio buttons scalar, vector, contour, stream, isofill |
| PROJECTION, TRANSFORMATION, LANDSCAPE-PROJECTION | 3 | menu with a hard-coded list |
| `*-LIST` (FLOAT, INTEGER, STRING, COLOR, FIELD-REF) | 199 | `+`/`-` buttons and one element widget each; the `.` button of an element deletes it, Ctrl-click inserts one before it |

- **Pickers.** `glGribPalettePickerDB` draws each palette into a 256 × 1 GIF with Image::Magick
  and caches it in `~/.glGribrc/palettes/NAME.gif`. `glGribColorPicker` has R, G, B, H, S and V
  sliders. `glGribColorPickerDB` shows the `COLORS` table. `glGribFieldRefPicker` is used when a
  file holds 20 fields or more. Each picker is a separate `MainWindow`, waited for with
  `waitVariable`.
- **Class generator.** `glGribBase` builds each class by `eval` of a string: a constructor in
  package `Tk` (so that `$frame->glGribFLOAT (...)` works) and `@ISA`. `glGribBaselist` builds the
  `...LIST` class of a type the same way.

## 1.6 Options metadata

The GUI knows only what `json` gives: `[name, type, description, value]`. On the branch there are
3,482 options, 311 of them blocks, in 23 types. Every type has a Tk class (`tools/options.pl`).
The GUI follows new options and blocks without change. It does not follow:

- **new types:** `palette-fixes` adds `FORMAT` (`--colorbar.format`) and breaks the Colorbar
  panel (K3);
- **accepted values and ranges:** `options-fixes` declared them (`DESC_C`, `DESC_R`), but they
  are not in the JSON (K7).

Options per panel: `field[i]` 158, `geopoints[i]` 125, `scene` 58, `land` 34, `ticks` 32,
`landscape` 30, `cities` 29, `view` 26, `render` 22, `grid` 18, others 2 to 14.

![glgrib-tk at start with `Z.grb`: 38 block buttons plus Select and Quit, 1,160 pixels high (the glgrib window is behind).](fig/main.png){width=45%}

\newpage

# Part 2: checks

Tools in `tools/`:

- `run.sh OUTDIR SCENARIO [glgrib options]` runs `tkdrive.pl` with the tree (or `TREE`,
  `GLFWDIR`, `TKLIB`) on Xvfb `:367`, with `HOME=OUTDIR/home` so that the palette images do not go
  to `~/.glGribrc`.
- `tkdrive.pl` builds the main window as `glgrib-tk` does, then runs steps with Tk's `after`. A
  step opens panels, sets widgets through their `set` method or their variable (as typing does),
  presses the buttons by calling their methods, saves the glgrib window with `snapshot` and the
  screen with `import`. Scenarios:
    - `panels`: all 38 panels, with an Apply without change;
    - `values`: one value of each type, Apply, `get`;
    - `lists`;
    - `errors`: wrong values, missing file, Escape in the glgrib window;
    - `pickers`;
    - `clicks`: real clicks with `xdotool`;
    - `leak`: timings and memory;
    - `field`, `wmclose` and `quit`.
- `options.pl` lists the types, their Tk class, the buttons and the options per panel.
- `scratch-fixes.diff`: the 5-line patch of KP1, used with `TKLIB` for the "after" runs.

| Check | branch | master |
|---|---|---|
| `make` in `src/perl5/glfw`, `make test` | builds; 2 tests pass (`use_ok` only) | builds |
| CMake build and install (scratch prefix) | builds; `glgrib-tk` runs with `PERL5LIB` | not run |
| `src/glGribTk/tk.sh` | starts | `../perl/glfw is not a directory` |
| `glgrib-tk --foo` | `start: wrong options`, exit | starts anyway |
| open the 38 panels, Apply without change | no error, 0.1 to 0.7 s each | no error |
| grid: on, colour, resolution, scale (BOOLEAN, COLOR, INTEGER, SCALE) | applied (Figure 2) | applied |
| view: LATLON, fov, lon (PROJECTION, ANGLE) | applied | applied |
| `field[0]` palette Blues, colour bar on (PALETTE-NAME) | applied | applied |
| colour bar panel with `palette-fixes` | fails: `Can't use string ("FORMAT") as an ARRAY ref` (K3) | n/a |
| field type CONTOUR + 6 levels (FIELD-TYPE, FLOAT-LIST) | refused: `contour.levels '' is not a valid FLOAT-LIST` (K2) | same |
| `field[1].path` set by the GUI | not applied (K2) | same |
| `field[1].path` typed (missing file, then existing file) | `Cannot load field` on stdout only; then loaded | same |
| list changed through Text, Reload, then palette changed and Apply | palette change lost (K2) | same |
| scene title on and text (STRING) | applied | applied |
| render width 400 | `get` gives 400; image cropped (K8) | same |
| `view.fov abc`, palette `nopalette` | refused on stderr, widget reset, no message (K4) | same |
| palette picker → Reds | applied | not run |
| colour picker: yellow; background `#00000000` | `#ffff00ff`; background becomes `#000000ff` (K6) | not run |
| Escape in the glgrib window, then a button | `Usage: JSON::XS::decode_json(jsonstr)` at each button (K5) | same |
| real clicks: Grid, `on`, Apply, Close, Quit (`xdotool`) | grid on, exit 0 | not run |
| Quit with two panels open | exit 0 in 0.9 s | same |
| window manager closes the main window | exit 0 | exit 0 |
| 20 × open/close `field[0]` | +45 MB, mostly once; about 280 kB per open | same |
| idle CPU with `Z.grb` | 560 % (continuous rendering, llvmpipe) | same |
| with `scratch-fixes.diff` (KP1) | all of the above pass, Field tabs back | n/a |

![Values applied through the GUI on the branch (glgrib snapshots).](fig/values.png)

\newpage

# Part 3: problems

## K1: the Field panels lost their tabs in 2022

`Tk::glGrib::create` builds the class name of a block from `'glGrib::glfw' . ucfirst ($name)`.
For `field[0]` that gives `glGrib::glfwField`, which does not exist, so the generic panel is used.
The prefix was `'glGrib'` until commit 2010c33c (2022-12-18, "Run glgribtk"), which renamed the
module `glGrib` to `glGrib::glfw` everywhere, this string included. Since then `Tk::glGribField`
(91 lines) has been dead code. With it, a field panel has a *General* tab and one tab per type,
and only the tab of the current type is enabled, as in the README screenshots. Without it, the
158 options of all types follow one another in a 400 × 400 area (Figure 3). With the prefix
corrected, the tabs come back and work.

`@Tk::glGribField::TYPE` and the radio buttons of `glGribFIELDTYPE` list 5 of the 7 types:
`PARTICLE` and `VERTICAL` are missing. With the tabs, a field of type `PARTICLE` disables every
tab, and its `particle` block falls in the General tab.

![Field panel: as it is (left) and with the class prefix corrected (right).](fig/field_panel.png)

## K2: list widgets cannot be updated

`Tk::glGribLIST::set` writes each value into `$e->cget ('-textvariable')`, where `$e` is the
element widget (`glGribFLOAT`...). That widget is a Frame without a `-textvariable` option, so
`cget` returns `undef` and the value goes to a temporary. The list gets the right number of
elements, all empty. The 199 list options (paths of fields, palette values and colours, contour
levels, widths, patterns...) are affected wherever the GUI sets a widget:

- `Reload` after a change made elsewhere (Text window, another panel, `Select`);
- `Clear`;
- `Reload` after an Apply that changed a list.

The empty elements are then sent by the next `Apply`. glgrib refuses the whole `set`
(`Option --field[0].contour.levels : '' is not a valid FLOAT-LIST`), so the other changes of the
same Apply are lost too. The message goes to stderr only. Typing into an element works, because
the entry is bound to the element itself. Calling the element's own `set` fixes it (2 lines,
Figures 4 and 5).

![Field type CONTOUR with 6 levels set through the GUI: refused (left), applied once `LIST::set` is corrected (right).](fig/contour.png){width=75%}

![Palette values changed through Text, Reload, then palette Greens and Apply: the panel after Apply shows the palette refused (left); with the correction (right).](fig/lost.png)

## K3: a new option type breaks its panel

When no class matches a leaf's type, `create` falls back to `glGrib_Frame`, which treats the leaf
as a block and dies (`Can't use string ("FORMAT") as an ARRAY ref`). `eqOptions` dies too,
because it calls `Tk::glGrib<TYPE>->eq`. `palette-fixes` (PR #40) adds the type `FORMAT` for
`--colorbar.format`. Built from the main tree, the Colorbar panel does not open, and the colour
bar can no longer be switched on from the GUI. Falling back to the STRING entry in both places
(2 lines) fixes it. The check was made with a module built from `palette-fixes`.

## K4: errors are silent

- `set` with a value glgrib refuses (`abc` for an angle, an unknown palette) prints
  `Failed to parse options : ...` on stderr. The `Reload` of `Apply` then resets the widget, and
  the user sees the old value come back without a message.
- A file that cannot be read prints `Cannot load field : ...` on stdout.
- A Perl error in a callback goes to stderr through Tk's default `Tk::Error`.

The GUI cannot do better while `set` does not report failures to the bindings (K10, KD2).

## K5: after the glgrib window is closed

Escape or the window's close button ends the render thread. From then on `json` returns nothing,
and each panel button dies in `decode_json` (`Usage: JSON::XS::decode_json(jsonstr)`), on stderr.
The GUI stays open and does nothing. `start` would open a new window (H4), but the GUI never
offers it. Same on master.

## K6: colours

- The RGB/HSV picker returns `#rrggbb`. glgrib reads that as opaque, so the transparent
  `#00000000` of a text background becomes `#000000ff` after a pick, even without moving a
  slider. There is no alpha slider.
- The button shows its colour only for lowercase `#rrggbb...`. glgrib writes that form, so the
  case only matters before the first Reload.
- If the picker window is closed with the window manager, `waitVariable` returns and the code
  calls `destroy` on a dead widget (from the code, not run).

## K7: choices

- `PROJECTION`, `TRANSFORMATION` and `LANDSCAPE-PROJECTION` have hard-coded lists. They are
  still correct.
- `FIELD-TYPE` lacks `PARTICLE` and `VERTICAL` (K1).
- The options declared with a list of accepted values in `options-fixes` are free-text entries in
  the GUI: `vector.arrow.kind`, `ticks.lines.kind`, `render.backend`, `landscape.format`, the
  `lines.format` of coast, border, rivers and departements, the alignments of `scene.title`,
  `scene.text` and `scene.image`, `scene.text.side`, and the integer `scalar.pack.bits`.
- The ranges (`render.width`...) are not used either.
- The JSON has no field for these lists, so the GUI cannot know them.

## K8: layout and use (H17 and more)

- The main window is 1,160 pixels high: on a 1,024-pixel screen `Select` and `Quit` are out of
  reach (H17).
- `Render`, `Shell`, `Review` and `Diff` change nothing once glgrib runs, or do it wrongly. After
  `--render.width 400`, `get` answers 400, the window narrows and the image is cut (Figure 6).
- `Select` lists the windows, but the GUI has no way to open a second one (`clone`), so it always
  lists one.
- Panels have a fixed 400 × 400 scrolled area, about 12 rows of the 158 of a field. There is no
  mouse-wheel scrolling: `<MouseWheel>` is bound only in the pickers, while X11 sends buttons 4
  and 5. The SCALE sliders take those buttons to change their value (from the code).
- List elements are deleted by clicking their `.` button and inserted by Ctrl-click, which nothing
  shows.
- The palette picker shows images without names, and its cancel button is labelled `Exit`
  (Figure 7).
- Unset minima and maxima show as `3.4028235e+38`.
- Option names are not shown, only descriptions, so the GUI cannot be matched with the
  documentation or the Text window. There is no search.
- The README screenshots are from 2022: one Geopoints button, the tabs of K1, and palette
  `cold_hot_temp`, removed by P4 in `palette-fixes`.

![After `set --render.width 400` from the Render panel: snapshot of the narrowed window, globe cut.](fig/render_width.png){width=25%}

![Palette picker (left, below the Field panel) and colour picker (right).](fig/pickers.png){width=80%}

## K9: speed and resources

- Every command waits for a frame (section 1.4), and `Apply` makes three: `json`, `set` (even
  with nothing to change) and the `json` of `Reload`. With a large field rendered in software that
  is 1.5 s per Apply. On a GPU it is about 50 ms.
- glgrib renders continuously, so the GUI keeps 5.6 cores busy when idle in software. Render on
  demand (W5 on `windows-fixes`) removes this.
- Each panel creates `Photo` images for the palettes and never deletes them (about 280 kB per
  panel opened). The SQLite handle of a picker is not closed.

## K10: bindings API (H15, HD2)

Beyond H15 (different command sets and return types in Python and Perl; `glfw` in the name although
the backend is chosen at run time):

- The methods are created in `import`. With `require glGrib::glfw` or
  `use glGrib::glfw ()` there is no `set` method (checked).
- `set` never fails (K4). `json` returns a string that every caller decodes.
- No `help`, `sleep`, `close`, `clear`, `goto` or `pick`.
- Byte strings, not characters (1.3).
- The POD is the h2xs stub ("Below is stub documentation...").

## K11: build, tests, packaging

- **Stale module.** The generated `Makefile` rebuilds `glfw.o` only when `glfw.c` changes. The XS
  code inlines `Shell` and `ShellInterpreter` members (`getList`, `getInstance`), so after a change of their headers the old
  module no longer matches the library. In the main tree, a `glfw.so` of 17 December against
  `libglGrib.so` of 25 December aborts with `malloc(): invalid size` or `corrupted size vs.
  prev_size`; the same sources built afresh against that library run fine. `Shell.h` changed in
  between (`pick`, B7). The `makefile` target is `blib/arch/auto/glGrib/glGrib/glfw.so`, a path that never
  exists, so `make` re-enters every time but never checks the headers. CMake tracks them.
- **Tests.** `offline.t` and `window.t` test only `use_ok`. The rest runs without any check.
  `window.t` opens a window on the user's `$DISPLAY` for 4 s, and `offline.t` writes
  `snapshot_*.png` into the current directory: the source directory under `make test`, where
  `.gitignore` hides them. Neither is in `ctest`. There is no test of the GUI.
- **Prefix.** `glgrib-tk` sets `$ENV{GLGRIB_PREFIX} ||= "/usr"`, which comes before the compiled
  prefix in `Resolve`. With a Debian glgrib in `/usr` and a build elsewhere, the latter's GUI reads
  the shaders and `glGrib.db` of `/usr`.
- **Install.** A CMake install outside `/usr` puts the modules in `<prefix>/lib/perl5`, which is
  not in `@INC`. `glgrib-tk` then fails with `Can't locate Tk/glGribMainWindow.pm` until
  `PERL5LIB` is set, and the README does not say so.
- **Packaging.**
    - `glgrib-tk` is pure Perl but `Architecture: any`.
    - `MANIFEST` misses `glGribANGLE.pm`.
    - The Debian branches of both `Makefile.PL` are dead.
    - Image::Magick is a dependency only to draw palette GIFs. They are cached in the user's home
      and never refreshed when `glGrib.db` changes.

## K12: code

- **Structure.** String-`eval` class generation (`glGribBase`, `glGribBaselist`). Pickers and the
  Text window are each a new `MainWindow`.
- **Duplication.**
    - `selectPath` appears twice (PATH, FIELDREF).
    - `getVariable`/`set` appear in 8 modules.
    - The label + variable `populate` pattern appears 7 times.
    - `append` and `insert` of `LIST` are the same code.
- **Dead code.**
    - `Tk::glGribField` (K1).
    - `saveOpts`/`oldOpts`: saved, never read.
    - The `ConfigSpecs` of the main window.
- **Robustness.** `eqOptions` and `setOptions` `die` with a `Dumper` dump on an unexpected
  option, which kills the callback.
- **Style.** `use` inside subs, tabs in `glGribMainWindow.pm`. Most calls already follow the
  `&sub (...)` convention. The OO packages are needed by Tk.

\newpage

# Part 4: proposals

## 4.1 No decision needed

**KP1: Correct the class prefix; `LIST::set` calls the element's `set`; STRING fallback for unknown types; add PARTICLE and VERTICAL to the field types** (K1, K2, K3, K7; small (5 lines tested, + 2)). *For the user:* Field tabs back; lists, paths, Clear, Reload and Text work; Colorbar panel works after PR #40.

**KP2: Robust GUI: detect an empty `json` (window closed) and offer *Restart* (`start` with the same options) or *Quit*; a `Tk::Error` that shows a dialog; no `die` in `eqOptions`/`setOptions`** (K5, K12; small). *For the user:* a message instead of stderr traces.

**KP3: Colour picker keeps the incoming alpha and gets an A slider; colour button accepts any case** (K6; small). *For the user:* transparent colours stay transparent.

**KP4: Accepted values and ranges in the JSON (fifth element, `[]` when none); a generic menu widget for any option with a list; drop the 3 hard-coded classes; field types from the JSON** (K7; medium (C++ ~20 lines, Perl ~40)). *For the user:* menus instead of free text for the options of K7; new values appear by themselves.

**KP5: `Apply`: one `json`, `set` only if something differs, `Reload` reuses the result; delete palette `Photo`s on close** (K9; small). *For the user:* Apply three times faster; no growth.

**KP6: Build: make `glfw.o` depend on the headers (`depend` in `Makefile.PL`); correct the `makefile` target; drop `GLGRIB_PREFIX ||= "/usr"`; README: `PERL5LIB` for a non-`/usr` prefix, and how to run from the tree; `Architecture: all` for `glgrib-tk`; `MANIFEST`** (K11; small). *For the user:* no stale module; local builds use their own data.

**KP7: Tests: `t/offline.t` checks results (image written, changes after `set`, `get` values, `croak` on a bad command) in a temporary directory; `t/window.t` uses Xvfb or is skipped without `GLGRIB_TEST_DISPLAY`; both in `ctest`; `scripts/tests/tk.sh` runs a cut-down `tkdrive.pl` on Xvfb (open all panels, one value per type, compare `get`)** (K11; medium). *For the user:* regressions such as K1 to K3 caught.

**KP8: Palette images drawn with `Tk::Photo->put`, no Image::Magick, no cache in `~/.glGribrc`; names under the images** (K11, K8; small). *For the user:* one dependency less; picker readable.

**KP9: Code cleanup: one base class for label + variable widgets, one `selectPath`, `use` at the top, dead code removed** (K12; medium). *For the user:* none (maintenance).

**KP10: Merge render on demand (W5, `windows-fixes`)** (K9; done elsewhere). *For the user:* idle GUI no longer uses the CPU.

## 4.2 Decisions for the maintainer

**KD1: the shape of the GUI (HD1, H17, K8)**

- *Question.* Keep `glgrib-tk`, and in what form?
- *Options.*
    - (a) As now, with the fixes of 4.1.
    - (b) A simpler window:
        - hide `Render`, `Shell`, `Review` and `Diff`;
        - one `Field` and one `Geopoints` button with an index selector instead of 20 buttons;
        - main window scrollable or in two columns (under 600 pixels);
        - panels sized to the screen, with wheel scrolling;
        - option names as tooltips;
        - a search box over the names;
        - a `Clone` button so that `Select` has a use;
        - new README screenshots.
    - (c) As (b), and also replace the 18 type classes and the string-`eval` generator by about
      six plain widgets (boolean, entry, menu, colour, path, list) driven by the JSON with KP4.
      That is about 900 lines instead of 2,500.
    - (d) Drop `glgrib-tk` and keep the bindings.
- *Consequences.* (b) changes what users see and click. (c) is a rewrite of the GUI's internals,
  with the same look as (b). (d) removes Perl/Tk, Image::Magick, DBI and JSON from the
  dependencies and the `glgrib-tk` package.
- *Recommendation.* (b) after KP1 to KP3, with KP7's Tk test first. (c) only if more GUI work is
  planned. The GUI is already generated from the JSON except for the Field panel and the choice
  lists, so (c) is mostly cleanup.

**KD2: bindings API and errors of `set` (HD2, H15, K4, K10)**

- *Question.* Rename and unify the modules, and should `set` fail on a refused option?
- *Options.*
    - (a) Keep `glGrib::glfw` and add the missing commands only.
    - (b) As HD2 (b):
        - names `glGrib::shell` (Perl) and `glGrib.shell` (Python);
        - all commands generated from `Shell::getCommands`;
        - fixed return types, with `json` returning decoded data;
        - `set` croaks (Perl) or raises `RuntimeError` (Python) when glgrib refuses an option;
        - methods defined at load time, not in `import`;
        - characters in and out (UTF-8);
        - `glGrib::glfw` kept for one release as a thin alias with the old behaviour.
- *Consequences.* (b) changes what `json`, `help` and a failing `set` do under the new names. The
  GUI must move to the new names, and can then show the refused option to the user (K4). Scripts
  using the old names keep working.
- *Recommendation.* (b), with the alias. Without the `set` error the GUI can only guess that a
  value was refused, by comparing after Reload.

**KD3: keep the MakeMaker build of the Perl module? (HP11, K11)**

- *Question.* CMake builds and installs the module, and the Debian package uses CMake. Keep
  `Makefile.PL` and `makefile` for the top-level `make`?
- *Options.* (a) Keep them, with the dependency fix of KP6. (b) Remove them, and let the
  top-level `make` call CMake for `src/perl5` or build the XS with `xsubpp` as CMake does.
- *Consequences.* (b) removes about 100 lines and the dead Debian branches. `tk.sh` and the
  `blib` layout change.
- *Recommendation.* (a) while the top-level `make` is the daily build.

## Order

1. KP1, KP2 and KP6, before or with the merge of `palette-fixes` (K3). Small, no image of
   `runtest.pl` changes.
2. KP7, so that the GUI and the module are tested from then on.
3. KP3, KP5, KP8.
4. KD2, then KP4 and KD1 (the GUI follows the API and the JSON).
5. KP9 together with KD1 (c), if chosen.
