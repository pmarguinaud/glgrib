---
title: "glgrib-tk: a proposal for KD1, the shape of the GUI"
subtitle: "branch perltk-kd1 (on perltk-fixes 307856ec): working prototype, before/after screenshots"
date: 2026-12-26
---

# Summary

`PERLTK.pdf` left the shape of `glgrib-tk` to the maintainer (KD1, with H17 and K8), and
recommended option (b): a simpler window. This branch turns (b) into a concrete design and
implements it, so that the figures below are screenshots of the real GUI, before and after, for
the same tasks and the same screen sizes.

| | Before (`perltk-fixes`) | After (`perltk-kd1`) |
|---|---|---|
| Main window | 40 buttons in one column (38 blocks, `Select`, `Quit`), 1,160 pixels high | search box, 5 groups, 20 buttons, 557 pixels high |
| `Field[0]`...`[9]`, `Geopoints[0]`...`[9]` | 20 buttons | 2 rows: index selector, `Open`, the file loaded |
| `Render`, `Shell`, `Review`, `Diff` | in the list | hidden behind an `Advanced panels` box |
| On a 1,024-pixel screen | `Select` and `Quit` out of the screen (also on 1,280×1,024) | everything visible, also on 1,024×768 |
| Panels | fixed scrolled area (400×400; Field: 500×600), no mouse wheel | sized to the contents and the screen, mouse wheel, grow when `on` is ticked |
| Option names | nowhere | tooltip of each label; search box over names and descriptions |
| `Select` | always one window | `Clone` opens a copy and selects it |

All 38 blocks of glgrib keep a button (or an index of a selector), and every option keeps its
widget: the panels and the 18 widget classes are unchanged. The checks of `tools/check.sh` pass
(34 of K1 to K6 and the old scenarios, 29 new ones for KD1; the 3 of K3 skipped); `tools/tkdrive.pl` drives the
new features. The diff is 480 lines of Perl added and 34 removed in 5 files.

**For the maintainer:** accept this design (with or without the variations of the last section),
choose (a), (c) or (d) instead, or ask for changes. The README screenshots will be redone once
the shape is accepted.

\newpage

# The problem

Numbers from `perltk-fixes` (K1 to K6 fixed), with `Z.grb` loaded, on Xvfb:

- **38 blocks, 40 buttons.** The main window has one button per top-level block of the options
  (3,482 options, 311 of them blocks), then `Select` and `Quit`. 20 of the 38 are `Field[0]` to
  `Field[9]` and `Geopoints[0]` to `Geopoints[9]`: the user must know that `Field[3]` is empty.
- **1,160 pixels high.** The column is taller than a 1,024-pixel screen, so `Land`, `Review`,
  `Diff`, `Select` and `Quit` cannot be reached on a 1,280×1,024 screen, and on 1,024×768
  everything after `Grid` is lost: 11 blocks, `Select` and `Quit` (Figures 1 and 2). This is H17.
- **Panels with a fixed scrolled area.** 400×400 pixels (about 12 rows; `geopoints[i]` has 125
  options), 500×600 for the General tab of a Field panel, no scrolling for the other tabs. The
  wheel does nothing (X11 sends buttons 4 and 5, bound nowhere but in the sliders).
- **Four panels that do nothing useful.** `Render` (window size, offscreen, ...) is read when
  glgrib starts: changing `render.width` narrows the window and cuts the image. `Shell`, `Review`
  and `Diff` are other modes of glgrib.
- **No names.** The widgets show the descriptions only (`Palette name`), so the GUI cannot be
  matched with the documentation, the `Text` window or a script, and there is no search: to find
  an option among the 3,171 the user opens panels and scrolls.
- **`Select` without use.** It lists the glgrib windows, but the GUI cannot open a second one.

# The proposal

## Main window

From top to bottom (Figure 1):

1. **Find option.** A search box over the 624 option names (the 10 fields count once, as
   `field[i].palette.name`) and their descriptions; every word typed must appear. The results
   (name and description) appear under the box as one types; `Return` or a double-click opens the
   panel of the option, raises its tab, scrolls to it and lights its label in yellow for 2
   seconds. If the option is in a tab of another field type, or in a block switched off, the
   status line says so (`--field[0].contour.levels is used when --field[0].type is CONTOUR`).
   `Escape` clears the box.
