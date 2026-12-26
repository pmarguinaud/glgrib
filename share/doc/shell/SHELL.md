---
title: "glgrib shell, scripts, bindings and Tk GUI: technical documentation and proposals"
subtitle: "master (18049ab8)"
date: 2026-12-24
---

# Summary

glgrib can be driven by text commands as well as by the mouse and the keyboard. The commands are
run by `glGrib::Shell` (`Shell.h`, `Shell.cc`, 500 lines), which has two front ends:

- `ShellRegular` (`ShellRegular.cc`, 284 lines): a readline prompt (`glGrib> `), started by
  `--shell.on` or the key `U`, or a script file (`glgrib script.in`, `--shell.script`).
- `ShellInterpreter` (`ShellInterpreter.cc`, 127 lines): the engine of the Python module
  `glGrib.glfw` (`src/python3`, 131 lines) and of the Perl module `glGrib::glfw` (`src/perl5`,
  43 lines of XS). The Perl/Tk GUI `glgrib-tk` (`src/glGribTk`, 33 modules, 2,500 lines) is
  built on the Perl module.

There are 14 commands. `set` and `get` give access to every option, and were studied in
`share/doc/options`. The others take snapshots, clone and close windows, move the view, list files
and report observations.

The shell works for its main use: typing `set` commands next to a window. Its weaknesses are at
the edges:

- malformed arguments crash glgrib, and `goto` can hang it;
- the bindings crash when a command comes before `start` or after `stop`;
- glgrib does not exit when its last window closes while the shell waits for input;
- in interactive mode the shell runs in a second thread, with deferred window commands and
  unprotected shared data;
- errors are silent, the commands are documented nowhere, and no test runs the shell.

Part 1 documents the code. Part 2 lists the problems, each reproduced by `tools/run.sh` on master
(output in `tools/run.out`) unless marked "read from code". Part 3 proposes fixes, split into
fixes that need no decision and decisions for the maintainer.

| # | Problem | Severity | Effort | Decision |
|---|------------------------------------|------|------|------|
| H1 | Malformed arguments crash glgrib: `sleep` (segmentation fault), `sleep abc`, `goto abc`, `pick a b` (abort); a missing script aborts | high | small | no |
| H2 | `goto N` past the last grid point hangs glgrib; `goto max` goes to a missing value (9999) | high | small | no |
| H3 | Bindings: a command before `start` or after `stop`, or `stop` twice, is a segmentation fault; `start` twice aborts; option errors in `start` are ignored | high | small | no |
| H4 | Bindings with GLFW: once the window is closed, every command, `start` included, is ignored and returns the result of the previous command; a failure in the render thread aborts | medium | small | no |
| H5 | Bindings: each `start`/`stop` keeps about 21 MiB (windows never deleted) | medium | small | no |
| H6 | glgrib does not exit when its last window closes (`close`, Escape, offscreen frames) while the shell waits for a line | medium | medium | no |
| H7 | Synchronous mode (EGL): `snapshot` does not update the scene: no title, stale colour bar | medium | small | no |
| H8 | `snapshot` ignores `--render.offscreen.format` and takes no file name | medium | small | no |
| H9 | Interactive mode: `clone` is done later by the main thread, so `window 1` after `clone` silently acts on window 0; `clone` does nothing in the bindings offscreen; `window N` accepts unknown ids | medium | medium | no |
| H10 | Interactive mode: the main thread changes the window set and handles keys outside the shell lock (read from code) | medium | medium | no |
| H11 | `set --field[i].path` keeps the palette and other preferences of the previous field | medium | medium | no |
| H12 | No test runs the shell: `runtest.pl` drops `--shell.on` from test `shell` and keeps no image of `shell_batch`; the bindings have no automatic test | medium | small | no |
| H13 | Silent errors: unknown commands, `help` without argument, failed `list`; scripts exit with status 0 after errors; `--shell.script` hidden, ignored without `--shell.on`; commands documented nowhere | low | small | yes (exit status) |
| H14 | Completion only after `set ` and `get ` at column 0; `.glGribHistory` in the current directory, never truncated | low | small | no |
| H15 | Bindings: different command sets in Python and Perl, different return types; named `glfw` although the backend is chosen at run time | low | small | yes |
| H16 | Broken paths in `tk.sh`, Perl tests and Python examples; wrong prerequisites in `Makefile.PL`; stub README; dead `egl.pl` | low | small | no |
| H17 | Tk GUI: 38 panel buttons, four of them for options that cannot change; window taller than a 1024-pixel screen; hard-coded choice lists | low | small | yes |
| H18 | Code: dead members and includes, a dispatcher without "unknown command", busy wait | low | small | no |

