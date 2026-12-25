---
title: "glgrib shell, scripts and bindings: fixes"
subtitle: "branch shell-fixes"
date: 2026-12-25
---

# Summary

This branch fixes the problems of `SHELL.pdf` that need no decision, with proposals HP1 to HP6,
HP8, HP10, HP11, HP12 and HP13. H10 (HP7) was fixed by `windows-fixes` (W5); H12 (HP9) belongs to
`tests-fixes` (T5, T11). The decisions HD1 to HD4 are left: exit status of scripts (H13, HD3),
names and API of the bindings (H15, HD2), Tk GUI (H17, HD1), command queue (HD4).

`tools/check.sh` checks each fix (76 cases, all passing). It drives `glgrib` through pipes and a
pseudo-terminal (`tools/pty_lines.py`), GLFW on a private Xvfb display, and the Python and Perl
modules built from the tree.

| # | Problem | Status | How |
|---|-------------------------|---------------|-------------------------------------|
| H1 | malformed arguments crash glgrib | fixed | command table: argument count checked, numbers checked, `Error: COMMAND: message`; missing script: message before any thread (status 1 with `windows-fixes` W7) |
| H2 | `goto N` past the last point hangs | fixed | index checked against the number of points; vectors use the norm |
| H2 | `goto max` on a missing value | left for `fields-fixes` (F8) | |
| H3 | bindings outside `start`/`stop` crash | fixed | errors (`RuntimeError`, `croak`); `stop` when stopped does nothing; `start` fails on wrong options |
| H4 | bindings with GLFW after the window is closed | fixed | ignored commands return nothing; `start` opens a new window; errors of the render thread go to `start` (condition variable) |
| H5 | 21 MiB kept by each `start`/`stop` | fixed | `~WindowSet` deletes its windows |
| H6 | no exit when the last window closes | fixed | readline callback interface and `poll`, 100 ms |
| H7 | synchronous `snapshot` without `Scene::update` | fixed | `update` before rendering |
| H8 | `snapshot` ignores `--render.offscreen.format` | fixed | used by default; `snapshot [FORMAT]` |
| H9 | `clone`, `close`, `clear` done later; `window N` accepts any id | fixed | the shell waits for the main thread, or runs `runShell` when synchronous; unknown id: error |
| H10 | main thread outside the shell lock | fixed in `windows-fixes` (W5) | here only `ShellInterpreter::stop` no longer returns with the lock held |
| H11 | `set --field[i].path` keeps the old preferences | fixed | options not given by the user reset before the new field is created |
| H12 | no test of the shell | left for `tests-fixes` (T5, T11) | `tools/check.sh` covers H1 to H9 meanwhile |
| H13 | silent errors, undocumented commands | fixed but the exit status (HD3) | errors printed; `help` lists the commands; `list` errors; `--shell.script` shown, implies `--shell.on`; man page and `share/doc/glgrib/SCRIPTING.md` |
| H14 | completion, history | fixed | commands, `help`, `json`, leading blanks, `+diff`, `+base`; `~/.glGribHistory`, 1,000 lines, terminal only |
| H15 | bindings API | left (HD2) | |
| H16 | paths and packaging | fixed | `tk.sh`, Perl test prefix, Python paths, `PREREQ_PM`, README; `egl.pl` removed |
| H17 | Tk GUI | left (HD1) | |
| H18 | code | fixed | table instead of the macro, unused members and includes removed, no busy wait, mode decided in `start` |

# Changes

## Command table (H1, H13, H18)

The 14 `glGribShellIfCommand` lines are replaced by `Shell::getCommands ()`: name, minimum and
maximum number of arguments, syntax, description, a `wait` flag (`sleep`: lock and context
released), a `deferred` flag (`clone`, `close`, `clear`) and the `do_` and `process_` members.
`Shell::execute`:

- clears the result list first, so that a failed or ignored command returns nothing;
- throws `Unknown command foo (help lists the commands)`, or `sleep: wrong number of arguments;
  usage : sleep SECONDS`;
- turns the exceptions of a command into `COMMAND: message` (`sleep: 'abc' is not an integer`);
- relocks after a `wait` command even when it fails.

Numbers are read by `toInt` and `toFloat`, which reject trailing characters (`goto 12x`) and, for
`sleep`, negative times. `window N` with an unknown id is an error and keeps the current window.
`list` of a missing file, of a directory or of a file without fields is an error. `goto` without
field and `pick` without geopoints are errors instead of doing nothing.

`ShellRegular` prints `Error: ...` on stderr and goes on with the next line. A script that does not
exist is detected in `ShellRegular::start`, before the shell thread starts, so that the exception
reaches `main`; `main` catches it once `windows-fixes` (W7) is merged (status 1); on this branch alone
it still aborts, with the message `Cannot open script FILE`. The exit status after a failed command
is decision HD3: unchanged (0).