2. **Groups.** `Data` (`Field`, `Geopoints`), `View` (View, Scene, Landscape, Land),
   `Map layers` (Coast, Border, Rivers, Departements, Cities, Grid, Ticks), `Decorations`
   (Colorbar, Mapscale, Arrowkey), two buttons per row. The two columns have the same width in
   every group (`-uniform` of the Tk grid), so the buttons line up from group to group. The groups
   are declared in glgrib, not in the GUI (see *Groups declared in glgrib* below); a block
   declared without a group goes to a group `Other`, so it keeps a button.
3. **Index rows.** `Field [0 ⇕] Open Z.grb`: the selector chooses the index, `Open` opens the
   panel of `field[i]`, the label shows the file loaded in it (or `(empty)`), updated after each
   `Apply`. Same for `Geopoints`.
4. **Advanced panels.** A tick box that shows the group `Advanced` (Render, Shell, Review, Diff).
   They are hidden, not removed.
5. **glgrib window.** Two buttons per row, as in the groups. `Clone` opens a copy of the glgrib window and makes the panels act on it;
   `Select` lists the windows (the selected one is marked) and switches the panels; `Quit`. The
   title shows the window selected (`glgrib-tk (window #1)`).
6. A status line for the messages of the search and of `Clone`.

Each button has a tooltip with the name of its block (`--grid`).

## Groups declared in glgrib

The GUI has always been driven by the JSON output of glgrib's options (shell command `json`),
which keeps its maintenance low: a new option appears in its panel with no change to the Perl
code. To keep it so, the groups of the main window are declared with the blocks themselves, in
`Options::traverse` (`include/glGrib/Options.h`):

```cpp
INCLUDE_G (coast,        Map layers,  Coastlines);
INCLUDE_G (border,       Map layers,  Borders);
INCLUDE_G (colorbar,     Decorations, Colour bar);
INCLUDE_G (render,       Advanced,    Window and rendering: read when glgrib starts);
BLOC_G    (review,       Advanced,    Review mode: the fields of a file one after the other);
```

- `INCLUDE_G` (and `INCLUDE_GH` for the hidden `field[1]` to `field[9]`) declares a block entry
  for each top-level block, with a description and a group; `BLOC_G` does it for `review` and
  `diff`, which are plain options. The lines are ordered by group: the order of the groups and of
  the buttons is the order of `Options.h`; `Advanced` is shown last, behind its tick box.
- In the JSON, these entries carry the group as a fifth element:
  `["--coast", "BLOCK", "Coastlines", "", "Map layers"]`. Other entries keep their four
  elements, so a reader of four elements is not affected.
- The GUI reads the groups from the JSON (`@Tk::glGrib::BLOCKS`, filled by `base`); it contains
  no list of block names. The tooltip of a button shows the block's description
  (`--coast: Coastlines`).
- Adding a block to glgrib: one `INCLUDE_G` line gives it its button in its group; without a group
  it goes to `Other`.

## Panels

- The scrolled area takes the size of its contents, within the height of the screen (screen
  minus 160 pixels; minus 200 for the Field panel with its tabs). A block that is switched off
  shows only its `on` box, and the panel grows when the box is ticked.
- Every tab of a Field panel is scrolled, as the General tab was.
- The mouse wheel scrolls the panel from any widget in it, except the sliders (`SCALE`), which
  keep the wheel for their value.
- The label of every option has its name as a tooltip (`--field[0].palette.name`), and the title
  of every sub-block its block name.
- Nothing else changes: `Apply`, `Text`, `Reload`, `Clear`, `Close`, the widgets, the pickers.

# Before and after

Screenshots of Xvfb, 1,280×1,024 and 1,024×768, without a window manager (so no title bars),
glgrib started with `--field[0].path share/glgrib/testdata/t1798/Z.grb --coast.on` and its window
placed at the bottom right. "Before" is `perltk-fixes`; `master` differs only by the Field panel
(no tabs, Figure 4). Same scenario (`tkdrive.pl shots`) for both, with the Tk modules of each
branch.

![Main window on a 1,280×1,024 screen. Before: 40 buttons, 1,160 pixels, cut by the screen (`Land` to `Quit` below). After: 20 buttons in two columns of the same width, 557 pixels; on the right, with `Advanced panels` ticked (643 pixels).](fig/kd1_main.png){width=85%}