# Part 1: how the shell works

## 1.1 Classes

| Class | Role |
|---|---|
| `Shell` (abstract) | Holds the window set, the selected window id, the options `--shell.*` and the result list `listStr`. `execute (args)` runs one command: `do_X` computes, `process_X` prints. |
| `ShellRegular` (singleton) | readline prompt or script file; prints the results; completion; history. Used by `glgrib`. |
| `ShellInterpreter` (singleton) | No input of its own: commands come from the bindings, which read `getList ()`. Owns the window set it creates with `start`. |

`Shell::execute` picks the selected window (or the first one if it is gone), makes its OpenGL
context current, and compares `args[0]` with each command name in turn (macro
`glGribShellIfCommand`). An unknown name matches nothing and does nothing. For `sleep`, the
context and the shell lock are released during the call, so that the window keeps rendering.

## 1.2 Threads and synchronisation

The behaviour depends on the backend (`Backend::isInteractive`):

| Mode | When | Who runs the commands | Rendering |
|---|---|---|---|
| asynchronous | GLFW (`glgrib --shell.on`, key `U`) | a second thread (`ShellRegular::start`), which reads the lines | main thread, `WindowSet::run`, one frame per loop |
| synchronous | EGL (`--render.backend egl`, or offscreen without display) | the main thread, in `ShellRegular::run`; `WindowSet::runShell (this, false)` before each line handles closed and cloned windows | only when a command renders (`snapshot`) |
| bindings, window | `start` without `--render.offscreen.on` | the Python or Perl thread | a thread started by `start`, which runs `glStart`, creates the window set and runs `WindowSet::run` |
| bindings, offscreen | `start ... --render.offscreen.on` | the Python or Perl thread | only `snapshot`; no thread |

The shell lock (a `std::mutex` in each front end) is taken by `Window::renderFrame` around
`Scene::update` and `Scene::render`, and by the shell around each command. The OpenGL context has
its own recursive lock (`GLFWContext`). Closing, cloning and clearing a window are requests: the
command sets a flag, and `WindowSet::runShell` acts on it, in the main thread, outside the shell
lock.

`ShellRegular::runInt` loops while windows remain. It reads a line with `readline`, adds it to the
history (`.glGribHistory` in the current directory), tokenizes it with `OptionsUtil::nextToken`
(quotes allowed, `#` starts a comment) and executes it. End of input (Ctrl-D) closes all windows.
`runOff` reads `--shell.script` line by line the same way, then closes the windows, or starts the
prompt if `--shell.prompt.on`.

## 1.3 Starting the shell

| Way | Effect |
|---|---|
| `glgrib --shell.on ...` | prompt, after the windows are created |
| `glgrib FILE` (one argument, neither GRIB nor FA) | `Options::parse` sets `shell.on` and `shell.script = FILE` |
| `--shell.on --shell.script FILE` | script, then exit (or prompt with `--shell.prompt.on`) |
| key `U` in a window | prompt in the terminal, with the shell options of that window |
| Python, Perl | `glGrib.glfw.start (OPTIONS...)`, then one function per command |

## 1.4 Commands

| Command | Arguments | Effect | Output (prompt) |
|---|---|---|---|
| `set` | options | changes options; the scene rebuilds the objects concerned (see `share/doc/options`) | warnings |
| `get` | `[+diff\|+base] PREFIX...` | values of the options under each prefix; `+diff`: only those different from the defaults; `+base`: the defaults | one line |
| `json` | same as `get` | `[name, type, description, value]` for each option; read by the Tk GUI | one line |
| `help` | options or prefixes | help text of the options | text |
| `snapshot` | none | renders into a framebuffer and writes `snapshot_%N.png` (first free N) in the current directory | none |
| `sleep` | seconds (integer) | waits, with the lock released | none |
| `window` | none, or an id | lists the windows (`>` marks the selected one), or selects one | list |
| `clone` | none | asks for a copy of the selected window (same scene) | none |
| `close` | none | asks the selected window to close | none |
| `clear` | none | asks the selected window to drop its scene | none |
| `goto` | `min`, `max` or a grid point index | moves the view centre to that point of the current field | none |
| `pick` | latitude longitude | report of the observation of the current geopoints nearest to that point on the screen | text |
| `list` | file | the fields of a GRIB or FA file (`Container`) | one per line |
| `resolve` | file | the path where glgrib finds a data file (current directory, `~/.glGribrc`, `$GLGRIB_PREFIX/share/glgrib`, install prefix) | path |

