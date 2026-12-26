---
title: "glgrib bindings: KD2 (b), glGrib::shell and glGrib.shell"
subtitle: "branch perltk-kd2 (on perltk-kd1 9b60e89f)"
date: 2026-12-26
---

# Summary

The maintainer chose KD2 (b) of `PERLTK.pdf`: new module names, every command of the shell in
both languages, fixed return types, a `set` that fails when glgrib refuses the options, characters
in and out, and the former modules kept for one release. This branch implements it, moves
`glgrib-tk` to the new Perl module, and applies KD3 (a) (MakeMaker build kept, with KP6).

| | Before (`glGrib::glfw`, `glGrib.glfw`) | After (`glGrib::shell`, `glGrib.shell`) |
|---|---|---|
| Commands | two hand-written lists, different (Perl 10, Python 10, 8 in common) | all 14 commands of `Shell::getCommands`, plus `start` and `stop`, in both |
| A new shell command | added by hand to `glfw.pm` and `glfw.cc` | appears in both modules without a change |
| Methods (Perl) | made in `import`: none after `require` or `use ... ()` | made when the module is loaded |
| Results | Perl: list; Python: `None`, a string, or a list, depending on the command and the count | a list of strings for every command with a result |
| `json` | JSON strings, decoded by each caller | decoded data, one element per prefix |
| `help` | Python only: a string | the text, in both |
| `set` refused | Perl: returns the message (K4); Python: `None` | Perl: dies with the message; Python: `RuntimeError` |
| Strings | Perl: bytes; Python: `str` | Perl: characters (UTF-8 encoded and decoded); Python: `str` |
| Former names | | `glGrib::glfw`, `glGrib.glfw`: thin aliases with the former behaviour, deprecated |

`glgrib-tk` uses `glGrib::shell` only. A refused option now reaches its error dialog through the
exception of `set`; what the user sees is the same as with K4. The checks of `tools/check.sh` pass
(see Checks), as do the new checks of the bindings in Perl and Python, with the MakeMaker build
and with a CMake build and install.

# The new modules

## Perl: glGrib::shell

```perl
use glGrib::shell;

'glGrib::shell'->start ('--render.offscreen.on', '--grid.on');
'glGrib::shell'->set ('--field[0].path', 'share/glgrib/testdata/t850.grb', '--colorbar.on');
'glGrib::shell'->snapshot ('t850_%N.png');

my @grid = 'glGrib::shell'->get ('--grid');           # list of strings
my ($view) = 'glGrib::shell'->json ('--view');        # decoded JSON (array ref)
print 'glGrib::shell'->help ('set');                  # text

eval { 'glGrib::shell'->set ('--view.fov', 'abc') };
print "refused: $@" if ($@);
# refused: Option --view.fov : `abc' is not a valid ANGLE (not a number, or out of the range of floats)

'glGrib::shell'->stop ();
```

- One class method per command of the shell (`set`, `get`, `json`, `help`, `snapshot`, `sleep`,
  `window`, `clone`, `close`, `clear`, `goto`, `pick`, `list`, `resolve`), and `start`, `stop`.
  `'glGrib::shell'->commands ()` lists them.
- A command with a result returns a list of strings (in scalar context, their number); the others
  return nothing.
- `json` returns one decoded value per prefix (`my ($data) = ...`); it uses `JSON::XS` when
  installed (0.001 s instead of 0.116 s for the 300 kB of `json +base --`), `JSON::PP` (core)
  otherwise.
- `help` returns one string.
- Errors die with glgrib's message and a newline, without a Perl location (the message is meant to
  be shown as is, as in the GUI; a script that wants a location adds it). For a refused `set` it
  is the parser's message, without the `Failed to parse options :` of stderr, which is still
  printed. Other errors are prefixed with the command (`goto: no field`).
- Arguments are characters, encoded as UTF-8; results are decoded from UTF-8. A script with
  accented literals needs `use utf8`.

## Python: glGrib.shell

```python
import glGrib.shell as g

g.start ('--render.offscreen.on', '--grid.on')
g.set ('--view.fov', 12)                 # arguments converted with str ()
print (g.get ('--view.fov'))             # ['--view.fov', '12']
view, = g.json ('--view')                # decoded JSON, one per prefix
print (g.help ('set'))                   # str
try:
  g.set ('--view.fov', 'abc')
