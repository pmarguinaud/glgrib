---
title: "glgrib options: technical documentation and proposals"
subtitle: "master (7df2e5ff)"
date: 2026-12-24
---

# Summary

Every setting of glgrib is a member of a tree of C++ structs rooted at `glGrib::Options`
(`include/glGrib/Options.h`, 2,586 lines; `src/glGrib/Options.cc`, 1,118 lines). A traversal of
this tree, written once per class with the `DESC`, `BLOC` and `INCLUDE` macros, builds an
`OptionsParser`: a map from the option name (`--field[0].palette.min`) to an object that reads,
prints and compares the member it points to. That one map does a lot. It parses the command line
and the shell `set` command, prints `--help`, the man page and the JSON read by the Tk GUI, and
answers `get`. It also writes the options embedded in the snapshots, compares two option trees,
and stores the preferences of each field in `glGrib.db`.

The design is sound. A new option needs one struct member and one `DESC` line, and the help, the
man page, the shell and the GUI follow. Its weaknesses are in the details. Values are read with
`operator >>` and the errors are not checked. Values are printed with 6 significant digits. A
handful of hand-written lists repeat the tree. The preferences of `glGrib.db` override the shell.
Part 1 documents the code. Part 2 lists the problems, each reproduced by `tools/run.sh` on master.
Part 3 proposes fixes.

| # | Problem | Severity | Fix |
|---|---------------------------------|--------|--------|
| O1 | Invalid values are accepted silently: `--render.width abc` gives 0, `--coast.on false` and `--coast.on yes` both turn the coast **off**, a stray word goes to the previous option, `#` comments in option files become values | high | small |
| O2 | Crashes and exceptions on malformed input: a stray `}-` crashes the parser (segmentation fault); `--x` and the colour `red#ff` throw `std::out_of_range`; a malformed date gives month 0 | medium | small |
| O3 | Values printed with 6 significant digits; strings and lists not quoted: the options of a snapshot cannot be run again (`12.3456789` becomes `12.3457`, `"Hello world"` becomes two strings); `FLT_MAX`, the "not set" value of min and max, does not survive a round trip | medium | small |
| O4 | Names checked at parse time only for projections; field types, packing bits, backends, alignments and palettes are checked late or never; the help does not list the accepted values | medium | medium |
| O5 | User preferences (`glGrib.db`) come back after a shell `set`: `set --field[0].scale 1.01` after `set --field[0].palette.name cold_hot` restores the palette of the database | medium | small |
| O6 | Shell `set` applies only the blocks of a hand-written table: `geopoints`, `scene.interpolation`, `render.antialiasing`... are "not applied"; the table names `field[10]` and `field[11]`, which do not exist | medium | medium |
| O7 | Help: `geopoints[0,2,4,6,8]` all shown (625 of the 1,095 options of `--help-long`); defaults printed as `3.40282e+38`; `--help` exits with status 1; one obsolete, one undeclared and one unused member; wrong descriptions | low | small |
| O8 | Boilerplate: a new value type is added in 5 places (wrapper, 2 lists of `DEF_APPLY`, `type ()` declaration and definition); `optionBase` has 11 virtual methods, `OptionsCallback` 23 | low | medium |

# Part 1: how options work

## 1.1 The option tree

An options class derives from `OptionsBase` and holds plain members with their default values.
Sub-blocks are anonymous structs (`struct { bool on = false; } fill;`) or other options classes
(`OptionsFont font;`). Its `traverse` method, declared by `DEFINE`, describes the members:

```cpp
class OptionsMissing : public OptionsBase
{
public:
  DEFINE
  {
    DESC (on,      Enable);
    DESC (value,   Value to be considered as missing);
    DESC (epsilon, Tolerance for missing values);
  }
  bool on = false;
  float value = 0;
  float epsilon = 0;
};
```