![1,024×768 screen just after the start. Before: the main window is cut at `Grid`; 11 blocks, `Select` and `Quit` out of reach. After: everything visible, the glgrib window beside it.](fig/kd1_small.png)

![Opening `field[0]` and choosing the palette `Blues` (Apply), 1,280×1,024. Before: tabs (K1), 500×600 area. After: the area goes down to the bottom of the screen (about 40 % more rows), the label of the palette lit as when the panel is reached by the search.](fig/kd1_field.png)

![The same on master (top left of the screen): a 400×400 area, no tabs (K1).](fig/kd1_field_master.png){width=45%}

![The same on 1,024×768: the panel fits the screen in both cases (702 pixels); after, it is placed against the right edge because it is wider than what remains beside the main window.](fig/kd1_field_small.png)

![`geopoints[0]` with `on` ticked. Before: 400×400 area, 12 rows visible of 125 options. After: the panel grows down to the bottom of the screen.](fig/kd1_geopoints.png)

![Finding the option that turns on the contour labels. Before: the user must know that it is in the Contour tab, and recognise it by its description. After: typing `contour labels` lists the options of the contour labels; a double-click on `field[i].contour.labels.on` opens the panel of `field[0]`, raises the Contour tab and lights `Enable labels`.](fig/kd1_search.png)

\newpage

# What changes for the user

- One window that fits any screen, with the panels grouped by what they are for.
- Fields and geopoints by index, with the file loaded in each visible at a glance.
- The search: the way to reach one of the 3,171 options without knowing its panel, and to learn
  the names used on the command line, in the `Text` window and in scripts (also in the tooltips).
- The wheel and taller panels: on a 1,024-pixel screen the scrolled area of a Field panel goes
  from 600 to about 820 pixels, that of `geopoints[i]` from 400 to about 860.
- `Render`, `Shell`, `Review` and `Diff` need a tick of `Advanced panels`.
- `Clone` and `Select` work together: two windows with different settings side by side.

Scripts and command lines do not change: `glgrib-tk` takes the same options, and the bindings
are untouched.

# What was not changed, and why

- **Apply stays.** Applying on each change was considered: each command waits for a frame, and
  `Apply` makes three (K9); in software rendering that is 1.5 s per change with a large field,
  so a slider or typing in an entry would lag. A cheaper variation is listed below.
- **The widget classes** (18 classes, string-`eval` generator): unchanged, this is option (c).
  The only changes in them: `glGribLIST` binds the wheel in the elements it adds, and the Field
  panel scrolls every tab and knows the tab of an option (`tabOf`).
- **Choices and ranges** (K7): free-text entries stay free text until the JSON carries the
  accepted values (KP4).
- **Unset minima and maxima** shown as `3.4028235e+38`, the `.` buttons of lists, the palette
  picker without names: small K8 items, independent of the shape; they can follow.
- **`Render` still changes the window** when applied (K8): it is hidden, not fixed; making those
  options read-only once glgrib runs belongs to the shell (H17).
- **README screenshots** (`share/doc/glgrib/perltk/tk1.png`, `tk2.png`, from 2022): to be
  replaced once the shape is accepted.
- **Geometry.** The main window is placed at `+0+0` as before; the panels are placed by the
  window manager.

# Size and effort

| File | Change |
|---|---|
| `glGribMainWindow.pm` | rewritten: groups from the JSON, index rows, search, advanced, clone, status (148 → 453 lines) |
| `glGrib.pm` | +114 lines: tooltips, wheel, `fitPane`, `showWidget`, `@BLOCKS` |
| `Options.h`, `Options.cc` | `INCLUDE_G`, `INCLUDE_GH`, `BLOC_G`; group and description of the top-level blocks; group in the JSON (+50 lines) |
| `glGribField.pm` | +30 lines: every tab scrolled, size to the screen, `tabOf` |
| `glGrib_Panel.pm`, `glGribLIST.pm` | +10 lines: size, grow with `on`, wheel in new list elements |
| `tools/tkdrive.pl` | scenarios `kd1` and `shots`; panels placed within the screen |
| `tools/check.sh`, `tools/run.sh` | 29 KD1 checks on two screen sizes; `SCREEN` for Xvfb |

In all, 480 lines added and 34 removed in the Tk modules; uses only Perl/Tk modules already
required (`Tk::Balloon`, `Tk::LabFrame`, `Tk::Spinbox`). About a day of work with the checks; a
final version (variations chosen, README, man page `glgrib-tk.1p` updated) is half a day more.

