# 8. Interactive use, shell and scripting

## The window

Without `--render.offscreen.on`, glgrib opens a window (`--render.width`, `--render.height`,
`--render.fullscreen.on`, `--render.title`) and draws the scene. The mouse and keys move the view
(chapter 5), select and change the fields:

| Keys | Action |
|:--|:--|
| F1 to F10 | select field 0 to 9 (Ctrl-F1 ...: show only that field; Shift-F1 ...: select the observations 0 to 9) |
| Page Up, Page Down | next and previous slot (time) of the selected field; in review mode, next and previous field |
| T | show the position and value under the cursor |
| H | hide or show the selected field |
| G, Ctrl-G | raise or lower the selected field (its scale) |
| Ctrl-S | save the palette of the selected field into `~/.glGribrc/glGrib.db` |
| S | snapshot: write the window into `--render.offscreen.format` (`snapshot_%N.png`) |
| U | open the shell prompt in the terminal |
| Ctrl-C | clone the window |
| Escape (held) | close the window |
| Alt-H | print the list of keys |

The [key reference](../reference/keys.md) has all of them; `glgrib --help-keys` prints it.

## The shell

`--shell.on` opens a prompt (`glGrib> `) in the terminal next to the window;
`--shell.script FILE` runs the commands of a file and exits. Commands change the options of the
running scene (`set --field[0].palette.name viridis`), read them (`get +diff --view`), write
images (`snapshot`), open or close windows, and query the data:

| Command | Effect |
|:--|:--|
| `set OPTIONS...` | change options; the objects concerned are rebuilt |
| `get [+diff\|+base] PREFIX...` | values of the options (`+diff`: those not at their default) |
| `json [+diff\|+base] PREFIX...` | the same, with types and descriptions, in JSON |
| `help [COMMAND\|PREFIX]...` | commands, syntax, help of options |
| `snapshot [FORMAT]` | write an image (`%N` number, `%D` date, `%F` field) |
| `sleep SECONDS` | wait while the windows keep rendering |
| `window [ID]`, `clone`, `close`, `clear` | list, select, copy, close, empty windows |
| `goto min\|max\|INDEX` | centre the view on the minimum, maximum or a grid point of the current field |
| `pick LAT LON` | report of the observation nearest to a position |
| `list FILE` | fields of a GRIB, FA or netCDF file |
| `resolve FILE` | the path where glgrib finds a data file |

The prompt completes commands and option names and keeps a history in `~/.glGribHistory`. A
failed command prints `Error: ...`; in a script or a pipe, glgrib then exits with status 1
(`--shell.errexit.on` stops at the first failure).

```sh
cat > t850.in <<'EOF'
set --field[0].path share/glgrib/testdata/t850.grb --colorbar.on --scene.title.on
snapshot t850_%N.png
goto max
set --view.fov 10
snapshot t850_%N.png
EOF
glgrib --render.backend egl --shell.script t850.in
```

## Python and Perl

The Python module `glGrib.shell` and the Perl module `glGrib::shell` run glgrib inside the
program, with one function per shell command plus `start` (the options of the command line) and
`stop`:

```python
import glGrib.shell as g
g.start ('--render.offscreen.on', '--field[0].path', 'share/glgrib/testdata/t850.grb')
g.set ('--colorbar.on')
g.snapshot ()
print (g.get ('--field[0].palette'))
g.stop ()
```

```perl
use glGrib::shell;
'glGrib::shell'->start ('--render.offscreen.on', '--grid.on');
'glGrib::shell'->snapshot ();
print join (' ', 'glGrib::shell'->get ('--grid')), "\n";
'glGrib::shell'->stop ();
```

Commands with a result return a list of strings; `json` returns decoded JSON; a refused `set`
raises `RuntimeError` (Python) or dies (Perl).

## glgrib-tk

`glgrib-tk` is a Perl/Tk interface built on `glGrib::shell`: it starts glgrib with its own
command line, and shows one button per group of options (`field[0]`, `coast`, `grid`, `view`
...). Each button opens a panel of the options of its group, with a widget per type of option
(menus for enumerations, colour pickers, the palettes and colours of `glGrib.db`, a picker for
field references); "Apply" sends the changed options with `set`, "Reload" reads them
back from glgrib.

```sh
glgrib-tk --field[0].path share/glgrib/testdata/t850.grb --colorbar.on
```

![glgrib-tk: the option groups and the panel of a field](../../glgrib/perltk/tk1.png)

## See also

- [`SCRIPTING.md`](../../glgrib/SCRIPTING.md): the shell and the modules in full, including the
  former `glGrib.glfw` modules; [`SHELL.md`](../../glgrib/SHELL.md): shell tests
- Technical, [chapter 5](../technical/05-bindings.md): how the bindings are built
- [Key reference](../reference/keys.md); [option reference: shell](../reference/options.md#shell)