except RuntimeError as e:
  print ('refused:', e)
g.stop ()
```

The same functions, results and errors as in Perl (`RuntimeError` for every error). The extension
is `glGrib._shell` (two functions, `execute` and `commands`); `glGrib/shell.py` makes the functions
at import time; results are `str` (invalid UTF-8 is kept as surrogates).

## How a new shell command reaches the bindings

`Shell::getCommands ()` (`src/glGrib/Shell.cc`) is the only list. `command_t` has a new member,
`result ()`, true when the command has a result (it has a `process_` method, the one that prints
it in the shell). The XS function `glGrib::shell::_commands_` and the Python `_shell.commands`
return the name and this flag of each command; the modules make one method per entry when they
are loaded. Adding a line to the table (and a `process_` method if the command has a result) is
enough for both languages. Only three commands have a special case in the modules, by name: `set`
(dies), `json` (decoded), `help` (joined). `start` and `stop` are not shell commands
(`ShellInterpreter::execute`) and are added explicitly.

# The former names (deprecated, one release)

`glGrib::glfw` (`lib/glGrib/glfw.pm`) and `glGrib.glfw` (`lib/glGrib/glfw.py`) are now pure Perl
and pure Python on top of the new extensions, with the former behaviour:

| | `glGrib::glfw` (Perl) | `glGrib.glfw` (Python) |
|---|---|---|
| Methods | `start stop set get json snapshot window clone list resolve` | `start set sleep stop get window snapshot clone help json` |
| `set` refused | returns the message (K4), nothing when accepted | `None` |
| `json` | list of JSON strings | one string, a list of strings, or `None` |
| `help` | (none) | one string, a list, or `None` |
| Strings | bytes, passed as they are | `str` |
| Errors | die with glgrib's message | `RuntimeError` |

The only difference: the Perl methods are made when `glGrib::glfw` is loaded, not in `import`, so
`require glGrib::glfw` now gives them too. Both modules say in their documentation that they are
deprecated. The example scripts `src/python3/glfw/glGrib*.py` use `glGrib.shell`; the tests
`t/offline.t` and `t/window.t` still use `glGrib::glfw` (they test the alias), `t/shell.t` tests
`glGrib::shell`. `tools/tkdrive.pl` uses `glGrib::glfw`, so that its scenarios still run with the
Tk modules of former branches (`TKLIB`).

# The GUI

- `'glGrib::glfw'->` becomes `'glGrib::shell'->` in the 5 modules that call glgrib.
- `Tk::glGrib::set` calls `set` in an `eval`; when it dies, the dialog shows
  `glgrib refused the options, nothing was changed:` and the message, as before. An error of
  another kind from `set` (none is known) now goes to the same dialog instead of a Tk error.
- `base` and `getJson` use the decoded `json`; `use JSON` is gone from the GUI, and so is its
  dependency (`Makefile.PL`, Debian `glgrib-tk`).
- Text from glgrib is now characters, and text sent to glgrib is encoded as UTF-8: an accented
  title goes through `json`, the panels and `set` unchanged (checked with `set`/`get` and `json`
  in `kd2.pl`; not checked on screen).

# Build and packaging

- **Perl** (`src/perl5/glfw`, directory name unchanged): `glfw.xs` renamed `shell.xs` (module
  `glGrib::shell`, `_execute_` and `_commands_`); `lib/glGrib/shell.pm` (new) and
  `lib/glGrib/glfw.pm` (alias). `Makefile.PL`: `NAME glGrib::shell`, `JSON::PP` in `PREREQ_PM`;
  MakeMaker installs both `.pm` and both man pages. `MANIFEST`, `README` (was the h2xs stub),
  `Changes` (0.02). CMake (`src/perl5/CMakeLists.txt`): target `perl_shell`, `auto/glGrib/shell/shell.so`,
  both modules and the man pages `glGrib::shell.3pm`, `glGrib::glfw.3pm` (with `=encoding utf8`,
  which `pod2man` requires for the accented example).
- **Python** (`src/python3/glfw`): `glfw.cc` replaced by `shell.cc` (extension `glGrib._shell`);
  `lib/glGrib/shell.py`, `lib/glGrib/glfw.py`; `setup.py` installs the three (`glGrib` stays a
  namespace package); `makefile`: `build` is now phony (the directory `build` made `make` do
  nothing after the first build). CMake: target `python_shell` and the two `.py` files, in the
  build tree and at install.
- **Debian**: package names unchanged (`libglgrib-glfw-perl`, `python3-glgrib-glfw`; renaming them
  needs a transition, left to the maintainer). `libglgrib-glfw-perl.install` lists `shell.pm`,
  `glfw.pm`, `shell.so` and the two man pages; the Python `.install` takes the whole
  `dist-packages` and needs no change. `control`: descriptions name the new modules;
  `Recommends: libjson-xs-perl` for the Perl bindings; `libjson-perl` dropped from `glgrib-tk`.
- **Docs**: `SCRIPTING.md` (Python and Perl section rewritten, table of the former names),
  `BUILD.md`, the options of `CMakeLists.txt`, the README of `glGribTk`.
- An installed `glGrib/glfw.<soabi>.so` of a former version takes precedence over the new
  `glGrib/glfw.py` in the same directory (Python loads extensions first): an install over an old
  one outside a package manager should remove it.

# KD3 (a): MakeMaker build kept, KP6

The maintainer chose to keep `Makefile.PL` and `makefile` for the top-level `make` (KD3 a), with
the build fixes of KP6, applied to the module that holds both `glGrib::shell` and the alias:

- **Headers.** `Makefile.PL` declares `shell.o : shell.c $(wildcard <top>/include/glGrib/*.h)`
  (`depend`), so a changed header of glgrib rebuilds the XS: the stale module of K11 (a
  `glfw.so` older than `Shell.h` aborting in `malloc`) can no longer happen with `make`.
- **Target.** The `makefile` target was `blib/arch/auto/glGrib/glGrib/glfw.so`, a path that never
  exists; it is now a phony `all` that runs `make -f Makefile` (which tracks the sources and now
  the headers), and `Makefile` is regenerated when `Makefile.PL` changes.
- **Prefix.** `glgrib-tk` no longer sets `GLGRIB_PREFIX` to `/usr`: the data come from
  `GLGRIB_PREFIX` when it is set, otherwise from the prefix the module was built with (the tree
  for `make`, the install prefix for CMake). A build outside `/usr` no longer reads the shaders and
  `glGrib.db` of a Debian glgrib.
- **README** of `glGribTk`: `PERL5LIB=<prefix>/lib/perl5` for a CMake install outside `/usr`, and
  how to run from the tree (`tk.sh`, or `perl -I...`).
- **Debian.** `glgrib-tk` is `Architecture: all` (pure Perl).
- **MANIFEST.** `glGribANGLE.pm` added to that of `glGribTk`; that of `glGrib::shell` lists the
  new files.

The dead Debian branches of both `Makefile.PL` (K11) are left as they are.

# Checks

`tools/check.sh OUTDIR` (run with `env -u DISPLAY`, on its own Xvfb) keeps all its former checks
and adds three groups:

- `tools/kd2.pl` (offscreen, `glGrib::shell` and `glGrib::glfw` from the MakeMaker build), 15
  checks: every command listed by `help` is a method (14 commands), `commands ()` lists them with
  `start` and `stop`; `help` returns text; `json` returns one decoded array per prefix; a good
  `set` works; a bad one dies with exactly glgrib's message and a newline, and changes nothing;
  another error (`goto max` without a field) dies with `goto: no field`; the title
  `Température à 850 hPa, 3°C` comes back from `get` and from `json` as the same characters; the
  alias: `set` returns the message when refused and nothing when accepted, `json` returns a
  string, results are bytes, and it has the former methods only.
- `tools/kd2.py` (offscreen, the module built by `src/python3/glfw/makefile`; `PYDIR` for
  another one), 9 checks: the same for `glGrib.shell` with `RuntimeError`, and the alias
  `glGrib.glfw` (`set` returns `None`, `json` a string, the former functions only). Skipped, with
  a `skip` line, when no `glGrib._shell` is built.
- The GUI does not name `glGrib::glfw` any more.
- KP6: in a copy of `include/` and `src/perl5/glfw` under OUTDIR, `make` builds the module, then
  touching the copy of `Shell.h` makes `make -n` compile `shell.c` again (nothing to compile
  before the touch); `glgrib-tk` does not set `GLGRIB_PREFIX`; both MANIFESTs are complete.

Results on the branch (`make` at the top, then `make` in `src/python3/glfw`):

| Group | Checks | Result |
|---|---|---|
| K1, K2, K4 to K6, `panels`, `clicks`, `quit`, `wmclose` (FIXES.md) | 34 | ok |
| KD1 (KD1.md) | 34 | ok |
| K3 | 3 | skipped (needs a `palette-fixes` tree, as before) |
| KD2 Perl (`kd2.pl`) | 15 | ok |
| KD2 Python (`kd2.py`) | 9 | ok |
| KD2 GUI on `glGrib::shell` only | 1 | ok |
| KP6 | 4 | ok |
| **Total** | **97 ok, 0 failures** | |

The K4 scenario (`errors`) checks the dialogs on screen, now fed by the exception of `set`:
``DIALOG: glgrib refused the options, nothing was changed: Option --view.fov : `abc' is not a
valid ANGLE...``, the same for a wrong integer, an unknown palette and a wrong option typed in the
Text window, with the widgets back to glgrib's values afterwards. `tkdrive.pl` loads
`glGrib::glfw` itself (it relied on the GUI loading it).

Also checked:

- `prove -b t/shell.t t/offline.t` in `src/perl5/glfw`: 10 tests, PASS (`t/shell.t`: 9 tests of
  `glGrib::shell`, offscreen).
- **CMake**, in a scratch build directory outside the tree (`cmake -S $SRC -B build
  -DCMAKE_INSTALL_PREFIX=$TMPDIR/inst`, build, install): the build first failed on the man page of
  `glGrib::shell` (`pod2man`: non-ASCII before `=encoding`), fixed with `=encoding utf8`; then
  build and install succeed, and install `shell.pm`, `glfw.pm`, `auto/glGrib/shell/shell.so`,
  `glGrib::shell.3pm`, `glGrib::glfw.3pm`, and `glGrib/{_shell.cpython-312-x86_64-linux-gnu.so,
  shell.py,glfw.py}`. `kd2.pl` passes (15 of 15) with `-I<build>/perl5` and with
  `-I<prefix>/lib/perl5`; `kd2.py` passes (9 of 9) with `<build>/python3` and with
  `<prefix>/lib/python3.12/site-packages`.
- Not run: the Debian build, `make test` with a window (`t/window.t`), the scenario `leak`.

# What to test by hand

- `glgrib-tk --field[0].path share/glgrib/testdata/t1798/Z.grb` on a real display: a wrong value
  in a panel (View, `fov` = `abc`) shows the dialog with the option and glgrib's message; the
  value comes back after OK.
- An accented title (`--scene.title.on --scene.title.text 'Température'`) on the command line of
  `glgrib-tk`: the Scene panel and the Text window show it correctly; Apply keeps it.
- An existing script with `glGrib::glfw` or `glGrib.glfw` (for instance the user's own), unchanged.
- The Debian build (`dpkg-buildpackage`): the file lists of `libglgrib-glfw-perl`.

# Merge notes

- Branch `perltk-kd2` is on `perltk-kd1`; it touches `Shell.h` (one inline member of `command_t`):
  `make` does not track headers, so remove `src/glGrib/obj/*.o` after the merge (with KP6 the Perl
  module now follows the headers).
- A tree built before keeps `src/perl5/glfw/blib/arch/auto/glGrib/glfw/glfw.so` and
  `src/python3/glfw/build/.../glGrib/glfw.*.so`: harmless for Perl (the new `glfw.pm` does not
  load it); for Python, run `make clean` in `src/python3/glfw` once.
- Scripts and other branches that use `glGrib::glfw` keep working; new code should use
  `glGrib::shell`. The aliases can be removed one release later (two `.pm`/`.py` files and their
  lines in the build files).
- `tools/check.sh` (perltk) now also needs the Python module built (`make` in
  `src/python3/glfw`); it prints a `skip` line otherwise.
