---
title: "glgrib options: fixes"
subtitle: "branch options-fixes, from master (7df2e5ff)"
date: 2026-12-24
---

# Summary

This branch fixes the problems O1 to O8 of `OPTIONS.pdf` by implementing proposals P1 to P5,
P7 and P8. P6 (the origin of each value) is not implemented: P4 is enough to fix O5.
`tools/check.sh` checks each fix (43 cases, all passing). `tools/dumptests.pl`,
`parsetests.cc` and `dbopts.cc` parse the test command lines and the stored preferences. All 278 command lines of
`scripts/runtest.pl` and the 51 option strings stored in `glGrib.db` parse with the new rules.
The 207 tests were rendered before and after the change (section "Rendering").

| # | Problem | Fix |
|---|---|---|
| O1 | invalid values accepted silently | numbers read strictly; a value after a boolean, or a second value after a scalar, is an error; comments in option files |
| O2 | crashes and exceptions | `}-` without a group, unclosed groups, short names, `name#aa` colours, dates checked |
| O3 | 6 digits, no quoting | shortest exact form of floats; snapshots quote every value |
| O4 | names not checked | accepted values declared with the option (`DESC_C`), ranges (`DESC_R`), palette names checked; listed by the help |
| O5 | preferences override the shell | `set` records the options it gives to a field |
| O6 | `set` limited | setters for geopoints, scene travelling, selection and centring, fullscreen; options read only at start named as such |
| O7 | help | one copy of `geopoints`; `unset` defaults; exit status 0; `--help-long PREFIX`; dead members removed |
| O8 | boilerplate | one traits template per value type; one virtual in `OptionsCallback` |

One more bug was found on the way: `SQLite.cc` returned the strings of `glGrib.db` with their
terminating null character. The old colour code ignored it because it used `sscanf`, but the strict
parser does not.

# Changes

## Values (O1, O3, O4, O8)

Each value type has an `OptionValue<T>` (`Options.h`) with `read`, which throws on any text that
is not a whole valid value, and `write`, which gives the text `read` takes back to the same value.
It also has `help`, the default shown by the help, and `number`, for range checks. Floats are
written with the fewest digits that read back to the same float: `0.1` stays `0.1`, while
`12.3456789` is written as `12.345679`, which is the float it denotes. Numbers are read in the
classic locale. `OptionFloatLike` and `OptionStringLike` wrappers need only a `typeName`. The two
lists of 23 `DEF_APPLY`, the 40 specialisations and the per-type `apply` virtuals are gone.
`DESC` calls `makeOption`, a template that picks `optionTmpl<T>`, `optionTmplList<T>` or
`optionBool`. `OptionsCallback` has a single `add`. Blocks are an `optionBlock` without a value
pointer. The changes in numbers:

| | master | branch |
|---|---|---|
| `Options.h`, lines | 2,586 | 2,642 (traits, comments, `DESC_C`/`DESC_R` declarations) |
| Places to edit for a new value type | 5 | 1 (`OptionValue` specialisation, or `typeName` for a wrapper) |
| Virtual methods of `OptionsCallback` | 24 | 1 |

A list of accepted values (`DESC_C (type, "SCALAR VECTOR ...", Field type)`) or a range
(`DESC_R (width, 1, 32768, Window width)`) is checked when the value is read, and listed by
the help and the man page. Strings are compared regardless of case and stored as declared, so
`--view.projection latlon` gives `LATLON`. Declared lists: `field.type`, `scalar.pack.bits`,
`vector.arrow.kind`, `ticks.lines.kind`, `render.backend`, `view.projection`,
`view.transformation`, `landscape.projection`, `landscape.format`, `lines.format`, the
alignments of `scene.title`, `scene.text` and `scene.image`, and `scene.text.side`. Ranges:
`render.width`, `render.height`, `offscreen.frames`, `interpolation.frames` and
`travelling.frames`. Palette names must be built in or in table `PALETTES`
(`OptionPaletteName::check`). The old `operator >>` checks of the projections are replaced by
the lists.