## 1.5 Completion

The constructor of `ShellRegular` gets the names of all the options of the tree (hidden ones
included) and installs `shellCompletion`. When the line starts with `set ` or `get `, readline
completes the word from that list. Otherwise readline falls back to file names.

## 1.6 Bindings

Python (`src/python3/glfw/glfw.cc`) declares one function per command with the macro
`createCommand`. Each converts its arguments with `str ()`, calls
`ShellInterpreter::execute`, and returns nothing, the list `listStr`, or a scalar (a string if the
list has one element). Perl (`glfw.xs`) has one XS function, `_method_`; `glfw.pm` creates one
class method per command, which returns the list or nothing.

| Command | Python | Perl | Returns |
|---|---|---|---|
| `start`, `stop`, `set`, `snapshot`, `clone` | yes | yes | nothing |
| `get`, `window` | yes | yes | list |
| `json` | yes (string) | yes (list of one string) | |
| `help`, `sleep` | yes | no | string, nothing |
| `list`, `resolve` | no | yes | list |
| `close`, `clear`, `goto`, `pick` | no | no | |

`start` parses its arguments as a command line. With `--render.offscreen.on`, it creates the
window set in the calling thread. Otherwise it starts the render thread and waits for it with a
busy loop on `volatile bool hasstarted`. `stop` closes the windows, joins the thread (or stops the
backend offscreen) and deletes the window set. CMake builds both modules (`GLGRIB_WITH_PYTHON`,
`GLGRIB_WITH_PERL`, on by default). The old `setup.py`, `Makefile.PL` and `makefile` files are
still there.

## 1.7 Tk GUI

`glgrib-tk OPTIONS` calls `glGrib::glfw->start (OPTIONS)`, then `json +base --` to get the tree
of all options, and shows one button per top-level block (38). A button opens a panel built from
`json --BLOCK.`, with one widget per option type (`Tk::glGribFLOAT`, `glGribCOLOR`, `glGribPATH`,
lists made by `glGribBaselist`...). "Apply" compares the panel with the options read when it
opened, and sends the differences with `set`; "Reload" reads them again. "Select" chooses the
window. The colour and palette pickers read `glGrib.db` with DBI. The GUI works on master
(Figure 1, under Xvfb: the grid panel turned the grid on).

![Tk GUI on master: main window (left, cut at the bottom of a 1024-pixel screen), grid panel, and the glgrib window after "Apply".](fig/tk_grid.png){width=70%}

# Part 2: problems

`tools/run.sh` builds the Python and Perl modules in a work directory, starts a private Xvfb
display for GLFW, drives `glgrib` through pipes and a pseudo-terminal (`tools/pty_complete.py`),
and drives the bindings from Python. Exit status 124 means killed by `timeout`, 134 abort, 139
segmentation fault.

## H1: malformed arguments crash glgrib

The commands read their arguments with `args[1]`, `std::stoi` and `std::stof`, without checking
the count and without catching exceptions:

| Input | Result |
|---|---|
| `sleep` | segmentation fault (exit 139) |
| `sleep abc`, `goto abc` | `std::invalid_argument` (stoi), abort (134) |
| `pick abc def` | `std::invalid_argument` (stof), abort |
| `--shell.script /nonexistent.in` | `Cannot open :/nonexistent.in`, uncaught, abort |

A typing error at the prompt thus kills glgrib and its windows. The same commands crash Python
and Perl (`g.sleep ()`: exit 139).

## H2: `goto`

- **Hang.** `goto 99999999` on the t49 field never returns (killed after 10 s). `do_goto` does
  not check the index against the number of points. `GeometryGaussian::jlonlat` then loops
  forever, because no branch of its bisection applies (read from code).
- **Missing values.** `goto max` takes `std::max_element` over all values, the missing value 9999
  included. On `atourx01miss/pl_1000_t.grib2` it goes to 75.3° N, 100° W, a point ecCodes
  reports as missing. The real maximum, 318.5 K, is at 29.2° N, 59.5° E. `goto min` is right,
  because 9999 is never a minimum.
