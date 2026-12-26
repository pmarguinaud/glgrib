# glgrib shell and scripting

glgrib can be driven by text commands, typed at a prompt or read from a script, and from Python
and Perl programs.

## Starting the shell

| Way | Effect |
|---|---|
| `glgrib --shell.on OPTIONS...` | prompt `glGrib> ` in the terminal, once the window is open |
| key `U` in a window | the same prompt, for a window started without `--shell.on` |
| `glgrib --shell.script FILE OPTIONS...` | runs the commands of `FILE`, then exits (`--shell.prompt.on` : prompt after the script) |
| `glgrib FILE` | the same, when `FILE` is neither a GRIB nor an FA file |

Words are separated by blanks, quotes group words, `#` starts a comment. A command that fails
prints `Error: COMMAND: message`, and the next command runs; in a script, or for commands read
from a pipe, glgrib then exits with status 1 (an error typed at a terminal does not change the
status). `--shell.errexit.on` stops a script or a pipe at the first failed command (status 1). A
field that cannot be loaded (`Cannot load field`) also gives status 1, the rest being drawn.
The commands run in the thread that renders the windows, between two frames: a command
that returns (`clone`, `close`, ...) is done. The prompt completes command names
(first word) and option names (after `set`, `get`, `json` and `help`), and keeps a history of
1,000 lines in `~/.glGribHistory` when it reads a terminal. glgrib exits when its last window
closes, or at the end of the input (Ctrl-D).

With the GLFW backend, the window keeps rendering while the shell waits for a command. With EGL
(`--render.backend egl`, or no display), nothing renders between two commands: `snapshot` renders
and writes an image.

## Commands

`help` lists them; `help COMMAND` gives the syntax of one command, `help PREFIX` the options under
`PREFIX`.

| Command | Effect |
|---|---|
| `set OPTIONS...` | change options; the objects concerned are rebuilt |
| `get [+diff\|+base] PREFIX...` | values of the options under each prefix (`+diff` : those different from the defaults; `+base` : the defaults) |
| `json [+diff\|+base] PREFIX...` | name, type, description and value of the options, in JSON |
| `help [COMMAND\|PREFIX]...` | the list of the commands, the syntax of one, the help of options |
| `snapshot [FORMAT]` | write an image; `FORMAT` (`%N` : number of the image, `%D` : date, `%F` : field) defaults to `--render.offscreen.format` (`snapshot_%N.png`) |
| `sleep SECONDS` | wait; the windows keep rendering |
| `window [ID]` | list the windows (`>` marks the selected one), or select one |
| `clone` | open a copy of the selected window |
| `close` | close the selected window |
| `clear` | remove the objects of the selected window |
| `goto min\|max\|INDEX` | centre the view on the minimum, the maximum (norm of vectors) or a grid point of the current field |
| `pick LAT LON` | report of the observation of the current geopoints nearest to a position |
| `list FILE` | fields of a GRIB or FA file |
| `resolve FILE` | path where glgrib finds a data file |

`set` accepts the options of the command line, except `--render.*` (but the size, title, position
and full screen), `--scene.interpolation`, `--shell`, `--review` and `--diff`, which are read only
when glgrib starts. When `set` changes `--field[i].path`, the options of the field that were not
given by the user go back to their defaults, and the preferences of `glGrib.db` for the new field
apply.

## Script example

```
# t850.in : glgrib --render.backend egl --shell.script t850.in
set --field[0].path share/glgrib/testdata/t850.grb --colorbar.on --scene.title.on
snapshot t850_%N.png
goto max
set --view.fov 10
snapshot t850_%N.png
get +diff --view
```

## Python and Perl

The Python module `glGrib.glfw` and the Perl module `glGrib::glfw` run the same commands. `start`
takes the options of the command line; with `--render.offscreen.on`, nothing renders but
`snapshot`; otherwise a thread opens the window and renders it. `stop` closes the windows. An
error raises `RuntimeError` in Python and dies (`croak`) in Perl. Once the window is closed (Escape),
the commands return nothing, and `start` opens a new window.

```python
import glGrib.glfw as g
g.start ('--render.offscreen.on', '--field[0].path', 'share/glgrib/testdata/t850.grb')
g.set ('--colorbar.on')
g.snapshot ()
print (g.get ('--field[0].palette'))
g.stop ()
```

```perl
use glGrib::glfw;
'glGrib::glfw'->start ('--render.offscreen.on', '--grid.on');
'glGrib::glfw'->snapshot ();
print join (' ', 'glGrib::glfw'->get ('--grid')), "\n";
'glGrib::glfw'->stop ();
```

| Command | Python | Perl |
|---|---|---|
| `start`, `stop`, `set`, `snapshot`, `clone` | yes | yes |
| `get`, `window` | yes (list) | yes (list) |
| `json` | yes (string) | yes (list of one string) |
| `help`, `sleep` | yes | no |
| `list`, `resolve` | no | yes |

The Perl/Tk interface `glgrib-tk` is built on the Perl module.
