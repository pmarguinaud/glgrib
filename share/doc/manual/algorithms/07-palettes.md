# 7. Palettes: from a value to a colour

A palette (`Palette.cc`) is a table of colours sent to the GPU as a shader storage buffer, with
the range [palmin, palmax]; every shader that colours by value (scalar fields, vector norms,
vertical sections, points, tracks, stream lines, particles, the colour bar) uses the same lookup,
`shaders/include/palette.h`, and `Palette::getColorIndex` repeats it on the CPU, so a value has the
same colour everywhere.

## The table

Entry 0 of the table is the missing colour (not used by the drawing: missing values are
discarded); entries 1 to n − 1 (n = `palette.ncolors`, 256 by default) stand for the classes
[(k − 1)/(n − 1), k/(n − 1)) of the range. The table is built in one pass:

- **named palettes** and **gradients** (as many values as colours): the colour of each entry is
  interpolated between the colours, placed evenly over the range or at the values, with the first
  and the last colour exactly at both ends;
- **classes** (one more value than colours, or a palette of classes of `glGrib.db`): one entry
  per class, and the thresholds go to a second buffer.

The lookup is then:

| Palette | Entry of a value v |
|:--|:--|
| gradient | clamp (1 + ⌊(n − 1)(v − palmin)/(palmax − palmin)⌋, 1, n − 1) |
| classes | 1 + i for values[i] ≤ v < values[i + 1], by binary search in the thresholds; below the first, the first class; above the last, the last |
| constant field (palmin = palmax) | the middle entry |

With `scalar.smooth.on`, a gradient blends the two entries nearest to the value (between the
middles of the entries), and a palette of classes blends the two classes over one pixel at each
threshold (`fwidth` of the value, chapter 3).

**Why classes are not sampled.** Sampling classes into a table of 256 entries would blur their
boundaries over one entry, and a class narrower than (max − min)/255 could vanish: precipitation
classes 0–0.0005, 0.0005–0.001 and 0.001–0.002 m on a range of 0 to 0.25 m all fell in the first
two entries. Looking up the thresholds in the shader keeps every class exact, whatever its width.

## Colours

**Mixing.** Colours are mixed with premultiplied alpha: the components are weighted by their
alpha, then divided by the mixed alpha. Red mixed half-way with transparent black gives
semi-transparent red (`#ff000080`), not dark red: a gradient towards a transparent colour fades
without a dark rim.

**Rainbow.** `rainbow.on` fills the colours between the first and the last by interpolating hue,
saturation and value (the hue modulo 360°; `rainbow.direct.on` the other way round the colour
wheel); with two thresholds it makes a continuous gradient of 64 colours.

**Isofill** takes, for each band, the palette colour of the middle of the band (chapter 3).

## Stored palettes

Table `PALETTES` of `glGrib.db` holds each palette as `hexa`, 8 hexadecimal digits (RGBA) per
colour, the first colour being the missing colour (kept for compatibility, unused), and a `kind`:
`gradient` or `classes`. The 198 palettes whose name ends with a number of classes (`blue_red_12`)
are `classes`. A database without the `kind` column (made by an older glgrib, in
`~/.glGribrc`) reads every palette as a gradient. An unknown name is refused by the option parser.

## The colour bar

`COLORBAR.vs` draws 256 bands; each takes the colour of the value at its middle
(`getColorIndex`). For classes, the band heights follow the thresholds, so the bar agrees with
its labels; with `palette.linear.on`, each class gets the same height. Labels are printed with
`snprintf` and the checked `colorbar.format`, and show `value × scale + offset`.

The other parts (boxes, columns of the histogram, panel) are rectangles drawn by the same program,
one call for each. The columns count the values in the class which gives their colour on the map, so that they agree
with the picture; a gradient is cut in 40 intervals. The count is done again only when the values or the palette change.

## See also

- User manual, [chapter 3](../user/03-palettes.md)
- Study: `share/doc/palette` (`PALETTE.pdf`, `FIXES.pdf`)