`help` without argument lists the commands; `help COMMAND` gives one syntax; `help PREFIX` the
options as before; an argument that is neither is an error. `--shell.script` is shown by
`--help-long` and implies `--shell.on`, so `glgrib --shell.script FILE` runs the script. The man
page (`glgrib --pod`) has a section `SHELL COMMANDS` generated from the table, and
`share/doc/glgrib/SCRIPTING.md` documents the shell, the commands, a script and the Python and Perl
modules.

Removed: the 7 `process_` members never overridden, the readline includes of `Shell.cc`, the dead
`closed ()` test of `runInt`. The copy constructors of the singletons are deleted.

## goto (H2)

An index outside `[0, number of points)` is an error:
`goto: grid point 99999999 out of range (0 to 4095)`. `goto min` and `goto max` use the first
values of the field, which are the norm for vectors, streamlines and particles; a field without
values (`no_value_pointer.on`) is an error. Skipping the missing values in `goto max` is left to
`fields-fixes` (F8, owner), which changes the same lines.

## Bindings lifecycle (H3, H4, H5, H10)

`ShellInterpreter::execute` handles `start` and `stop` itself:

| Call | Before | After |
|---|---|---|
| command before `start` or after `stop` | segmentation fault | `RuntimeError: set: not started (call start first)` |
| `stop` twice | segmentation fault | nothing |
| `start` twice | abort | `RuntimeError: start: already started (call stop first)` |
| `start (..., '--foo')` | message, starts anyway | `RuntimeError: start: wrong options` |
| `sleep ()` | segmentation fault | `RuntimeError: sleep: wrong number of arguments...` |
| command after Escape (GLFW) | result of the previous command | nothing (`[]`) |
| `start` after Escape or `stop` | ignored | new window |
| error in the render thread (`--review.on` without path) | abort | `RuntimeError` raised by `start` |

The render thread signals the end of its start, or its exception, with a condition variable
instead of `while (! hasstarted);`. Once its window set is empty, it deletes it under the shell
lock and marks the shell closed; the next `start` or `stop` joins it. `stop` no longer returns
early with the lock held (H10). Python converts `std::exception` to `RuntimeError`; Perl `croak`s
with the message, after the C++ objects of the call are destroyed. The Perl `_method_` without a
command does nothing (it read `args[0]` of an empty list).

`WindowSet::~WindowSet` deletes its windows. Twelve `start`/`stop` cycles with the t1798 field
now keep the resident memory between 100 and 145 MiB; before, it grew by 21 MiB per cycle.

GLFW errors (`--render.opengl.version 9.9`) still abort in the GLFW error callback: that is W7,
fixed in `windows-fixes`.

## Exit when the windows are gone (H6)

`ShellRegular::readLine` uses readline's callback interface (`rl_callback_handler_install`,
`rl_callback_read_char`) with `poll` and a timeout of 100 ms, and returns as soon as the window set
is empty. In synchronous mode, `runShell` runs right after `clone`, `close` and `clear`, so the
closed window is erased at once. All four cases of the report now exit with status 0 within a
second: GLFW `close`, EGL `close`, GLFW offscreen window after its frames, Escape.

## Snapshot (H7, H8)

In synchronous mode (EGL, bindings offscreen), `snapshot` calls `Render::update` (that is
`Scene::update`) before rendering, as the offscreen frames do. The title, the colour bar and the
date are now those of the current options and field: the snapshot after `set --colorbar.on
--scene.title.on` is identical to the image of the same options on the command line (0 pixels
differ, 209 before). In interactive mode the last frame is already up to date and nothing changes.

`snapshot` writes `--render.offscreen.format` (default `snapshot_%N.png`, so nothing changes by
default), or the format given: `snapshot sub/t850_%N.png`. `%N` is the number of the image of the
window (it skips existing files), `%D` the date, `%F` the field.

## Window commands that complete (H9)

`clone`, `close` and `clear` are `deferred` in the table. After them, `Shell::complete`:

- in synchronous mode (EGL, bindings offscreen), calls `WindowSet::runShell (this, false)`, so
  the window is cloned or closed before the next command; `clone` now works in the bindings
  offscreen (`window ()` returns `['0', '1']`);
- in interactive mode, releases the shell lock and the context and waits until the main thread
  has done two passes of `runShell` (`WindowSet::waitPasses`, a counter and a condition variable;
  it returns when the main loop ends).

With GLFW, `clone`, `window 1`, `set --grid.on` now acts on the new window, and `window` lists both
windows at once, as with EGL.

## Preferences follow the path (H11)

When `set` changes `--field[i].path`, the options of that field are rebuilt from the defaults
plus the options the user gave (the `seen` set of the field: command line and earlier `set`),
before the field is created. The preferences of `glGrib.db` for the new field then apply. After
`Z.grb`, `set --field[0].path t850.grb` gives `default` on 233.3..304.6 K, as on the command line;
a palette or scale given by the user is kept (Figure 1, which also shows the colour bar of H7).

