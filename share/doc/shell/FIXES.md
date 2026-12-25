---
title: "glgrib shell, scripts and bindings: fixes"
subtitle: "branch shell-fixes"
date: 2026-12-25
---

# Summary

This branch fixes the problems of `SHELL.pdf` that need no decision, with proposals HP1 to HP6,
HP8, HP10, HP11, HP12 and HP13. H10 (HP7) was fixed by `windows-fixes` (W5); H12 (HP9) belongs to
`tests-fixes` (T5, T11). The decisions HD3 (exit status of scripts, H13) and HD4 (command queue, H9, H10) are implemented
afterwards (section *Decisions HD3 and HD4*); HD1 (Tk GUI, H17) and HD2 (names and API of the
bindings, H15) are deferred.

`tools/check.sh` checks each fix (76 cases, all passing; 97 with the checks of HD3 and HD4). It drives `glgrib` through pipes and a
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
| H9 | `clone`, `close`, `clear` done later; `window N` accepts any id | fixed | the main thread runs the commands (HD4), or `runShell` when synchronous; unknown id: error |
| H10 | main thread outside the shell lock | fixed (HD4) | the shell thread no longer touches the windows; `windows-fixes` (W5) also fixed it |
| H11 | `set --field[i].path` keeps the old preferences | fixed | options not given by the user reset before the new field is created |
| H12 | no test of the shell | left for `tests-fixes` (T5, T11) | `tools/check.sh` covers H1 to H9 meanwhile |
| H13 | silent errors, undocumented commands | fixed, exit status by HD3 | errors printed; `help` lists the commands; `list` errors; `--shell.script` shown, implies `--shell.on`; man page and `share/doc/glgrib/SCRIPTING.md` |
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
is that of decision HD3 (status 1, see below).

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
- in interactive mode, released the shell lock and the context and waited until the main thread
  had done two passes of `runShell` (`WindowSet::waitPasses`); this wait is replaced by the
  command queue of HD4, where the main thread runs the command and its `runShell` itself.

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

# Decisions HD3 and HD4

## HD3: errors in scripts, exit status

| Case | Before | After |
|---|---|---|
| failed command in `--shell.script` | next command, status 0 | next command, **status 1** |
| failed command read from a pipe (`glgrib --shell.on < FILE`) | next command, status 0 | next command, **status 1** |
| failed command typed at a terminal | next command, status 0 | unchanged (status 0) |
| `--shell.errexit.on`, script or pipe | | stops at the first failed command, windows closed, no `--shell.prompt.on`, status 1 |
| line that cannot be split (`"abc`) | `Malformed command` on stdout, ignored | `Error: Malformed command ...`, a failed command |
| `Cannot load field` (offscreen, window, shell) | status 0 | the rest is drawn, **status 1** at the end |

The status is a flag of `libglGrib` (`setExitFailure`, `getExitStatus` in `Shell.h`) set by
`ShellRegular` and by `Field::create`; `main` returns it. A terminal is left out because a typo
at the prompt is not a failure of the session (choice made here: the decision speaks of scripts
and of the batch shell). The bindings are unchanged: their errors are exceptions (HD2 deferred);
a field that cannot be loaded there only sets the flag, which nothing reads. On this branch alone,
an exception that reaches `main` (missing script, GLFW error) still aborts: that is `windows-fixes`
W7. `set` with a wrong option still prints `Failed to parse options` without being an error, as
before (an error there would also change the bindings, HD2).

## HD4: the main thread runs the commands

The thread of the shell (prompt, script, bindings with a window) no longer touches the windows.
`Shell::execute` checks the command (name, number of arguments), queues it with a
`std::promise`, and waits for its future; the main thread (the render thread of the bindings)
calls `Shell::runQueue` in `WindowSet::run`, between two frames, runs each queued command with
the context of its window, does `runShell` without rendering after `clone`, `close` and `clear`,
and sets the result list or the exception of the command. The shell thread then prints the output
(`process_*`) or the error, so that `get`, `json`, `list`, `help`, `window` and the bindings
return what the command produced.

- `sleep` runs in the shell thread, without window nor context: the windows keep rendering.
- When the main loop ends (Escape, last window closed), `Shell::closeQueue` answers the commands
  still queued with nothing, and the later commands return nothing at once (`[]` for the bindings,
  as before). The shell thread learns that the windows are gone from the queue (`queueClosed`), no
  longer from the window set.
- The end of the input, `--shell.errexit.on` and `stop` of the bindings ask the main thread to
  close the windows (`Shell::requestClose`); synchronous shells close them at once.
- `Window::renderFrame` no longer takes the shell lock, and the shell thread never makes an OpenGL
  context current: no context switches between threads, no race on the window set (H10).
  `WindowSet::waitPasses` (HP6) is removed.