| Macro (`Options.h:626-651`) | Effect |
|---|---|
| `DEFINE` | `virtual void traverse (const std::string & p, OptionsCallback * cb, const OptionsCallback::opt * o = nullptr)` |
| `DESC (a.b, text)` | `cb->apply (p, "a.b", this, "text", &a.b, o)`: one option named `p.a.b`, of the C++ type of `a.b` |
| `DESC_H (a.b, text)` | Same, hidden from the help |
| `BLOC (a, text)` | `cb->startBlock (p.a, ...)`: a pseudo-option of type `BLOCK`, used for the help and the JSON tree |
| `INCLUDE (a)` | `a.traverse (p.a, cb, o)`: the members of a sub-tree, prefixed by `a.` |
| `INCLUDE_N (a, text)` | `BLOC` then `INCLUDE` |
| `INCLUDE_H (a)` | `INCLUDE`, with every option of the sub-tree hidden |

The names come from the stringizing operator `#name`. `field[3]` is a valid name, and a
misspelt member does not compile. The descriptions are stringized too (`#desc`). They cannot hold
a comma, unbalanced parentheses or a quote, which is why many of them use `;`.

The root `Options` (`Options.h:2509`) contains 10 `OptionsField` (`field[0]`...`field[9]`) and 10
`OptionsGeoPoints`. It also holds one block each for `coast`, `cities`, `border`, `rivers`,
`render`, `landscape`, `grid`, `ticks`, `scene`, `view`, `colorbar`, `mapscale`, `arrowkey`,
`departements`, `shell` and `land`, plus `review` and `diff`. The fixed-size vectors are
traversed element by element: `INCLUDE (field[0]); INCLUDE_H (field[1]); ...`.

Some numbers, from `tools/count.cc`:

| | |
|---|---|
| Options of a traversal of `Options` | 3,481 (2,263 hidden) |
| Options of one copy of each block | 658 (`field` 170, `geopoints` 141, `scene` 67, `ticks` 35...) |
| By type | `FLOAT` 1,127, `BOOLEAN` 917, `COLOR` 317, `BLOCK` 311, `STRING` 220, `INTEGER` 180, `FLOAT-LIST` 135, `PATH` 76, `FIELD-REF` 41, 14 other types |
| `sizeof (Options)` | 3,816 bytes, plus the heap of strings and vectors |
| Traversal into a new `OptionsParser` | 1.6 ms |
| `OptionsField == OptionsField` | 0.25 ms |

## 1.2 Value types

| C++ type | `type ()` | Text form |
|---|---|---|
| `bool` | `BOOLEAN` | no value: `--a.on` sets it, `--a.off` clears it |
| `int`, `float` | `INTEGER`, `FLOAT` | `operator >>` |
| `std::string` | `STRING` | the token as is |
| `std::vector<T>` | `T-LIST` | every following token, appended |
| `OptionColor` | `COLOR` | `#rrggbb`, `#rrggbbaa`, a name (5 built in, the others in table `COLORS` of `glGrib.db`) |
| `OptionDate` | `DATE` | `YYYY/MM/DD_hh:mm:ss` |
| `OptionScale`, `OptionLongitude`, `OptionLatitude`, `OptionAngle` | `SCALE`, ... | floats (`OptionFloatLike`); the type changes only the help |
| `OptionPath`, `OptionFieldRef`, `OptionFieldType`, `OptionPaletteName` | `PATH`, ... | strings (`OptionStringLike`) |
| `OptionProjection`, `OptionTransformation`, `OptionLandscapeProjection` | `PROJECTION`, ... | strings, checked by their `operator >>` |
| `OptionBlock` | `BLOCK` | none (pseudo-option of `BLOC`) |

Every boolean is named `*.on`. `optionTmpl<bool>::asOption` relies on this: it replaces the last
3 characters of the name with `.on` or `.off`.

## 1.3 The parser

