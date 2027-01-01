# 6. Texts, labels and overlays

![Left: title, date, highs and lows, city names with a halo, map scale and colour bar on the globe.
Right: ticks, frame and grid labels on a lat/lon map, with the reference arrow of a vector
field](../fig/texts.png)

## Fonts

Every text has a `font.*` group of options:

| Option | Meaning |
|:--|:--|
| `font.bitmap.path` | the font: `fonts/dejavu-sans.sdf.txt` (default, proportional) or `fonts/dejavu-sans-mono.sdf.txt` (monospaced) |
| `font.bitmap.scale` | the height of a line of text, as a fraction of the window height |
| `font.color.foreground` | the colour of the letters |
| `font.color.background` | the colour of the box behind the text (transparent by default) |
| `font.halo.width` | instead of a box, an outline of the background colour around the letters, as a fraction of the font size (0.1 to 0.2 is a good start) |

Fonts are signed distance fields: letters stay sharp at any size. Texts are UTF-8: the fonts hold
542 characters (Latin, Greek and Cyrillic letters, and symbols such as `°`, `≥`, `−`, arrows,
superscripts); a character outside of them is drawn as an empty box. All text sizes are fractions of the
window height, so a picture looks the same at any size. The older bitmap fonts
(`fonts/01.bmp` to `fonts/16.bmp`) can still be given in `font.bitmap.path`.

## Texts on the window

Positions are in window heights from a side of the window (`side LEFT` or `RIGHT`) for x, and
from 0 at the bottom to 1 at the top for y; `a` aligns the text on that point (`C`, `N`, `S`,
`W`, `E`, `NE`, `SE`, `NW`, `SW`).

| Option | Text |
|:--|:--|
| `--scene.title.on` | `scene.title.text`, or the name of the selected field; at the top left by default |
| `--scene.date.on` | the date of the selected field (`scene.date.format`, a `strftime` format); at the bottom right |
| `--scene.text.on` | the strings `scene.text.s`, at `scene.text.x`, `scene.text.y`, aligned by `scene.text.a` (one value per string) |
| `--scene.image.on` | an image (`scene.image.path`) in the box `x0`, `y0`, `x1`, `y1` (fractions of the window), stretched, or kept in proportion and aligned by `scene.image.align` (a logo) |

```sh
glgrib --field[0].path t850.grb --scene.text-{ --on --s "Max: 31 °C" "Min: −12 °C" --x 0.02 0.02 \
       --y 0.10 0.05 --a SW SW --side LEFT }-
```

## Background of the window

`--scene.background COLOR` is the colour outside of the map or of the globe, and wherever nothing is
drawn (black by default). It can be changed in the shell. Coastlines, grid, texts and colour bar keep
their own colours, white or light for many of them: on a white background, choose dark ones
(`--coast.lines.color black`, `--grid.color gray`, `--colorbar.font.color.foreground black`). The
background of the images written is opaque.

## Labels on the map

| Labels | Options |
|:--|:--|
| contour values | `--field[N].contour.labels.*` (chapter 2) |
| highs and lows | `--field[N].hilo.on`: H and L at the extrema within `hilo.radius` degrees, with or without their values (`hilo.type`) |
| values at grid points | `--field[N].values.*` (chapter 2) |
| grid | `--grid.labels.*` (chapter 4) |
| cities | `--cities.on` draws the cities of `glGrib.db` as points; `cities.labels.on` writes the names of those above `cities.labels.population_min` inhabitants (1 000 000) |
| observations | station plots, values (chapter 7) |

Labels are drawn on the map and follow it; they keep their size on the screen. When labels
crowd, `labels.collision.on` (contour, grid, cities; `hilo.collision.on`) hides a label that would
overlap one drawn before: for cities, the larger city wins; for the others, the order of the
labels. A label shown stays shown when the view moves, as long as it has room.

## Overlays

| Option | Overlay |
|:--|:--|
| `--colorbar.on` | the colour bar of the selected field (chapter 3) |
| `--mapscale.on` | a scale bar for a round distance (one significant digit: 300 km, 2000 km), in `mapscale.position.*` |
| `--arrowkey.on` | the reference arrow of the first vector field drawn with arrows, with its speed and `arrowkey.units` |
| `--section.on` | the panel of a vertical section, with its axes, and its path on the map (chapter 2) |
| `--ticks.*` | on plane projections: `ticks.lines.on` (ticks), `ticks.labels.on` (their latitudes and longitudes), `ticks.frame.on` (a frame around the map); per side (`N`, `S`, `W`, `E`): interval `dlon`, `dlat` and N/S/W/E labels (`nswe.on`) |

## See also

- [Option reference](../reference/options.md): [scene](../reference/options.md#scene),
  [cities](../reference/options.md#cities), [ticks](../reference/options.md#ticks),
  [mapscale](../reference/options.md#mapscale), [arrowkey](../reference/options.md#arrowkey),
  [section](../reference/options.md#section)
- Algorithms, [chapter 9](../algorithms/09-text.md): text rendering
- Gallery: [`STRING.md`](../../glgrib/STRING.md); study: `share/doc/string`