![Z.grb, then `set --field[0].path t850.grb` and `snapshot` with `--colorbar.on`, EGL: before (left, topo palette 0..8000 of Z, colour bar of Z), after (right, t850 with its own palette and colour bar).](fig/fixes/h7_h11.png)

## Completion and history (H14)

The first word completes to a command name (`sna` gives `snapshot`); after `set`, `get`, `json` and
`help` the word completes to an option name, leading blanks allowed; `get` and `json` also complete
`+diff` and `+base`; after other commands, file names (`list`, `resolve`, `snapshot`). The history
is `~/.glGribHistory`, limited to 1,000 lines (`stifle_history`, `history_truncate_file`), and is
read and written only when stdin is a terminal.

## Paths and packaging (H16)

- `src/glGribTk/tk.sh` loads `../perl5/glfw`.
- `src/perl5/glfw/t/*.t` set `GLGRIB_PREFIX=$Bin/../../../..`, the top of the tree;
  `t/offline.t` passes with the module of the tree.
- `glGribField.py` finds the test data from its own location; `setup.py` uses an absolute top.
- `src/glGribTk/Makefile.PL` requires `glGrib::glfw` and `DBI`.
- `src/glGribTk/README` describes glgrib-tk.
- `src/perl5/egl.pl` is removed (nothing used it since the single build).

The old `setup.py`, `Makefile.PL` and `makefile` files are kept: the top `makefile` still builds
the Perl module with them, so CMake is not the only build.

# Checks

`share/doc/shell/tools/check.sh` (run from the top of the tree, after the build) prints `ok` or
`FAILED` for each case and the number of failures: 76 cases, 0 failures. It sets `HOME` to its work
directory, so that the history tests do not touch the user's history.

| # | Cases |
|---|---|
| H1 | 9 malformed commands: error, next command runs, status 0; missing script message |
| H2 | `goto 99999999`, `goto -1`: error, no hang; last point; `goto max` on a vector field |
| H3 | Python: 7 cases of the table, recovery after an error; Perl: `croak`, start/get/stop |
| H4 | GLFW: Escape, then `get` returns `[]`, `start` opens a window, `stop` and `start`; error of the render thread |
| H5 | RSS after 12 cycles within 40 MiB of the RSS after 4 |
| H6 | GLFW `close`, EGL `close`, offscreen frames, Escape; end of input |
| H7 | snapshot identical to the command line (title, colour bar), and after a new path |
| H8 | `--render.offscreen.format`, `snapshot FORMAT`, subdirectory |
| H9 | GLFW `clone`/`window 1`/`set`; `close`; `window 5`; bindings offscreen `clone` |
| H11 | preferences of the new field; user options kept |
| H13 | unknown command, `help` (14 commands), `help goto`, `help PREFIX`, unknown prefix, `list` errors, script without `--shell.on`, `--help-long`, man page, SCRIPTING.md |
| H14 | completion of `help`, `json`, leading blank, commands, `+diff`; history file, truncation, pipe |
| H16 | 8 path and packaging cases, `t/offline.t` |
| H18 | removed members, readline, busy wait, Perl `_method_` without command |

`tools/run.sh` (the reproduction script of the report) now shows every case of H1 to H9, H11, H13
and H14 fixed, but the abort of H1 (missing script, W7) and of H4 (GLFW error callback, W7).

# Rendering

All 207 tests were rendered with the branch (EGL, `renderall.sh`) and compared with the render of
master (`merge-render/options-fixes`). No test failed and there is no new warning. Of the 625
frames, 530 are identical. The 95 others belong to 21 tests, all of the known run-to-run noise:
`streammotion` (wall clock), `mpihalo` (unseeded `rand`), `citylight`, `particle_stream`,
`ptypefixed` (56 pixels), `palette_values*`, `ssmigeopoint*`, `stream_*`, and 1 or 2 pixels in
`contourlabels`, `glob025verticaltke`, `isofill_level`, `joachim`, `obstrackaircraft`,
`precipeurope`, `precipfixed` and `verticaltkelevel` (multisampling). This is expected: no test of
`runtest.pl` runs the shell (H12).

No reference image was updated.

# What is left

- Decisions: HD1 (Tk GUI, H17), HD2 (binding names and API, H15), HD3 (exit status of scripts,
  H13), HD4 (command queue; HP6 is implemented here and would be replaced).
- Other topics: `goto max` on missing values (`fields-fixes`, F8); uncaught exceptions in `main`
  and GLFW errors (`windows-fixes`, W7: missing script, GLFW context failure); main-thread
  locking (`windows-fixes`, W5); tests of the shell and the bindings in `runtest.pl` and `ctest`
  (`tests-fixes`, T5 and T11).
- `set` with a wrong option prints `Failed to parse options` but is not an error for the bindings
  (no exception), as before.
