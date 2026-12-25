---
title: "glgrib Perl bindings and Perl/Tk GUI: fixes K1 to K6"
subtitle: "branch perltk-fixes (perltk-report, on shell-fixes e6b76238)"
date: 2026-12-25
---

# Summary

This branch fixes the six bugs of `PERLTK.pdf`, K1 to K6, with proposals KP1, KP2 (the part on
the closed window) and KP3. Each fix is one commit (K1 has a second one, for the Geopoints
panels). `tools/check.sh` checks them with the
scenarios of `tools/tkdrive.pl`, extended for the fixes, on Xvfb: 37 checks pass on the
branch, and 25 of them fail with the code of `perltk-report`.

| # | Before | After | Where |
|---|---|---|---|
| K1 | Field panels: all 158 options in one list; no `PARTICLE` nor `VERTICAL` | a General tab and one tab per type, only the tab of the current type enabled; 7 types | `glGrib.pm` (1 line), `glGribField.pm` |
| K2 | lists set by `Reload`, `Clear`, `Text`, `Select` come out empty; the next `Apply` is refused | lists keep their values | `glGribLIST.pm` (2 lines) |
| K3 | an option type unknown to the GUI kills its panel (`FORMAT` of `palette-fixes`: Colorbar) | a string entry (a list of strings for `...-LIST`) | `glGrib.pm` |
| K4 | a refused value is printed on stderr; the widget goes back without a word | a dialog shows glgrib's message; the panel shows the values glgrib uses | C++ `set` result, `glfw.pm`, `glGrib.pm`, `glGrib_Entity.pm` |
| K5 | after Escape, every button dies in `decode_json` | a dialog offers *Restart* or *Quit*; no Perl error | `glGrib.pm`, `glGrib_Entity.pm`, `glGribMainWindow.pm`, pickers |
| K6 | the colour picker turns `#00000000` into `#000000ff`; no alpha | alpha kept, `A (opacity)` slider | `glGribColorPicker.pm`, `glGribCOLOR.pm` |

**Interface choice to revisit with KD2.** For K4 the bindings must know that glgrib refused the
options. The smallest change chosen here: the shell command `set` now has a result, glgrib's
message when the options are refused (nothing else changes: nothing is applied, the message is
still printed on stderr), and the Perl method `set` returns it. It returns nothing when the
options are accepted, as before. A script that ignores the value of `set` behaves as before; the
shell and the Python module ignore the result of `set`, so they behave as before too. KD2 (b) may
replace this by a `croak` under new names; the GUI would then catch it in one place,
`Tk::glGrib::set`.

The rendering code is not changed. The C++ change is in the option parser and in `Shell::do_set`
only; all 207 tests were rendered with the branch and compared with `shell-decisions` (section
"Render comparison"): no image changes beyond the known run-to-run noise.

# Changes

## K1: Field panels with their tabs, PARTICLE and VERTICAL

`Tk::glGrib::create` looks for the class of a block under `'glGrib' . ucfirst ($name)` again, as
before the rename of the module to `glGrib::glfw` (2010c33c, 2022). For `field[i]` that is
`Tk::glGribField`: a *General* tab, and one tab per field type, only the tab of the current type
enabled. `@Tk::glGribField::TYPE`, which gives both the tabs and the radio buttons of the type,
has `particle` and `vertical` added, so a field of type `PARTICLE` enables its tab, and its
`particle` block is no longer in the General tab.

The corrected prefix also gave `Tk::glGribField` to the leaf `--geopoints[i].field` (an INTEGER),
and the ten Geopoints panels failed (found by the `panels` scenario; the scratch patch of the
report had missed it). The class named after a block is now looked for only for a panel opened
from the main window, which is the only use of `Tk::glGribField` (second K1 commit).

![Field panel after K1, type PARTICLE: its tab enabled, the others greyed out.](fig/fixes_field.png){width=70%}

## K2: lists

`Tk::glGribLIST::set` wrote each value into `$e->cget ('-textvariable')`, where `$e` is the
element widget, a Frame without that option. It now calls `$e->set ($value->[$i])`, which every
element class has. `Reload` (after a change made by the Text window, another panel or `Select`),
`Clear` and the `Reload` that ends `Apply` now fill the lists; contour levels and paths set by
the GUI are applied, and a later `Apply` is no longer refused for empty elements.

## K3: option types unknown to the GUI