`OptionsCallback` (`Options.h:441`) has one virtual `apply` per value type (23, generated by
`DEF_APPLY`) and `startBlock`. Its only implementation is `OptionsParser` (`Options.h:485`).
Its `apply` creates an `optionTmpl<T>` (scalar) or `optionTmplList<T>` (vector) holding the name,
the description and **a pointer to the member**. It stores that object in `name2option` (a
`std::map`) and appends its name to `listoptions`, which keeps the order of declaration. Parsing
therefore writes straight into the struct the parser was built from. A parser is cheap enough to
be built for each use (1.6 ms), and nobody keeps one.

`optionBase` (`Options.h:255`) is the interface of an option:

| Method | Use |
|---|---|
| `hasArg ()` | 0 for booleans, 1 otherwise |
| `set ()`, `set (value)` | set a boolean; read one value (`std::stringstream >> *value`; `push_back` for lists) |
| `clear ()` | before an option is read: a list is emptied, a boolean set to false |
| `asString ()`, `asJSON ()`, `asOption ()` | the value; the value in JSON; `--name value` |
| `isEqual (other)` | compare with the same option of another parser (`dynamic_cast`) |
| `type ()`, `hasHelp ()`, `hidden`, `desc` | help |

## 1.4 Command-line syntax

`OptionsParser::parse` (`Options.cc:461`) reads the tokens of `argv` one by one:

| Token | Effect |
|---|---|
| `--a.b` (known) | becomes the current option; cleared (`clear ()`); a boolean is set |
| `--a.off` | the boolean `--a.on` is cleared |
| `value` | `set (value)` on the current option. A list appends it. A scalar is overwritten, so the last value wins |
| `--{file}` | the tokens of `file` (split by `OptionsUtil::nextToken`, with `'...'`, `"..."` and `\`) are inserted here |
| `--a.b-{` ... `}-` | group: `a.b.` is prepended to the options until `}-`; groups nest |
| `--help`, `--help-long`, `--json`, `--pod` | print and return false |
| anything else | `Unknown option` or `no valid option for`: the message is printed and `parse` returns false |

The names of the options given are collected in `seen`.

`Options::parse` (`Options.cc:657`) adds three shortcuts before the general case.
`glgrib file` opens the file: a GRIB or FA field gets a colour bar, a grid and coastlines, a
whole FA file starts review mode, and anything else is run as a shell script. `glgrib --diff f1 f2`
starts diff mode. After parsing, the options given under `--field[i]` are copied, without the
prefix, into `field[i].seen`.

## 1.5 Uses of the parser

![The option tree and the uses of its parser](fig/flow.pdf){width=100%}

| Use | Code | What it does |
|---|---|---|
| Command line | `glGrib.cc:29`, `Options::parse` | as above |
| Help | `getHelp`, `getHelpShort`, `getPOD` | the options in declaration order, without the hidden ones; the man page is `glgrib --pod` piped to `pod2man` |
| JSON | `getJSON`, `--json`, shell `json` | `[name, type, description, value]` for each option; read by the Tk GUI (`Tk/glGrib.pm`, `json2tree`) |
| Shell `get` | `Shell::do_get`, `getValue` | name and value of the options under a prefix; `+diff` keeps the options different from the defaults, `+base` shows the defaults |
| Shell `set` | `Shell::do_set` | see 1.6 |
| Snapshot | `Render.cc:35`, `getOptionsString` | the options different from the defaults, joined by spaces, in the `Options` text chunk of the PNG |
| Comparison | `operator== (OptionsBase, OptionsBase)` | two traversals, the `getValue` strings compared; used by `Ticks::reSize` for `OptionsView` |
| Preferences | `Field::getUserPref`, `Field::saveOptions` | see 1.7 |
| Completion | `ShellRegular` | the names of all options, for readline |

## 1.6 Shell `set`

`Shell::do_set` (`Shell.cc:142`) copies the options of the scene (`Scene::getOptions` gathers
them back from the objects), parses the arguments into the copy, and dispatches the options seen.
A table maps prefixes to setters (`--view` → `Scene::setViewOptions`, `--field[2].palette` →
`setFieldPaletteOptions`, and so on). Each option goes to the setter with the longest matching
prefix, and a setter called through a shorter prefix is not called again. Options without a setter
produce the warning `the following options where not applied`. A setter rebuilds its object from
the whole block, so `set --coast.lines.color red` rebuilds the coastlines.

## 1.7 User preferences

With `--field[i].user_pref.on`, the default, `Field::create` loads the metadata of the field.
It then looks up `glGrib.db` for a string of options, by FA name in `CLNOMA2OPTIONS` (44 rows)
or by GRIB2 parameter in `GRIB2OPTIONS` (7 rows), for example
`--palette.name cloud --palette.min 0.0 --palette.max 100.0` for the cloud cover.
`OptionsField::parseUnseen` parses it and skips the options in `field[i].seen`, so the command line
wins. `Field::saveOptions`, bound to a key of the GLFW window, writes the options of the field
that differ from the defaults (`asOption`) back into the database.

## 1.8 Adding an option

1. Add the member, with its default, to the options class.
2. Add `DESC (member, description)` to its `traverse`, at the place it should have in the help.
3. Read it where it is used, from the copy of the options kept by the object.
4. If it must change from the shell, check that the block has a setter in `Shell::do_set` and
   that the object reads it again in that setter.

A new value type needs a wrapper class with `operator <<` and `operator >>`, one `DEF_APPLY` line
in `OptionsCallback` and one in `OptionsParser`, a `type ()` specialisation declared in
`Options.h` and defined in `Options.cc`, and for string-like types `asJSON` and `asOption`
specialisations.

# Part 2: problems

The outputs below are made by `tools/run.sh`, run from the top of the source tree after a build
of master. `tools/getopt.cc` parses its arguments into an `Options` and prints the options under
the prefixes it is given.

## O1: invalid values are accepted silently

`optionTmpl<T>::set` reads with `in >> *value` and checks nothing. The `try`/`catch` around it
catches nothing, because the stream does not throw. Since C++11 a failed `operator >>` stores 0,
and a partial read stops quietly:

```
$ getopt --render.width abc                  --render.width 0
$ getopt --field[0].palette.min 1e3x         --field[0].palette.min 1000
$ getopt --coast.on false                    --coast.off
$ getopt --coast.on yes --render.width 640 stray
                                             --coast.off  --render.width 0
