# 9. Configuration and data files

## Where glgrib finds its files

Shaders, fonts, coastlines, landscapes, the database `glGrib.db` and `styles.json` are data files, named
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
`--palette.name cold_hot --palette.min 253.15 --palette.max 313.15` for the temperature. In each
database, glgrib looks for the FA name of the field, then its GRIB 2 parameter, then its `paramId`.

When a field is loaded (`--field[N].user_pref.on`, the default), its palette is the first found of:

1. the palette saved by the user (Ctrl-S), when it differs from the installed one;
2. the style of the parameter (`styles.json`, below);
3. the palette of the parameter in the installed `glGrib.db`.

The options given on the command line are kept. With `palette.name`, `min` or `max` given, the
styles are left out and `glGrib.db` completes the palette; a field given with its own
`palette.colors` or `palette.values` takes no preference. Differences (`diff.on`, the difference
mode) take no preference either: the palette of a parameter does not suit the difference of two of
its fields.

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

## Styles: styles.json

`share/glgrib/styles.json` gives ready-made styles for the usual parameters: temperature,
precipitation and its type, wind and gusts, pressure, geopotential, clouds. The colours come from
epygram (precipitation) and from the styles of ECMWF for Magics (most of the others).

- By default a field takes the **palette** of its style; its units and its type do not change.
- `--field[N].style.on` applies the **whole style**: the units (°C, hPa, dam, mm), the levels and
  the type (isobars every 5 hPa, geopotential every 4 dam). The options given still win; the values
  among them (`palette.min`, `contour.levels` ...) are in the units of the style, unless
  `units.name` is given.
- `--field[N].style.name NAME` takes this style whatever the parameter; a wrong name prints the list.
- `--field[N].user_pref.off` gives the plain palette, without preference nor style.

```sh
glgrib --field[0].path z500.grb --field[0].style.on
```

![Whole styles: geopotential at 500 hPa above the precipitation in 24 h](../../glgrib/samples/style_whole/TEST_0000.png)

The file has two parts:

```json
{
  "styles" :
  {
    "my_rain" : { "units" : "mm", "file_units" : "kg m-2", "levels" : [0, 1, 10, 100],
                  "colors" : ["#00000000", "#00ffff", "#0000ff"],
                  "palette" : "--palette.linear.on", "options" : "--type ISOFILL" }
  },
  "rules" :
  [
    { "style" : "my_rain", "fa" : ["SURFACCPLUIE"], "shortName" : ["tp"], "hours" : [0.5, 6] }
  ]
}
```

| Key of a style | Meaning |
|:--|:--|
| `units` | units of the values of the style (`units.name`, chapter 2) |
| `file_units` | units of the file, when it does not give them; for the fields found by their FA name, always |
| `levels`, `colors` | limits of the classes, and their colours (one less) |
| `palette` | other palette options (`--palette.name`, `min`, `max` in `units`) |
| `options` | options of the field for the whole style (type, contours) |

| Key of a rule | Meaning |
|:--|:--|
| `style` | name of the style |
| `fa`, `shortName`, `grib2`, `paramId` | lists of parameters, at least one: FA name (without the level: `TEMPERATURE` for `P85000TEMPERATURE`; `TEMPERATUR*`: the names which start so, as they are cut to 16 characters), GRIB 2 `discipline/category/number`; one match is enough |
| `typeOfLevel`, `level` | list of types of level; lowest and highest level (hPa for pressure levels) |
| `hours` | shortest and longest accumulation, in hours; `[0, 0]`: instantaneous |
| `step` | first and last forecast step, in hours |
| `vector` | `true`: winds given by their components, for the types VECTOR, STREAM and PARTICLE |

The name of a FA field is trusted more than its GRIB 2 message: its pressure level (`P85000`: 850 hPa)
and its units replace those of the message, which are wrong in some files. A cloud cover in % whose
maximum is 1 at most is taken as a fraction (`SURFNEBUL.HAUTE` in some files).

The first rule whose conditions are all met is taken: the most precise ones come first. A rule is
left out when the units of the field cannot be converted to those of the style. A file
`~/.glGribrc/styles.json` is read before the installed one: it needs only the styles and the rules
which are added or changed. `scripts/misc/styles.pl faFieldName.def` lists the FA fields which have
no style.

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
