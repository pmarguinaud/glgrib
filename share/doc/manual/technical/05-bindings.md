# 5. Shell and bindings

## The command table

The commands of the shell are one table, `Shell::getCommands ()`: name, minimum and maximum
number of arguments, syntax, description, and flags (`wait`: the command runs without the lock and
the context, as `sleep`; `deferred`: windows cloned, closed or cleared before the next command;
`result`: the command returns a list of strings). The help, the man page (`SHELL COMMANDS` section)
and both language modules are generated from it, so a new command appears everywhere at once.

`Shell::execute` clears the result, checks the number of arguments, runs the command and turns
its exceptions into `COMMAND: message`. Numbers are read strictly (`goto 12x` is an error).

## Two shells

| Class | Input | Used by |
|:--|:--|:--|
| `ShellRegular` | readline on a terminal (completion of commands and options, history in `~/.glGribHistory`), a pipe, or a script (`--shell.script`) | `glgrib --shell.on` |
| `ShellInterpreter` | function calls | the Perl and Python modules |

In interactive mode (a window that renders), the thread of the shell queues each command and waits;
the main thread runs the queue between two frames, with the OpenGL context current, and returns the
result or the exception. Without rendering between commands (EGL, modules off screen) the shell runs
the commands itself (synchronous mode), and `snapshot` renders the scene. When the last window
closes, the queue is closed: waiting and following commands return nothing, and glgrib exits.

The exit status is 1 after a failed command of a script or a pipe, or after a field that could not
be loaded (`Shell` keeps it); an error typed at a terminal does not change it.

## Perl and Python modules

Both modules wrap `ShellInterpreter`:

- **Python** (`src/python3/glfw`): a C++ extension `glGrib._shell` (`shell.cc`) exports
  `commands ()` (the table) and `execute (args)`; `glGrib/shell.py` creates one function per command
  when it is imported, and converts the results (lists of `str`, decoded JSON for `json`, the text
  for `help`, `None` otherwise). Exceptions become `RuntimeError`.
- **Perl** (`src/perl5/glfw`): an XS module (`shell.xs`) with the same two entry points, and
  `glGrib/shell.pm`, which makes one class method per command; errors `croak`. Arguments are encoded
  and results decoded as UTF-8.

`start (OPTIONS...)` parses the options and starts the render thread, which signals the end of its
start (or its exception) with a condition variable; `stop` closes the windows and joins the thread.
Calls before `start`, after `stop`, or a second `start`, are errors, not crashes. The former
modules `glGrib.glfw` and `glGrib::glfw` are kept, deprecated, with their former behaviour.

## glgrib-tk

`src/glGribTk` is a Perl/Tk application on `glGrib::shell`. It reads the option tree with `json`,
and builds one widget per option type (`Tk/glGrib*.pm`: colours, palette and colour pickers backed
by `glGrib.db`, field references that list the content of GRIB, FA and netCDF files, angles, dates, lists,
enumerations). "Apply" sends the changed options with `set`; "Reload" reads them back with `json`.

## Review and difference windows

- **Review** (`glgrib file.fa`, `glgrib file.nc`, `--review.path`): `WindowReviewSet` walks the fields of the file by
  position, Page Up and Page Down moving through them; off screen, one image per field.
- **Difference** (`glgrib --diff a b`): `WindowDiffSet` opens two windows of half the screen,
  `a − b` with `cold_hot` and `b`, with synchronised views, and steps through the fields of both
  files (`Container::diffExt` pairs them); off screen, one difference image per field.

## See also

- User manual, [chapter 8](../user/08-interactive.md); [`SCRIPTING.md`](../../glgrib/SCRIPTING.md)
- Studies: `share/doc/shell` (`FIXES.pdf`), `share/doc/perltk`, `share/doc/windows`