- `goto` on a vector field does nothing, silently (`values.size () != 1`).

## H3: bindings outside `start` and `stop`

`ShellInterpreter::execute` calls `Shell::execute`, which uses the window set without checking it:

| Python | Result |
|---|---|
| `g.set (...)` or `g.get (...)` before `start` | segmentation fault |
| `g.set (...)` after `stop` | segmentation fault |
| `g.stop ()` twice | segmentation fault |
| `g.start (...)` twice | `Backend egl already started`, uncaught, abort |
| `g.start (..., '--foo')` | "Unknown option --foo" printed, but glgrib starts anyway |

The bindings catch no C++ exception, so any error thrown in a command kills the Python or Perl
process.

## H4: bindings with GLFW, after the window is closed

When the render thread ends (Escape, window closed), it calls `setClosed ()`. From then on,
`execute` returns at once for every command, `start` included, and leaves `listStr` as it was.
In `run.out`, after Escape, `g.get ('--coast.on')` returns `['0']`, the result of the previous
`window ()`. The same happens after `stop`: a second `start` is ignored and `window ()` returns
the old list. A script can neither detect that the window is gone nor open a new one.

If the render thread fails (here `--render.opengl.version 9.9`), its exception is not caught and
the process aborts. While the thread starts, `start` spins on `while (! hasstarted);`.

## H5: memory kept by `start` and `stop`

`stop` deletes the window set, but `WindowSet` has an empty destructor: its windows, their scenes
and their OpenGL objects are never deleted. With the t1798 field, the resident memory grows by
about 21 MiB per cycle (186, 250 and 314 MiB after 3, 6 and 9 cycles). `glgrib` has the same leak
in synchronous mode, at exit only.

## H6: glgrib does not exit when its last window closes

The shell loop tests the number of windows only after `readline` returns. When the last window
closes while the shell waits for a line, glgrib waits too:

| Case | Result (stdin left open) |
|---|---|
| GLFW, `close` command | hang (killed after 8 s) |
| EGL, `close` command | hang |
| GLFW, offscreen window closed after its frames | hang |
| GLFW, Escape in the window | window gone, process alive until killed |

In GLFW mode, `main` joins the shell thread, which is blocked in `readline`. In synchronous mode,
the closed window is erased only before the next command. The user sees no window, and must type
Enter or Ctrl-D.

## H7: synchronous mode, snapshot without update

In synchronous mode nothing renders between commands. `snapshot` calls `Render::framebuffer`,
which calls `Scene::render` but not `Scene::update`. The colour bar, the title, the date, the light
and the view are updated only in `Scene::update`. After `set --colorbar.on --scene.title.on`, the
snapshot has no title: 209 pixels differ from the same options given on the command line, all in
the title band. After `set --field[0].path t850.grb`, the colour bar still shows the palette of
the previous field (Figure 2).

![Synchronous shell (EGL): the title is missing (left) and the colour bar keeps the labels 0 to 8000 of the previous field (middle); the command line draws the title (right).](fig/sync_update.png)

## H8: snapshot file names

`do_snapshot` calls `framebuffer ()` with its default argument, `snapshot_%N.png`. It ignores
`--render.offscreen.format`: with `--render.offscreen.format TEST_%N.png`, the file written is
`snapshot_0000.png`. The command accepts no file name, so a script can neither name its images
nor write them outside the current directory.

## H9: deferred window commands

`clone` and `close` only set a flag. In asynchronous mode, the main thread acts on it in its next
loop, while the shell thread goes on with the next command. In `run.out`, after `clone`,
`window 1`, `set --grid.on`, `window` lists one window. Window 1 did not exist yet, so `window 1`
was ignored and `set` went to window 0. Window 1 appears one second later. In synchronous mode the
same script works, because `runShell` runs before each line. The same script thus does different
things with GLFW and with EGL.

In the bindings offscreen, `runShell` is never called, so `clone` does nothing (`window ()` still
returns `['0']`). And `window N` accepts any integer: if there is no window N, the next command
falls back to the first window, silently.

## H10: shared data in interactive mode (read from code)

The shell lock protects only the rendering of a frame. The main thread does the following
without it, while the shell thread may run a command:

