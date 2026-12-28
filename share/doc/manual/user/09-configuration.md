# 9. Configuration and data files

## Where glgrib finds its files

Shaders, fonts, coastlines, landscapes and the database `glGrib.db` are data files, named
relative to a data directory (`coastlines/gshhg/GSHHS_bin/gshhs_h.b`, `fonts/dejavu-sans.sdf.txt`).
glgrib looks for each one in this order, and takes the first found:

1. the current directory;
2. `~/.glGribrc`, the user directory;
3. `$GLGRIB_PREFIX/share/glgrib`, when the environment variable `GLGRIB_PREFIX` is set;
4. the data directory glgrib was built for (the source tree with make, the install prefix with
   CMake);
5. `share/glgrib` next to the directory of the executable (`bin/../share/glgrib`).

A copy in `~/.glGribrc` thus replaces an installed file for one user; `GLGRIB_PREFIX` points a
moved installation to its data. The shell command `resolve FILE` prints the path chosen.

## glGrib.db

`share/glgrib/glGrib.db` is an SQLite database:

| Table | Content |
|:--|:--|
| `PALETTES` | the 339 named palettes: `name`, `hexa` (8 hexadecimal digits per colour, the first one for missing values), `kind` (`gradient` or `classes`) |
| `COLORS` | named colours (`red`, `darkblue` ...) for the options of type colour |
| `CITIES` | cities: name, longitude, latitude, population |
| `CLNOMA2OPTIONS` | preferences of fields by FA name (`SURFTEMPERATURE`) |
| `GRIB2OPTIONS` | preferences by GRIB 2 parameter (`discipline`, `parameterCategory`, `parameterNumber`) |
| `PARAMID2OPTIONS` | preferences by ecCodes `paramId` (GRIB 1 and 2) |

### Preferences

A preference is a list of palette options for a parameter, for instance
`--palette.name cold_hot --palette.min 253.15 --palette.max 313.15` for the temperature. When a
field is loaded (`--field[N].user_pref.on`, the default), glgrib looks for its FA name, then its
GRIB 2 parameter, then its `paramId`, and applies the palette options found, except those given on
the command line. A field given with its own `palette.colors` or `palette.values` takes no
preference. Differences (`diff.on`, the difference mode) take no preference either: the
palette of a parameter does not suit the difference of two of its fields.

Ctrl-S in a window saves the palette of the selected field: the first time, the installed database
is copied into `~/.glGribrc/glGrib.db`, which then comes first in the search order; the
preference is written under the FA name, or the GRIB 2 parameter and the `paramId`. To go back to
the installed preferences, remove `~/.glGribrc/glGrib.db`.

Preferences and palettes can also be edited with `sqlite3`:

```sh
sqlite3 ~/.glGribrc/glGrib.db \
  "INSERT OR REPLACE INTO PARAMID2OPTIONS VALUES (167, '--palette.name cold_hot --palette.min 253.15 --palette.max 313.15');"
sqlite3 ~/.glGribrc/glGrib.db \
  "INSERT INTO PALETTES (name, hexa, kind) VALUES ('mine_3', '00000000ff0000ff00ff00ff0000ffff', 'classes');"
```

## Options

All the options are listed in the [option reference](../reference/options.md), generated from
`glgrib --help-long`. On the command line:

- `--group.option VALUE`; a boolean is `--group.option.on` or `--group.option.off`;
- `--group-{ --option1 V1 --option2 V2 }-` sets several options of one group;
- lists take several values (`--field[0].path a.grb b.grb`, `--field[0].palette.colors red blue`);
- `glgrib --help-long PREFIX` prints the options under a prefix with their defaults, and
  `glgrib --json` all of them in JSON;
- options that need a value in a range or a set of words are checked: a wrong value is refused
  with the accepted values.

Long command lines are better kept in a script (the shell, chapter 8), a shell variable, or a
file read with `$(cat FILE)`.

## Environment

| Variable | Effect |
|:--|:--|
| `GLGRIB_PREFIX` | an installation prefix: data in `$GLGRIB_PREFIX/share/glgrib` |
| `DISPLAY`, `WAYLAND_DISPLAY` | without either, glgrib renders off screen with EGL (`--render.backend auto`) |
| `HOME` | the user directory `~/.glGribrc` and the shell history `~/.glGribHistory` |
| `ECCODES_DEFINITION_PATH` | ecCodes definitions, for GRIB with local tables |

## See also

- [Getting started](01-getting-started.md) (installation, backends)
- Technical, [chapter 2](../technical/02-options.md): how options are declared and parsed
