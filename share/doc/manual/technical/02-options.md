# 2. Options

Every setting of glgrib is a member of a tree of C++ structs rooted at `glGrib::Options`
(`include/glGrib/Options.h`). One traversal of that tree gives the command-line parser, the help,
the man page, the JSON dump, the shell `get` and `set`, the options stored in snapshots and the
user preferences: nothing is declared twice.

## Declaring options

An options class derives from `OptionsBase`, holds plain members with their defaults, and
describes them in its `traverse` method, written with macros:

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

| Macro | Effect |
|:--|:--|
| `DEFINE` | declares `traverse (path, callback, ...)` |
| `DESC (a.b, text)` | one option named `path.a.b`, of the C++ type of the member |
| `DESC_C (a, "v1 v2 ...", text)` | the same, with the accepted values (checked, listed in the help) |
| `DESC_R (a, min, max, text)` | the same, with a range |
| `DESC_H` | hidden from the help |
| `BLOC (a, text)` | a group, for the help, the JSON tree and the `-{ }-` syntax |
| `INCLUDE (a)`, `INCLUDE_N`, `INCLUDE_H` | the options of a sub-tree, prefixed by `a.` (with a group; hidden) |

Names come from the stringizing operator, so a misspelt member does not compile. The root holds
10 `field[N]`, 10 `geopoints[N]` (only `[0]` is listed by the help), and one block for each layer
and overlay, `render`, `view`, `scene`, `shell`, `review` and `diff`: about 3 500 options, 650 in
one copy of each block.

**Value types.** Each C++ type has an `OptionValue<T>` with `read` (which throws on any text that
is not a whole valid value: numbers are read strictly, in the classic locale), `write` (the text
that reads back to the same value: floats with the fewest digits that give the same float), a help
string and a number for range checks. The types are `bool` (`--a.on`, `--a.off`), `int`, `float`,
`std::string`, lists of them, colours (`#rrggbb`, `#rrggbbaa`, or a name of table `COLORS`), dates,
paths, field references, palette names (checked against `glGrib.db`), and enumerations
(projections, field types).

## Parsing

`OptionsParser` is a callback of the traversal: for each option it creates an object that holds
the name, the description and a pointer to the member, so parsing writes straight into the struct.
Building a parser for the whole tree takes about 1.6 ms; one is built for each use.

| Token | Effect |
|:--|:--|
| `--a.b` | becomes the current option, cleared first (a list is emptied, a boolean set) |
| `--a.off` | clears the boolean `--a.on` |
| `value` | read into the current option; a list appends; a second value for a scalar, or a value after a boolean, is an error |
| `--a.b-{` ... `}-` | prefixes `a.b.` to the options until `}-`; groups nest; an unbalanced group is an error |
| `--{file}` | the tokens of `file` (quotes and `\` understood, `#` comments) are inserted here |
| `--help`, `--help-long [PREFIX]`, `--json`, `--pod` | print and exit with status 0 |

Errors print `Option --name : ...` with the accepted values, and glgrib exits with status 1. The
names of the options given are kept (`seen`), per field without their prefix: the preferences of
`glGrib.db` do not override them (`parseUnseen`, user chapter 9).

## Uses of the tree

| Use | What it does |
|:--|:--|
| help, man page | the options in declaration order, without the hidden ones; `--pod` is turned into man pages at build time |
| JSON (`--json`, shell `json`) | name, type, description and value of each option; read by `glgrib-tk` |
| shell `get` | values under a prefix; `+diff` only those different from the defaults |
| snapshot | the options different from the defaults, quoted, in a text chunk of the PNG |
| comparison | two traversals compared by value: the scene rebuilds an object only if its options changed |
| preferences | palette options parsed from `glGrib.db` for the options not given |
| completion | the names of all options, for readline |

## Changing options at run time

The shell `set` copies the options of the scene (`Scene::getOptions` gathers them back from the
objects), parses the arguments into the copy, and calls, for each option given, the setter
registered for the longest prefix that matches it (`--view` → `Scene::setViewOptions`,
`--field[2].palette` → `setFieldPaletteOptions` ...). A setter rebuilds its object from its whole
block, if the block changed. Options read only at start (`--render.*` but the size, title, position
and full screen, `--scene.interpolation`, `--shell`, `--review`, `--diff`) are refused by name.
Keys in a window take the same path: they read an options block, change it and call its setter.

## Adding an option

1. Add the member, with its default, to the options class, and a `DESC` line (with `DESC_C` or
   `DESC_R` when the values are limited) to its `traverse`.
2. Read it where it is used; if it must apply at run time, make sure the setter of its block
   rebuilds what depends on it.
3. Regenerate the documentation of options (`README=1 perl scripts/runtest.pl` for the galleries;
   `share/doc/manual/tools/options.pl` for the reference of this manual).

## See also

- [Option reference](../reference/options.md)
- Study: `share/doc/options` (`OPTIONS.pdf`, `FIXES.pdf`)