- `WindowSet::runShell` erases, deletes and inserts windows in a `std::set`; `handleMasterWindow`
  and `updateWindows` change the scenes. The shell thread iterates the same set (`getWindowById`,
  `do_window_list`) and keeps a pointer to the selected window. A window closed by Escape during a
  command can thus be deleted under the shell.
- `glfwPollEvents` runs the key and mouse callbacks, which change the scene and the view. Some of
  them take the context lock, which the shell holds during a command; others do not.
- `ShellInterpreter::stop` returns early with the lock held if the window closed between the test
  in `execute` and the lock.

A stress script of 40 `clone`, `window`, `get` did not crash in three runs. But it listed 296, 232
and 261 windows in total: the result depends on timing.

## H11: `set --field[i].path` keeps the previous preferences

The preferences of `glGrib.db` for a field are copied into its options when the field is created.
They then look like user options. After `set --field[0].path t850.grb` on top of the geopotential
`Z.grb`, `get` still gives `--field[0].palette.name topo --field[0].palette.min 0
--field[0].palette.max 8000`; given on the command line, `t850.grb` gets `default` on 233..305 K.
The temperature is drawn in one uniform colour (Figure 3). The Tk GUI changes paths the same way.
This is the reverse of problem O5 of the options report: the preferences of the old field win over
those of the new one.

![Z.grb, then set --field[0].path t850.grb (left): the topo palette 0..8000 of Z stays; t850.grb on the command line (right).](fig/path_palette.png){width=75%}

## H12: no test of the shell

- In `AUTO` mode, `runtest.pl` removes `--shell.on` from the arguments of every test, so test
  `shell` runs without a shell.
- Test `shell_batch` runs `glgrib share/glgrib/testdata/glgrib.in`. Its first argument does not
  start with `--`, so `runtest.pl` sets `auto = 0`: no offscreen option, no image kept. The script
  has no `snapshot` anyway.
- Nothing runs the Python examples or the Perl tests, and `t/window.t` needs a display.

So H1 to H9 can come back unnoticed.

## H13: silent errors and missing documentation

- An unknown command (`foo bar`) prints nothing. So does `help` without argument; there is no
  list of the commands.
- `list` of a missing file prints nothing (`catch (...)`).
- A script with errors (unknown option, missing file, unknown command) prints two messages and
  ends with exit status 0. A batch job cannot detect a failure.
- `--shell.script` is hidden (`DESC_H`, absent from `--help-long`). Without `--shell.on` it is
  ignored: glgrib renders its usual frame and the script never runs.
- The commands appear neither in the man page nor in `share/doc/glgrib/SHELL.md`, which only shows
  the image of test `shell`. `goto`, `pick`, `resolve` and `list` are known only from the code.

## H14: completion and history

| Typed, then Tab | Result |
|---|---|
| `set --grid.colo` | completed to `--grid.color` |
| `help --grid.colo`, `json --grid.colo` | not completed |
| ` get --grid.colo` (leading space) | not completed |
| `sna` | completed to file names (`snapshot_000`) |

Command names are not completed, nor `+diff` and `+base`. The history goes to `.glGribHistory` in
the current directory, created if missing, and grows without limit (`read_history`,
`append_history`, no `stifle_history`), even when stdin is a pipe.

## H15: bindings API

- The command sets differ (table of 1.6): Python has `sleep` and `help` but not `list` and
  `resolve`; Perl the reverse; neither has `close`, `clear`, `goto` or `pick`.
- The return types differ: Python `json ()` returns a string, Perl a list of one string; Python
  `help ()` returns a string or a list depending on the number of results (`createReturnScal`).
- The modules are named `glGrib.glfw` and `glGrib::glfw`, but since the single build the backend
  is a plugin chosen at run time: the same module renders with EGL.
- There is no documentation beyond the POD stub of `glfw.pm` and three example scripts.

## H16: paths and packaging

- `tk.sh` loads `../perl/glfw`; the directory is `../perl5/glfw`.
- `t/offline.t` and `t/window.t` set `GLGRIB_PREFIX=$Bin/../..`, which is `src/perl5`, not the top
  of the tree. They work only through the compiled-in prefix.
- `glGribField.py` loads `../../share/glgrib/testdata/...`, which does not exist from
  `src/python3/glfw`. `setup.py` uses a relative prefix (`../../..`).