```

A boolean takes no value, but a word after it is still given to `set (value)`. That call is the
generic one, `in >> bool`, which fails and stores false. So `--coast.on yes` turns the coast off.
Likewise, a word after a scalar option overwrites its value, so `stray` gives a width of 0. The
option files have no comments: `--render.width 640 # comment` gives a width of 0. None of these
errors is reported.

## O2: crashes and exceptions

| Input | Result | Cause |
|---|---|---|
| a `}-` without a group | segmentation fault | `ctx.pop_back ()` on an empty vector (`Options.cc:512`) |
| `--x` (unknown, under 4 characters) | `basic_string::substr: __pos (which is 18446744073709551615)` | `arg.substr (arg.length () - 4, 4)` to look for `.off` (`Options.cc:575`) |
| colour `red#ff` | `basic_string::substr: __pos (which is 4) > this->size() (which is 3)` | `name.substr (len-2)` on the name already cut, instead of `n` (`Options.cc:347`) |
| colour `red#80` | `Cannot find color 'red#80'` | the alpha suffix is accepted only if its two digits are letters (`isalpha`) |
| date `2026-12-24` | `2026/00/00_00:00:00`, no error | `sscanf` result not checked (`Options.cc:222`) |

The alpha suffix `name#aa` that `colorByName` looks for cannot work: either it throws or the colour
is not found.

## O3: values printed with 6 significant digits; no quoting

Values are printed with `ostream << value`, which keeps 6 significant digits. `get`, the
snapshots, `asOption` (preferences) and `operator==` all use this text form:

```
$ getopt --view.lon 12.3456789                --view.lon 12.3457
```

The PNG of `glgrib-egl ... --scene.text.s "Hello world" --view.lon 12.3456789` holds:

```
... --scene.text.s  Hello world --scene.text.x 0.1  --scene.text.y 0.5  --view.lon 12.3457
```

`getOptionsString` joins the bare values: the string `Hello world` comes back as two strings,
and a path with a space would break as well. The `asOption` form used by the preferences quotes
each element, but lists print every element with a trailing space (`"0.1 "`).

The "not set" value of `palette.min`, `contour.min` and the like is `+FLT_MAX`. It prints as
`3.40282e+38`, which reads back as a smaller number. `Palette::isDefaultMin` tolerates the
difference (`x > 0.9 * defaultMin ()`), but `GeoPoints.cc:626` compares with `==`. A value
copied from `get +base` back into `set` therefore stops being "not set".

`operator==` compares these strings too. Two views that differ beyond the sixth digit compare
equal, and the labels of `Ticks` are then not recomputed. That is harmless at the sizes involved,
but it is not a comparison of values.

## O4: names and ranges not checked

Only `view.projection`, `view.transformation` and `landscape.projection` are checked when they
are read (`Options.cc:18-45`, added by PR #26). The other closed sets are strings checked late
or never:

| Option | Accepted | Checked |
|---|---|---|
| `field[i].type` | `SCALAR VECTOR STREAM PARTICLE CONTOUR ISOFILL VERTICAL`, any case | in `Field::create`; the field is dropped with `Cannot load field` (fatal only with `fatal.on`); the description omits `ISOFILL` |
| `field[i].scalar.pack.bits` | 8, 16, 32 | in `Field::create`, same |
| `field[i].palette.name` | names of table `PALETTES` | when the palette is built |
| `render.backend` | `auto glfw egl` | at start |
| `scene.text.side`, `scene.title.a`, `scene.text.a`, `image.align`, `landscape.format`, `lines.format` | fixed sets | where used, if at all |

Numbers are not checked at all: `render.width 0` and negative sizes, levels or densities are
accepted. The help gives the type but not the accepted values.

## O5: user preferences come back after a shell `set`

`field[i].seen` is filled once, from the command line. A shell `set` that rebuilds a field
(`setFieldOptions`) goes through `Field::create` again, which applies the preferences of
`glGrib.db` to every option not in `seen`. Any value previously set from the shell is replaced
(`tools/pref.cmd`, total cloud cover `N.grb`, preference `--palette.name cloud`):

```
set --field[0].palette.name cold_hot
get --field[0].palette.name                   --field[0].palette.name cold_hot
set --field[0].scale 1.01
get --field[0].palette.name                   --field[0].palette.name cloud
```

The first `set` works only because `--field[0].palette` has its own setter, which changes the
palette without recreating the field.

## O6: shell `set` limited to a hand-written table

The setters of `Shell::do_set` are listed by hand: 28 entries (27 prefixes, `--land` is registered
twice) plus `field[j]` and `field[j].palette`. Other options are parsed and then dropped with a warning
(`tools/notapplied.cmd`):

```
set --geopoints[0].points.size.value 4      not applied
set --scene.interpolation.on                not applied
set --render.antialiasing.off               not applied
```

There is no setter for `geopoints` (all the observation work of PRs #29-#36), `scene.travelling`,
`scene.interpolation`, `scene.select`, `scene.center`, `render.*` other than size, title and
position, `review`, `diff` and `shell` other than `prompt.on`. The macro `SFO` also registers
`field[10]` and `field[11]`, which do not exist: only the absence of such options keeps the
lambdas from indexing past the vector. The prefixes are matched without a `.` boundary, so `--land`
also matches `--landscape...`. The longer `--landscape` entry wins, so no harm is done today.

The same knowledge is repeated by hand elsewhere: `Scene::getOptions` lists the objects whose
options it reads back, and `Scene::setup` the setters called at start. Adding a block means
editing all three.

## O7: help and declarations

- `Options::traverse` writes `INCLUDE (geopoints[0]); INCLUDE_H (geopoints[1]); INCLUDE (geopoints[2]); ...`:
  geopoints 0, 2, 4, 6 and 8 are shown, 5 × 125 = 625 of the 1,095 options listed by `--help-long`.
  For `field` only `field[0]` is shown, which was clearly the intent.
- Defaults that mean "automatic" print as numbers: `--field[0].palette.min : FLOAT : 3.40282e+38`.
- `glgrib --help` and `--help-long` exit with status 1, as for an error.
- `landscape.orography` (`Options.h:1561`) has no `DESC`: it is not an option, and nothing reads it.
  `Options::font` (`Options.h:2576`) is declared but not described or used. `view.clip.dlon` is
  "Obsolete and ignored".
- `OptionsLines` describes `color` and `scale` as "Coastlines color/scale" for rivers, borders and
  départements alike; `field.type` omits `ISOFILL`.
- `field[i].seen`, a `std::set` that is not an option, sits in the option struct and is copied with it.

## O8: boilerplate

Each value type appears in two lists of `DEF_APPLY` (23 lines each). It also needs a declared and
a defined `type ()` specialisation, and some types need `asString`, `asJSON` and `asOption`
specialisations (40 declarations at `Options.h:390-434`). `optionBase` has 11 virtual methods,
some of them non-`const` for no reason (`type ()`, `hasHelp ()`), and `isEqual` wraps a
`dynamic_cast` of pointers in a `try` that cannot catch anything. `OptionsCallback` exists for a
single implementation. `OptionBlock` options hold a null pointer that `asString` and `isEqual`
dereference (`*value`), which works only because the operators ignore their argument. The parser
error goes to `std::cout`, not `std::cerr`.

# Part 3: proposals

## P1: strict values (O1, O2)

- `optionTmpl<T>::set`: after `in >> *value`, require `in` not failed and only blanks left
  (`in >> std::ws; in.eof ()`). Otherwise throw `Option --render.width : 'abc' is not an INTEGER`.
- Booleans: a word after a boolean, or a second word after a scalar, is an error:
  `--coast.on takes no value ('yes')`, `--render.width takes one value (640 stray)`.
- `--{file}`: ignore the text from an unquoted `#` to the end of the line.
- Fix the crashes: `}-` without a group is an error; test the length before looking for `.off`;
  `colorByName` takes the alpha suffix from `n` and accepts any two hexadecimal digits; `OptionDate::parse`
  checks that `sscanf` read 6 fields (or 3 for a date alone) and that the fields are in range.
- Errors go to `std::cerr` with the option name; the program exits with status 1.

Risk: command lines that worked by accident will now fail. The tests of `scripts/runtest.pl` and
the samples of `share/doc/glgrib` would be run first to find them.

## P2: exact text form (O3)

- Print floats with `std::numeric_limits<float>::max_digits10` (9) digits, through one helper used
  by `asString`, `asJSON` and `asOption`. Every float then reads back to the same value.
- `getOptionsString` and `get` use `asOption`, which quotes. Lists print their elements
  without the trailing space.
- Print the sentinel `±FLT_MAX` as `auto`, and accept `auto` when parsing. The help then shows
  `palette.min : FLOAT : auto`. `GeoPoints.cc:626` uses `Palette::isDefaultMin`.
- `operator==` compares the values with `isEqual`, not their text.

A test would check that `glgrib $(options of any snapshot)` gives the same image.

## P3: enumerations and ranges (O4, O7)

A `DESC_E (name, desc, {"SCALAR", "VECTOR", ...})` macro, or a generic
`OptionEnum<Tag>` like `OptionProjection`, would hold the accepted values, so that:

- the value is checked and upper-cased when it is read, with the accepted values in the message;
- `--help`, the man page and the JSON list them, so that the Tk GUI can offer a menu;
- `Field::create` and the others compare with a known set.

The candidates are `field.type`, `scalar.pack.bits`, `render.backend`, the alignments, `text.side`,
`landscape.format` and `lines.format`. An optional range (`DESC_R (width, desc, 1, 16384)`) would
catch sizes and counts that make no sense. Palette names stay free but are checked at parse time
against `PALETTES`.

## P4: preferences and `set` (O5)

`Shell::do_set` adds the field options it has just parsed to `field[i].seen`. A value set from
the shell then wins over the database, like a value given on the command line. That is a
three-line fix. A cleaner fix is described in P6.

## P5: generic `set` (O6)

The table of setters becomes data of the tree. Each block registers its setter where it is
declared, for example through an optional `SETTER (Scene::setGeoPointsOptions)` in its
`traverse`. Alternatively, `do_set` falls back to rebuilding the whole scene with
`Scene::setup (opts)` for an option without a setter, which is slow but always right. Either way
`geopoints`, `render.antialiasing` and the scene animations become settable, and `field[10]` and
`field[11]` disappear. The prefix match requires a `.` or the end of the name after the prefix.

## P6: the origin of each value (O5, O7)

`seen` is a partial answer to "where does this value come from?". The parser could record, for
each option, its origin: default, command line, preference, or shell. Then:

- the preferences apply only to options at their default, which fixes O5 without `seen`;
- `get` could show the origin (`--field[0].palette.name cloud   # glGrib.db`);
- `seen` leaves the option struct.

## P7: less boilerplate (O8)

`DESC` calls a template function instead of an overloaded virtual:

```cpp
template <typename T>
void describe (OptionsCallback * cb, const std::string & path, const char * name,
               const char * desc, T * value, const OptionsCallback::opt * o)
{
  cb->add (path, name, makeOption (path, name, desc, value), o);   // optionTmpl<T> or optionTmplList<T>
}
```

`OptionsCallback` then has one virtual `add (..., std::unique_ptr<optionBase>)`. A traits
template `OptionType<T>::name` replaces the `type ()` specialisations, and the string-like
specialisations of `asJSON` and `asOption` collapse into one overload on `OptionStringLike`.
A new type then needs its wrapper and one traits line. The two `DEF_APPLY` lists and about 150
lines of specialisations go away. `optionBase` methods become `const`, and `BLOCK` gets its own
small class without a value pointer. Nothing visible changes: the help, the JSON and the man page
must stay byte for byte the same, which is easy to check.

## P8: help and declarations (O7)

- `INCLUDE_H (geopoints[i])` for i > 0, as for `field`. `--help-long` goes from 1,095 to 595 options.
- `--help`, `--help-long`, `--json` and `--pod` exit with status 0.
- `--help-long PREFIX` shows only the options under PREFIX, as the shell `help` command already does.
- Remove `landscape.orography`, `Options::font` and `view.clip.dlon`, or describe the first one
  if the orography exaggeration should be an option. Fix the descriptions of `OptionsLines` and
  `field.type`.

## Order

| Proposal | Fixes | Effort | Visible change |
|---|---|---|---|
| P1 strict values | O1, O2 | small | errors where there were silent mistakes |
| P2 exact text form | O3 | small | longer numbers in `get` and snapshots; `auto` |
| P8 help | O7 | small | shorter help, exit status 0 |
| P4 preferences and `set` | O5 | small | shell values stay |
| P5 generic `set` | O6 | medium | more options settable from the shell |
| P3 enumerations | O4 | medium | values listed in the help, checked early |
| P7 boilerplate | O8 | medium | none |
| P6 origin of values | O5, O7 | medium | `get` shows the origin |

P1, P2, P4 and P8 are each a few dozen lines and can go together in one PR, with tests for the
cases of `tools/run.sh`. P7 is best done before P3, because it makes a new value type cheap.