```
$ glgrib --render.width abc
Failed to parse options : Option --render.width : `abc' is not a valid INTEGER (not an integer)
$ glgrib --coast.on yes
Failed to parse options : Option --coast.on takes no value (`yes'); use --coast.on or --coast.off
$ glgrib --field[0].type SCALER
Failed to parse options : Option --field[0].type : `SCALER' is not a valid FIELD-TYPE
  (accepted values : SCALAR VECTOR STREAM PARTICLE CONTOUR ISOFILL VERTICAL)
```

Colours, dates and listed values are read without the blanks around them, because the
preferences already stored in `glGrib.db` hold lists such as `"#000000ff "`, written by the old
list printer.

## Command line (O1, O2)

- A word after a boolean, or a second word after an option taking one value, is an error. Lists
  still take every word up to the next option.
- In a file read with `--{file}`, a `#` at the start of a word and followed by a blank or the end
  of the line starts a comment. `#ff0000` is still a colour.
- `}-` without a group, and a group still open at the end, are errors (the first one crashed).
- Unknown options of any length are reported as such.
- A block name given alone (`--view.clip`), as written by the old `get`, is accepted and does
  nothing. A value after it is an error.
- Colours: `name#aa` works for every name, with any two hexadecimal digits. Hexadecimal colours
  are checked digit by digit.
- Dates: `YYYY/MM/DD_hh:mm:ss` or `YYYY/MM/DD`, with every field in range.
- Errors go to `std::cerr`. `--help`, `--help-long`, `--json` and `--pod` exit with status 0,
  through `Options::helpShown`.

Two tests of `scripts/runtest.pl` gave extra words: `offscreen` (`--field[0].scale 1.03 1.03 1.03`,
and three palettes) and `southamerica` (`--field[0].palette.linear.on 1000.`). Their command lines
are corrected to what the old parser used, so their images do not change. `MISC.md` and
`SCALAR.md` are updated accordingly.

## Snapshots and comparisons (O3)

`getOptionsString` (`Render.cc`) is now `opts.asOption (defaults)`: every value quoted, lists
element by element. The options of a snapshot can be given back to glgrib:
`tools/check.sh` renders an image, reads its `Options` chunk, renders it again from those
options, and finds no pixel of difference. Example:

```
--field[0].path "share/glgrib/testdata/t1198c2.2/N.grb" --field[0].palette.name "cloud"
--field[0].palette.min "0" --field[0].palette.max "100" ... --scene.text.on
--scene.text.s "Hello world" --scene.text.x "0.1" --scene.text.y "0.5" --view.lon "12.345679"
```

`operator==` and the "different from the defaults" filters compare values (`isEqual`), not
text. The largest float, which means "not set", now reads back to itself. `GeoPoints` uses
`Palette::isDefaultMin` like the other code.

## Shell `set` (O5, O6)

`Shell::do_set` builds its table of setters with prefixes, plus one entry per field and per
geopoints set, in a loop: `field[10]` and `field[11]` are gone. Prefixes match only up to a `.`.
The new entries are:

| Prefix | Setter |
|---|---|
| `--geopoints[j]` | `Scene::setGeoPointsOptions` (after the fields, for observation minus model) |
| `--scene.travelling`, `--scene.select`, `--scene.center` | `Scene::setSceneOptions`, which now copies them, changes the current field and centres the view |
| `--render.fullscreen` | `Render::setOptions` |

The other options of `render`, `scene.interpolation`, `shell`, `review` and `diff` are read
when glgrib starts. They produce
`Warning: the following options cannot be changed once glgrib has started`. Anything else left
over still gives `the following options were not applied`.

The options given to a field are added to its `seen` set, both in the options of the new field
and through `Scene::addFieldSeen` when only the palette changes. The preferences of `glGrib.db`
no longer replace them when the field is created again:

```
set --field[0].palette.name cold_hot
set --field[0].scale 1.01
get --field[0].palette.name                   --field[0].palette.name cold_hot
```

## Help (O7)

- `geopoints[1]` to `geopoints[9]` are hidden: `--help-long` lists 594 options instead of 1,095.
- Defaults equal to the largest float show as `unset`.
- `--help-long PREFIX` shows the options under a prefix, including hidden ones:
  `glgrib --help-long --field[3].palette`.
- Accepted values and ranges are listed (`Values : ...`).
- `landscape.orography` and `Options::font`, which were never read, are removed.
  `view.clip.dlon` is hidden (still accepted, still ignored).
- Corrected descriptions: `OptionsLines` (lines, not only coastlines), `field.type`.

## Other visible changes

- `get` and the JSON use the same prefix rule as the help: `get --scene.light.date` no longer
  includes `--scene.light.date_from_grib`.
- `get` lists no block names (they had an empty value).
- The JSON escapes names, types and descriptions. Its layout is unchanged, so the Tk GUI is not
  affected.
- Stored preferences (`Field::saveOptions`) are written in declaration order, with values
  quoted one by one.

# Rendering

All 207 tests of `scripts/runtest.pl` were rendered with `glgrib-egl` from master and from this
branch (`share/doc/merge-tools/renderall.sh`), and compared with `mkreport.pl`.

No test fails, and the warnings are the same as on master. Images differ in 23 tests:

- 12 tests vary from one run to the next on master alone: `citylight`, `mpihalo`, `palette_values`,
  `palette_values_grad`, `particle_stream`, `ssmigeopoints`, `ssmigeopointlatlon`,
  `ssmigeopointspolar`, `stream_eurat01`, `stream_glob025`, `stream_lambert`, `streammotion`.
- 6 tests differ by at most 42 pixels: `ptypefixed`, `isofill_level`, `obskmglobe`, `precipeurope`,
  `precipfixed`, `verticaltkelevel`. Rendering them a second time with the branch gives
  differences of the same size (41, 10, 0, 2, 3 and 1 pixels), so this is noise.
- 5 tests draw city names: `cities`, `cities_collision`, `cities_proportional`, `cities_sdf`,
  `text_overlap`. Their labels move by half a character. The names read from `glGrib.db` ended
  with a null character, which was laid out like a letter. The labels are now centred on their
  cities, and with `labels.collision.on` a few more fit (Amsterdam, Palma, Bari, Kaunas, Poznan).

![cities_collision : master (left), branch (right)](fig/cities_collision.png){width=100%}

# Not done

- P6: the origin of each value. `field[i].seen` stays in the option struct.
- Ranges are declared for a few options only. Most numbers that make no sense (negative sizes,
  densities) are still accepted.