- `src/glGribTk/Makefile.PL` requires `glGrib::gflw` (typo) and `DBI.pm` (not a module name).
- `src/glGribTk/README` is the h2xs template ("blah blah blah").
- `src/perl5/egl.pl` generates an `egl` copy of the Perl module. Nothing uses it since the single
  build.

## H17: Tk GUI

- The main window has 38 buttons: 10 `Field[i]`, 10 `Geopoints[i]`, and `Render`, `Shell`,
  `Review` and `Diff`, whose options cannot change once glgrib has started (`set` only warns).
  On a 1024-pixel screen, the last buttons, `Select` and `Quit` included, are below the screen
  (Figure 1).
- The choices of `PROJECTION`, `TRANSFORMATION` and `LANDSCAPE-PROJECTION` are hard-coded in the
  Tk modules, because the JSON does not carry the accepted values (options report, O4).

## H18: code

- `process_close`, `process_snapshot`, `process_sleep`, `process_clone`, `process_set`,
  `process_clear` and `process_goto` are declared and never overridden. `Shell::closed ()` is
  never set for `ShellRegular`, so its test in `runInt` is dead. `Shell.cc` includes readline
  without using it.
- The dispatcher is a sequence of 14 `if` in a macro, with no "unknown command" branch and no
  table of arguments, so each command checks its own arguments, or not (H1).
- `ShellInterpreter::start` busy-waits; `ShellInterpreter::execute` reads `args[0]` without a size
  check (reachable from Perl `_method_`); the copy constructors of the singletons are useless.
- The mode (synchronous or not) is fixed when the `ShellRegular` singleton is built, from the
  backend running at that time.

# Part 3: proposals

## 3.1 Fixes that need no decision

**HP1: a command table (H1, H13, H18).** Replace the macro by a table: name, minimum and maximum
number of arguments, a one-line syntax, a description, a "wait" flag and the function. `execute`
checks the count, catches `std::exception` around the command and prints `Error: COMMAND: message`.
An unknown command prints an error. `help` without argument lists the table; `help COMMAND` shows
its syntax. A missing script gives an error message and exit status 1. `--shell.script` is shown
in the help and implies `--shell.on`.

**HP2: `goto` (H2).** Check the index against `Geometry::getNumberOfPoints ()`. Skip missing values
in `min` and `max`. Use the norm for vector fields.

**HP3: bindings lifecycle (H3, H4, H5).** In `ShellInterpreter::execute`: error if not started
(except `start`), error on a second `start`; `stop` when stopped does nothing. Reset the closed
flag in `start`, and clear `listStr` before each command, so that an ignored command returns
nothing. Fail `start` when the options do not parse. Catch exceptions in the render thread and
hand them to the waiting caller, with a condition variable instead of the busy loop. Convert C++
exceptions to `RuntimeError` in Python and to `croak` in Perl. Delete the windows in
`WindowSet::~WindowSet`.

**HP4: exit when the windows are gone (H6).** Read stdin with readline's callback interface
(`rl_callback_handler_install`, `rl_callback_read_char`) and `poll` with a timeout of about
100 ms, and leave the loop as soon as the window set is empty. In synchronous mode, call
`runShell` right after each command too.

**HP5: snapshot (H7, H8).** Call `Scene::update` before rendering in `do_snapshot`. Use
`--render.offscreen.format` by default: its default is `snapshot_%N.png`, so nothing changes for
current users. Accept an optional argument: `snapshot [FORMAT]`.

**HP6: window commands that complete (H9).** Make `clone`, `close` and `clear` wait until the main
thread has done them (a condition variable signalled by `runShell`). In the bindings offscreen,
call `runShell (this, false)` after each command, as the synchronous shell does. `window N` with
an unknown id prints an error and keeps the current window.

**HP7: lock the shared data (H10).** In `WindowSet::run`, hold the shell lock around
`handleMasterWindow`, `updateWindows`, the erase and insert of `runShell`, and `glfwPollEvents`.
Release it around `glfwSwapBuffers` and between frames. `stop` must unlock on every path.

**HP8: field preferences follow the path (H11).** When `set` changes `--field[i].path`, reset the
options of that field that are not in `seen` (given by the user) to their defaults, before the
preferences of the new field are applied. This fits proposal P6 of the options report (origin of
each value).

**HP9: tests (H12).** Let `runtest.pl` run shell scripts offscreen: a test `shell_batch` with
`--shell.on --shell.script FILE --render.offscreen.on` and a script with `snapshot`; stop removing
`--shell.on`. Add a test that pipes commands through the prompt. Add the Python and Perl offscreen
examples to `ctest`, with fixed paths. `tools/run.sh` can serve as a base for the error cases.

