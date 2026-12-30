# 3. Palettes and colour bar

A palette turns the values of a field into colours. Each field has its own palette,
`--field[N].palette.*`; the colour bar (`--colorbar.on`) shows the palette of the selected field.

![The kinds of palettes on t850, with their colour bars](../fig/palettes.png)

## Kinds of palettes

| Options | Kind | Drawing |
|:--|:--|:--|
| `name NAME` | stored palette of `glGrib.db` | its colours spread evenly over the range: a gradient, or classes for the palettes whose name ends with a number |
| `colors C1 .. Cn` and n `values` | gradient | colours placed at the values, interpolated in between |
| `colors C1 .. Cn` and n+1 `values` | classes | one colour per interval between two values; the intervals need not be equal |
| `colors C1 .. Cn` without `values` | classes | n equal intervals over the range |
| `rainbow.on` | rainbow | colours generated between the first and the last colour by turning the hue, one per class (`rainbow.direct.on`: the other way round the colour wheel) |

Colours are names (`red`, `cyan`), `#rrggbb` or `#rrggbbaa` (with transparency: `#00000000` is
fully transparent, so the field below shows through). The range of the palette is
`palette.min` and `palette.max` when given, else the first and last values, else the range of the
field; a constant field takes the middle colour. Values below the range take the first colour,
values above take the last. Missing values are not drawn.

`palette.generate.on` replaces the values by `generate.levels` values evenly spaced between the
first and the last. `palette.fixed.on` requires one more value than colours (classes), and is an
error otherwise. With more colours than classes, the extra colours are left out, with a warning.
`palette.reverse.on` reverses the colours. `palette.ncolors` is the size of the colour table of a
gradient (256 by default): more entries make finer steps.

## Stored palettes

`glGrib.db` (chapter 9) holds 339 named palettes:

- 141 gradients: `default` (black to white), `cold_hot` (blue, white, red), `cloud_auto`
  (transparent white to white, for clouds), five `norway_*`, and 133 tables of 255 colours
  (`topo`, `magma`, `viridis`, `Blues`, `rainbow`, ...);
- 198 sets of colours for a given number of intervals, named after that number (`blue_red_12`,
  `grey_7`, `brown_green_9`): they are drawn as classes, one per colour, in equal intervals of
  the range (or at the `values` given, when there is one more value than colours).
  `palette.gradient.on` draws them as gradients instead.

The names are listed by

```sh
sqlite3 share/glgrib/glGrib.db 'SELECT name, kind FROM PALETTES ORDER BY name;'
```

or shown in the palette picker of `glgrib-tk`. A name that is not in the database is an error.
The difference mode uses `cold_hot`; a field without a palette uses `default`, or the
preferences of its parameter (chapter 9). `none` draws points (observations, cities) in one
colour.

## Saving a palette

In a window, Ctrl-S saves the palette options of the selected field into
`~/.glGribrc/glGrib.db`, keyed by its parameter: the next fields of the same parameter take that
palette (chapter 9).

## The colour bar

`--colorbar.on` draws the colour bar of the selected field on the left of the window, with
`colorbar.levels.number` labels (11), or labels at `colorbar.levels.values`, printed with
`colorbar.format` (a `printf` format with one conversion among `e f g E F G a A`; `%6.4g` by
default). The labels show `value × palette.scale + palette.offset`: `--field[0].palette.offset
-273.15` labels a temperature field in °C while the palette stays in K. To have everything in
°C (palette, contour levels and labels), use `--field[0].units.name degC` ([Fields](02-fields.md#units)).

For classes, the bar shows one band per class, with heights that follow the values; with
`palette.linear.on`, all classes get the same height, which is easier to read when the classes
are uneven (last two panels above). `colorbar.position.*` places the bar (fractions of the window),
`colorbar.frame.on` draws a frame under it (for an isofill field with patterns or symbols, the bar shows the
bands: chapter 2), and `colorbar.font.*` sets the font of the labels
(chapter 6).

## See also

- [Option reference: fields (palette)](../reference/options.md#field),
  [colour bar](../reference/options.md#colorbar)
- Algorithms, [chapter 7](../algorithms/07-palettes.md): how a value finds its colour
- Gallery: [`PALETTE.md`](../../glgrib/PALETTE.md); study: `share/doc/palette`
