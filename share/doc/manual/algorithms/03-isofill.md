# 3. Isofill and palettes of classes

An isofill field (`FieldIsoFill`) paints bands of colour between levels. The edges of the bands
must follow the field exactly as the contours do: the level lines of the linear interpolation on
each triangle.

## The band of each fragment

The GPU already interpolates vertex attributes linearly on each triangle, which is the
interpolation used by the contours. So one pass over the triangles of the grid is enough:

- the vertex shader (`ISOFILL.vs`) passes the value of the vertex, and a flag for missing values;
- the fragment shader (`ISOFILL.fs`) discards the fragments of triangles that touch a missing
  value, finds the band of the interpolated value by a binary search in the levels (band k holds
  the values with exactly k levels ≤ value), and takes its colour.

The levels are sorted and made unique once on the CPU; levels and colours are in shader storage
buffers, so their number is not limited. A value equal to a level belongs to the band above it,
the same rule as the contours.

**Edges.** Without care the edges would be aliased (one fragment is one band or the other). The
fragment shader blends the colours of the two bands around the nearest level over the width of
one pixel, measured with `fwidth (value)`: the change of the value from a pixel to its neighbour.
`isofill.smooth.off` keeps sharp edges.

![Edges of the bands: the former algorithm (polygons cut on the CPU, multisampling), the
present one (blended over one pixel), the present one with `smooth.off`, and the pixels that
differ, all on the edges](../fig/isofill-edges.png)

**Colours.** Each band takes the colour of the palette at its middle value. The two outer bands
(below the first level, above the last) are given the width of their neighbour:
below the first level, the colour of `level[0] − (level[1] − level[0]) / 2`, and symmetrically
above, so that the colours step regularly from band to band.

**Patterns.** With `isofill.pattern.on`, each band has a kind of pattern, a spacing, a line width
and a dot size, in a third storage buffer. The fragment shader computes from `gl_FragCoord`, the
position of the pixel in the window, which part of the pixel the nearest line or dot covers
(`shaders/include/isofill/pattern.h`): the opacity of the colour is multiplied by it, so lines
are antialiased without multisampling. At the edge of a band, the colours of the two patterns
are blended as above, multiplied by their opacity. Pixels without colour are discarded. The
colour bar uses the same functions.

**Symbols.** `isofill.symbol.on` draws characters of two fonts (`fonts/shapes`,
`fonts/wx-symbols`) at grid points, one string object per band (`GridSymbols`). The points are
chosen by `GridPoints`, as for the values written at grid points (`values.on`), again when the
view changes.

## Cost

The field is a buffer of 4 bytes per grid point, as for a scalar field, and the cost does not
depend on the number of levels:

| Field | Levels | Before: time, memory | Now: time, memory |
|:--|--:|--:|--:|
| cloud cover t1198 (1.9 M points) | 10 | 1.28 s, 378 MB | 0.31 s, 121 MB |
| cloud cover t1198 | 80 | 3.05 s, 1660 MB | 0.34 s, 121 MB |
| temperature t1798 (4.3 M points) | 80 | 1.80 s, 356 MB | 0.39 s, 154 MB |

(whole program: load, set-up, one frame written to a PNG file.) The former algorithm cut every
triangle crossed by a level into polygons on the CPU, with one buffer per band; its time and
memory grew with the number of levels and the roughness of the field, and it lost the area of
values equal to a level and filled missing values. It was removed.

## Palettes of classes

The same idea draws scalar fields with a palette of classes (one more threshold than colours,
chapter 7): the fragment shader of the scalar field looks up the class of the interpolated value
among the thresholds, instead of reading a table of 256 colours. A class narrower than 1/256 of the
range keeps its colour, and the edges between classes are exact, as with isofill; with
`scalar.smooth.on` they are blended over one pixel in the same way (`paletteColorSmooth` in
`enlight.h`). The difference is in the colours: a palette of classes gives each class its own
colour, isofill takes the palette at the middle of each band, and discards missing values per
triangle.

## See also

- User manual, [chapter 2](../user/02-fields.md#isofill)
- Study: `share/doc/isofill` (`ISOFILL.pdf`: the former algorithm and its problems;
  `COMPARISON.pdf`: measures)