**HP10: completion and history (H14).** Complete command names on the first word, and option names
after `set`, `get`, `json` and `help`, leading spaces allowed, with `+diff` and `+base`. Keep the
history in `$HOME/.glGribHistory`, limited to 1,000 lines (`stifle_history`,
`history_truncate_file`), and do not write it when stdin is not a terminal.

**HP11: paths and packaging (H16).** Fix `tk.sh`, the Perl test prefix and the Python example
paths; fix `PREREQ_PM` (`glGrib::glfw`, `DBI`); write a short README; remove `egl.pl`, and the old
`setup.py`, `Makefile.PL` and `makefile` files if CMake is the only build.

**HP12: documentation (H13).** Add a "SHELL COMMANDS" section to the man page, generated from the
command table of HP1, and a page in `share/doc/glgrib` with a script example and the Python and
Perl APIs.

**HP13: code cleanup (H18).** Remove the unused `process_*` members, the readline includes of
`Shell.cc` and the dead `closed ()` test. Decide the mode in `start` rather than in the
constructor.

## 3.2 Decisions for the maintainer

**HD1: keep the Tk GUI and the Perl and Python bindings? (H15, H17)**

- *Options.* (a) Keep all three and maintain them. (b) Keep the Python and Perl modules, drop
  `glgrib-tk`. (c) Drop all three.
- *Consequences.* The cost is small: 131 lines of C++ for Python, 43 for Perl and 2,500 lines of
  Perl for Tk, all on top of `ShellInterpreter`. The Debian package ships them, and the README
  shows the Tk GUI. Dropping them removes the Perl, Tk and Python build dependencies. No test
  depends on them.
- *Recommendation.* (a). The modules are the only way to drive glgrib from a program, and the Tk
  GUI works. With HP3, HP9 and HP11 they become safe and tested. For the Tk GUI: hide the panels
  `Render`, `Shell`, `Review` and `Diff`; group `Field[i]` and `Geopoints[i]` under one button
  each, with a selector; make the main window scrollable; read the choice lists from the JSON once
  the options carry them (options P3).

**HD2: binding names and return values (H15)**

- *Question.* Rename `glGrib.glfw` and `glGrib::glfw`, and unify the API?
- *Options.* (a) Keep the names, add the missing commands only. (b) New names (`glGrib.shell`,
  `glGrib::shell`), all commands generated from the command table, a fixed return type per command
  (a list, or parsed JSON for `json`); the old names stay as thin aliases for one release.
- *Consequences.* (b) changes what `json ()` and `help ()` return under the new names; the aliases
  keep the old behaviour. The Tk GUI must move to the new names.
- *Recommendation.* (b), with aliases.

**HD3: error policy of scripts (H13)**

- *Question.* What should a script do after a failed command?
- *Options.* (a) Go on, as now, but end with exit status 1 if any command failed. (b) Stop at the
  first error, with status 1. (c) (a) by default, (b) with a new option `--shell.errexit.on`.
- *Consequences.* (b) can stop existing scripts that tolerate a missing file. (a) and (c) change
  only the exit status.
- *Recommendation.* (c).

**HD4: run the commands in the render thread (H9, H10)**

- *Question.* Keep a shell thread that executes the commands, or let it only read lines and queue
  them for the main thread, which runs them between two frames?
- *Consequences.* A queue removes the races of H10 by construction, makes `clone` and `close`
  behave as in synchronous mode, and removes the switches of OpenGL context between threads. It
  changes the structure of `ShellRegular`, `ShellInterpreter` and `WindowSet::run` (medium
  effort). HP6 and HP7 are then not needed.
- *Recommendation.* Yes, as a second step, after HP1 to HP5.

## Order

1. HP1, HP2, HP3 and HP5: crashes, hangs and wrong snapshots. Small and independent; no image of
   `runtest.pl` changes. One PR, with HP9, so that the shell is tested from then on.
2. HP4, HP6, HP7 and HP8: exit, window commands, locks, preferences. HP6 and HP7 can wait if HD4
   is accepted.
3. HP10 to HP13: completion, packaging, documentation, cleanup.
4. HD1 to HD4 once decided; HD4 replaces HP6 and HP7.