- Synchronous mode (EGL, bindings offscreen): nothing renders between commands; the commands run at
  once in the shell, as before.
- `Backend::postEmptyEvent` (GLFW: `glfwPostEmptyEvent`) is called when a command or a close
  request is queued; the backend ABI is 2.

### Merge with `windows-fixes`

`windows-fixes` renders on demand (W5, `glfwWaitEventsTimeout`) and puts a lock around the main
loop (WP17). When merging:

- keep `shell->runQueue ()` in the loop of `WindowSet::run`, before the windows render, and
  `shell->closeQueue ()` after the loop;
- the wake-up is already here: `Shell::execute` and `requestClose` call
  `getBackend ()->postEmptyEvent ()` under the queue lock, so a waiting `glfwWaitEventsTimeout`
  returns at once; a command must also mark the windows as needing a frame (call the
  render-on-demand flag of W5 after `runCommand`, e.g. in `Shell::runQueue`);
- the main-loop lock of WP17 is no longer needed for the shell, which takes no lock in the frames:
  keep it only if another thread still needs it, and never hold it while waiting for a future;
- uncaught exceptions in `main` (W7) can return `getExitStatus ()` or 1.

## Checks

`tools/check.sh` gains 20 cases (HD3: 12; HD4: 8), and the H1 and H2 cases now expect status 1
after a failed command from a pipe. HD3: script with a failing command (goes on, status 1),
`--shell.errexit.on` (stops, status 1, no prompt), script without failure (0), pipe with and
without errexit, malformed line, errors typed in a pseudo-terminal (status 0), field that cannot
be loaded with EGL (status 1, image identical to the same options without the field), GLFW
offscreen (status 1, image written) and GLFW window (status 1), `--help-long`. HD4: GLFW at a
pseudo-terminal (`get`, `clone`, `window`, `set`, `json`, `close`), GLFW script (`close` and `clear`
done before the next command, `get`, `json`, `help`, `list`, `sleep`), 200 `set`/`get` pairs from a
pipe and from a script with GLFW and with EGL (all 200 values in order), Python GLFW (200 pairs,
`clone`, `json`, error raised, `stop`), Perl GLFW (100 pairs, `croak`, `stop`), and the code (no
`waitPasses`, no shell lock in the frames, `glfwPostEmptyEvent`). The existing cases of the
bindings (H3, H4, H5, H9, H16, Python and Perl, EGL and GLFW) pass unchanged.
With them, `check.sh` has 97 cases, all passing.

## Rendering

All 207 tests were rendered again (`merge-render/shell-decisions`) and compared with
`merge-render/options-fixes`: no test failed; 540 of the 625 frames are identical, the 85 others
belong to 21 tests of the known noise (`streammotion`, `mpihalo`, `citylight`, `particle_stream`,
`ptypefixed`, `palette_values*`, `ssmigeopoint*`, `stream_*`, and 1 pixel in `isofill_level`,
`obskmglobe`, `obsombmodel`, `obstrackaircraft`, `obstrackbuoy`, `precipfixed`,
`verticaltkelevel`). No image changes: the tests run without the shell and render with EGL. No
reference image was updated.

## What to test by hand

With a window (`glgrib --render.backend glfw --field[0].path FILE --shell.on`, in a terminal):

- commands: `set --grid.on` shows the grid at the next frame; `get`, `json`, `help`, `list`,
  `window` print at once; an error prints `Error: ...` and the prompt comes back;
- `clone`: a second window opens, `window` lists both, `window 1` then `set` changes only it;
  `close` closes it, `window` lists one; `clear` empties the window;
- `sleep 3`: the window keeps rendering and can be rotated with the mouse meanwhile;
- resize and rotate the window while a command runs (`set --field[0].path` of a large file);
- leave: Ctrl-D, Escape in the window, closing the last window with the mouse or `close`: glgrib
  exits at once with status 0; Ctrl-C: glgrib ends and the terminal is usable (not checked by
  `check.sh`);
- `--shell.script FILE --shell.prompt.on`: the script, then the prompt;
- Python and Perl with a window (`src/python3/glfw/glGribWindow.py`, `src/glGribTk/tk.sh`):
  commands, Escape then `start` again, `stop`.

# What is left

- Decisions: HD1 (Tk GUI, H17) and HD2 (binding names and API, H15), deferred by the maintainer.
- Other topics: `goto max` on missing values (`fields-fixes`, F8); uncaught exceptions in `main`
  and GLFW errors (`windows-fixes`, W7: missing script, GLFW context failure); main-thread
  locking (`windows-fixes`, W5); tests of the shell and the bindings in `runtest.pl` and `ctest`
  (`tests-fixes`, T5 and T11).
- `set` with a wrong option prints `Failed to parse options` but is not an error for the bindings
  (no exception), as before.