When a leaf's type has no `Tk::glGrib<TYPE>` class, `create` and `eqOptions` now use the STRING
class, or STRINGLIST for a type whose name ends in `LIST` (`Tk::glGrib::unknownType`). With
`palette-fixes` (PR #40), `--colorbar.format` (type `FORMAT`) is a plain entry, the Colorbar panel
opens, and the format and the colour bar can be changed from the GUI. The check uses a
`glGrib::glfw` built against the library of `palette-fixes`, with the Tk modules of this branch.

![Colorbar panel with the library of palette-fixes: `Format (printf) of the numbers` is an entry.](fig/fixes_format.png){width=60%}

## K4: refused values

- **C++.** `OptionsParser::parse` keeps the message of the error that made it fail
  (`getError`). `Shell::do_set` puts that message in the result of the command when the options
  are refused. It was empty before, and is still empty when they are accepted. The shell prints
  no result for `set`, and the Python module's `set` returns `None` whatever the result (checked
  with a module built from this branch: `None` for a refused and for an accepted value).
- **Perl bindings.** In `glfw.pm`, `set` now returns the result of the command (the flag that
  `get` and `json` already have): nothing, or the message. The POD says so. `glfw.xs` is
  unchanged: `_method_` already returns the result list when asked.

  ```perl
  my ($error) = 'glGrib::glfw'->set ('--view.fov', 'abc');
  # Option --view.fov : `abc' is not a valid ANGLE (not a number, or out of the range of floats)
  ```
- **GUI.** `Tk::glGrib::set` sends the options and shows the message in a dialog (`Tk::Dialog`)
  when they are refused. `Apply` and the `Apply` of the Text window use it. `Apply` then calls
  `Reload` as before, which puts back the values glgrib uses: the panel and glgrib agree, and
  the dialog says that nothing was changed (glgrib refuses the whole `set`, so the other changes
  of the same `Apply` are not applied either).

![A wrong field of view: the dialog (the View panel still shows `abc`; after OK it shows 20 again).](fig/fixes_refused.png){width=70%}

A file that cannot be read is not a refused option: glgrib accepts the path and prints `Cannot
load field` when it loads it. That message still goes to stdout only (left, see the end).

## K5: closed glgrib window

The GUI reads glgrib through `Tk::glGrib::getJson`, which returns nothing when `json` gives
nothing back, that is when the glgrib window is closed. Then `Tk::glGrib::closed` opens a
dialog:

- *Restart* closes the panels (their values belong to the old window) and calls `start` with the
  options given to `glgrib-tk`, which opens a new window (H4);
- *Quit* leaves `glgrib-tk` (status 0);
- closing the dialog with the window manager does nothing; the next button asks again.

`getOptions` (Apply, Reload, Clear, Text) and `createPanel` use `getJson` and stop when it returns
nothing. `Select` checks that `window` lists a window, and the palette and colour database pickers
check that `resolve` found `glGrib.db`. No Perl error is left on stderr in the scenario.

![After Escape in the glgrib window, a button of the GUI: Restart or Quit.](fig/fixes_closed.png){width=55%}

## K6: alpha in the colour picker

- `glGribColorPicker` reads `#rrggbb` or `#rrggbbaa` in any case (opaque without alpha), has an
  `A (opacity)` slider from 0 to 255, and returns `#rrggbbaa`. The preview stays opaque, as Tk
  colours have no alpha. The transparent `#00000000` of a text background stays transparent after
  a pick.
- The H, S and V sliders start from the colour given (they started at 0).
- The colour button shows colours written in upper case.
- A picker closed by the window manager leaves the colour as it was, instead of calling `destroy`
  on a dead widget.

![Colour picker with the A slider.](fig/fixes_alpha.png){width=35%}

\newpage

# Checks

`tools/check.sh OUTDIR` runs the scenarios `field`, `values`, `lists`, `errors`, `pickers` (and
`format` when `PF_TREE` and `PF_GLFWDIR` point to a `palette-fixes` tree and its module) and greps
their logs; then it runs `panels`, `clicks`, `quit` and `wmclose`. A scenario is *clean* when it
ends with status 0, without a Perl error in a step or a Tk callback, and without a Perl error on
stderr. The scenarios added or extended in `tkdrive.pl`:

- `field`: logs the state of the tabs and the choices of the type after `PARTICLE` and `VERTICAL`;
- `format` (new): the Colorbar panel, the `FORMAT` widget, colour bar on with format `%.1f`;
- `errors`: answers the dialogs from a timer and logs their text; a wrong angle, a wrong integer
  with a good change in the same Apply, an unknown palette, a wrong option in the Text window; then
  Escape, a panel, *Restart*, grid on in the new window, Escape again, Apply, *Quit*;
- `pickers`: alpha 128 with the A slider, and an upper case colour.

`tkdrive.pl` now lets Tk's `exit` through (it was caught as a step error), and finds the glgrib
window of any number for Escape.