# Checks

`tools/check.sh OUTDIR` now also runs the scenario `kd1` twice, on `:367` (1,280×1,024 here) and
on a second Xvfb `:368` at 1,024×768 (`DISPLAY_TK2`). `kd1` uses real clicks (`xdotool`) for the
`Render` button of the advanced group and the `Open` button of an index row, and types the
search with `xdotool type`.

| Check | Result |
|---|---|
| 1,280×1,024: main window under 600 pixels high | ok (557 < 600) |
| 1,280×1,024: field panel within the screen | ok (926 < 1024) |
| 1,280×1,024: scenario without error | ok |
| 1,024×768: main window under 600 pixels high | ok (557 < 600) |
| 1,024×768: field panel within the screen | ok (702 < 768) |
| 1,024×768: scenario without error | ok |
| 20 buttons in the main window instead of 40 | ok |
| groups of panels | ok |
| every block reachable | ok |
| advanced panels hidden at start | ok |
| advanced panels shown by the toggle | ok |
| render panel opened from the advanced group | ok |
| advanced panels hidden again | ok |
| index selector: field 1, no file | ok |
| index selector: Open opens field[1] | ok |
| index selector: file shown after Apply | ok |
| index selector: back to field 0 | ok |
| search typed: palette name | ok |
| search result opens the panel at the option | ok |
| search: option of another field type | ok |
| search: option of a block switched off | ok |
| search: option shown once its block is on | ok |
| search: nothing found | ok |
| search: results hidden when the box is cleared | ok |
| mouse wheel scrolls a panel (4 wheel steps on the palette label) | ok (yview 0.000 → 0.093) |
| option name as tooltip | ok |
| Clone opens window 1 and selects it | ok |
| panels act on the copy | ok |
| the first window is unchanged | ok |

The 34 other checks (K1, K2, K4 to K6, `panels`, `clicks`, `quit`, `wmclose`) still pass: 63
checks, 0 failures. The `clicks` and `panels` scenarios now place a panel so that it stays within
the screen (the Grid panel is wider than before, and was partly off a 1,280-pixel screen at
x = 820). The 3 checks of K3 are skipped: they need a `palette-fixes` tree with its module
(`PF_TREE`, `PF_GLFWDIR`), and the module of the main tree no longer loads against its rebuilt
library (`malloc(): unaligned fastbin chunk`); nothing of K3 changed here. With the Tk modules of
`perltk-fixes` (`TKLIB`), `kd1` logs a main window of 114×1,160 pixels with 40 buttons and no
group, and 10 of its 11 steps fail: of the 29 KD1 checks only "every block reachable" passes.

# Alternatives

- **(a) As now**, with the fixes of `perltk-fixes`. No work, but H17 stays: `Quit` is out of
  reach on most laptop screens, and the GUI keeps 20 buttons for mostly empty blocks.
- **(c) As (b), and replace the 18 type classes** and the string-`eval` generator by about six
  plain widgets driven by the options JSON, with KP4 (choices and ranges in the JSON): about 900
  lines instead of 2,500, same look as this prototype. Worth it only if more GUI work is planned;
  this prototype does not prevent it (the main window and the helpers of `glGrib.pm` would stay).
- **(d) Drop `glgrib-tk`** and keep the bindings. Removes Perl/Tk, Image::Magick, DBI and JSON
  from the dependencies and one package; loses the only GUI over the 3,482 options.

**Recommendation:** (b) as prototyped here, then (c) later only if the GUI keeps growing.

# Decisions for the maintainer

1. **Accept the design** (main window, panels), or choose (a), (c) or (d).
2. **Variations**, each a small change of the prototype:
    - groups: names and members (for instance `Land` and `Landscape` with the map layers;
      `Cities` in `Decorations`);
    - `Advanced panels`: hidden by default (as here), shown by default, or a menu;
    - apply on change for check boxes and menus only (one command each), keeping `Apply` for
      entries;
    - index rows: a spin box (as here) or a menu listing `0 Z.grb`, `1 (empty)`... (one `get`
      per index at each opening);
    - `Clone` selects the copy (as here) or leaves the panels on the original;
    - the search over names and descriptions (as here) or names only.
3. **README and man page**: new screenshots and text once the shape is accepted.