Results on the branch, and with the Tk modules and `glGrib::glfw` of `perltk-report` (built against
the library of the branch: `TKLIB` and `GLFWDIR`). With the old code, the checks that pass are those
that do not depend on a fix: the scenario ends normally, glgrib keeps its value; `exit 0` is that
of the last step.

| Check | perltk-report | branch |
|---|---|---|
| K1 field[0] panel of class Tk::glGribField | FAILED | ok |
| K1 field types with PARTICLE and VERTICAL | FAILED | ok |
| K1 type PARTICLE enables its tab only | FAILED | ok |
| K1 type VERTICAL enables its tab only | FAILED | ok |
| K1 field scenario without error | FAILED | ok |
| K2 contour levels set by the GUI applied | FAILED | ok |
| K2 field[1].path set by the GUI applied | FAILED | ok |
| K2 list changed elsewhere, then Reload | FAILED | ok |
| K2 next Apply not refused | FAILED | ok |
| K2 values scenario without error | ok | ok |
| K2 lists scenario without error | ok | ok |
| K3 colorbar.format (FORMAT) gets a string entry | FAILED | ok |
| K3 colour bar on and format applied | FAILED | ok |
| K3 format scenario without error | FAILED | ok |
| K4 set returns the error when refused, nothing when accepted | FAILED | ok |
| K4 dialog for a wrong angle | FAILED | ok |
| K4 widget back to the value of glgrib | ok | ok |
| K4 dialog for a wrong integer with a good change | FAILED | ok |
| K4 nothing changed, widgets consistent | ok | ok |
| K4 dialog for an unknown palette | FAILED | ok |
| K4 dialog for a wrong option in the Text window | FAILED | ok |
| K5 dialog when the glgrib window is closed | FAILED | ok |
| K5 Restart: grid on applied to the new window | FAILED | ok |
| K5 closed again: Quit | FAILED | ok |
| K5 Quit exits with status 0 | ok | ok |
| K5 errors scenario without Perl error | FAILED | ok |
| K6 transparent colour kept by the picker | FAILED | ok |
| K6 alpha set with the A slider | FAILED | ok |
| K6 alpha applied | FAILED | ok |
| K6 button shows an upper case colour | FAILED | ok |
| K6 pickers scenario without error | ok | ok |
| panels: 38 panels opened | ok | ok |
| panels scenario without error | ok | ok |
| clicks: grid on by real clicks | ok | ok |
| clicks scenario without error | ok | ok |
| quit scenario without error | ok | ok |
| wmclose scenario without error | ok | ok |

The Perl module was rebuilt from scratch (`make clean`, then `make`) against the library of the
branch; `make test` passes on Xvfb (`DISPLAY=:367`). The scenario `leak` (timings and memory)
gives the same as in the report: about 0.5 s per command with `Z.grb` in software, and about 300 kB more per opening of the `field[0]` panel.

# Render comparison

The C++ change touches only the option parser (`OptionsParser::getError`) and `Shell::do_set`
(the result of a refused `set`). All 207 tests of `runtest.pl` were rendered with the branch
(`merge-render/perltk-fixes`) and compared with `merge-render/shell-decisions`: no test failed; 84 of 626 frames differ, in 20 tests, all of the known noise: citylight, mpihalo, palette_values, palette_values_grad, particle_stream, ptypefixed, `ssmigeopoint*`, `stream_*`, streammotion, and 1 to 12 pixels in contourlabels, isofill_level, obskmglobe, obsombmodel, obstrackaircraft, obstrackbuoy, precipeurope, precipfixed. No
reference image changes.

# What is left

- **From K4.** A field that cannot be loaded (`Cannot load field` on stdout) is not reported to
  the GUI: glgrib accepts the path and fails later, inside the setter. Reporting it would need a
  status from the field setters, and belongs with KD2.
- **From K6.** The colour database picker returns the colour of the table as it is.
- **K7** choices (hard-coded menus, accepted values and ranges not in the JSON; the field types
  are now complete), **K8** layout and use (H17), **K9** speed and resources, **K10** bindings API,
  **K11** build, tests and packaging (the stale XS module), **K12** code quality (including the
  `die` with a `Dumper` dump in `eqOptions`/`setOptions`, the rest of KP2).
- **Proposals** KP4 to KP10, unchanged.
- **Decisions** KD1 (shape of the GUI), KD2 (bindings API and errors of `set`: the result of `set`
  chosen here may be replaced), KD3 (MakeMaker build).
- **README screenshots.** Still from 2022; they show the Field tabs again after K1, but also one
  Geopoints button and palette `cold_hot_temp`. New screenshots belong with KD1 (b).
