---
title: "glgrib text rendering"
subtitle: "The String, String2D and String3D classes: algorithm, behaviour and issues"
date: 2026-12-04
---

# 1. Summary

All text in glgrib (titles, colour bar and map-scale labels, tick labels,
grid labels, city names, contour labels, highs and lows) goes through one
template class, `String<SHARED,CHANGE>` (`include/glGrib/String.h`,
`src/glGrib/String.cc`), wrapped by `String2D` (text in the window) and
`String3D` (text attached to a point of the Earth), with a bitmap font atlas
(`Font`) and one shader program (`FONT.vs`, `FONT.fs`).

- **Algorithm.** Each letter is a textured quad. `String::setup` lays the
  letters out once, on the CPU, in font units (monospaced: same advance for
  every letter), applies the alignment, and stores 9 floats per letter in
  three instanced vertex attributes. Each string object is then drawn with a
  single instanced draw call; the vertex shader builds the four corners and
  places them in the window (2D), in the tangent plane of the sphere (3D
  globe) or on the screen around the projected anchor (3D plane projections);
  the fragment shader looks the glyph up in the atlas.
- **Fonts.** Five bitmaps of the same monospaced font (16 × 6 cells, ASCII
  32–126) at five resolutions; cell boundaries are marked by red lines that
  `Font::setup` detects, together with the descent and the cap height.
- **What works well.** Simple and fast (one draw call per string object, 36
  bytes per letter), constant size on screen for 3D labels at any zoom, every
  projection, rotation of 2D and 3D labels, nine alignments.
- **Issues found** (section 7):
  1. overlapping strings hide each other unless the text is black: the
     fragment shader discards transparent pixels only when the colour is also
     black (one-line fix, checked);
  2. no mipmaps: the large atlases alias when drawn small, the small ones blur
     when drawn large; nothing picks the atlas from the size on screen;
  3. non-ASCII characters (UTF-8 accents, °) are drawn as one blank per byte;
  4. 2D and 3D sizes use different units (`scale` × window height against
     500 × `scale` pixels);
  5. smaller points: `scene.text` x attached to the right side, title glued
     to the top edge, opaque backgrounds hide neighbours, `update` silently
     ignores longer strings, label orientation at the pole, client-side index
     arrays in a core profile, no label collision handling.

# 2. Classes

```
String<SHARED,CHANGE>          layout, GPU buffers, update
  String2D<SHARED,CHANGE>      Object2D : position in the window (left or right side)
  String3D<SHARED,CHANGE>      Object3D : anchor (X, Y, Z) on the sphere, angle A
Font                           atlas texture, cell offsets, metrics; cached by path
```

The two template flags select the copy and update semantics:

| | `CHANGE = 0` | `CHANGE = 1` |
|---|---|---|
| `SHARED = 0` | not copyable; fixed text | copies rebuild their own buffers; text can be updated |
| `SHARED = 1` | copies share the GPU buffers | copies share the buffers; an update shows in all copies |

| User | Class | Text |
|---|---|---|
| `Scene` (title, date, message, `scene.text`) | `String2D<0,1>` | updated each frame or on option change |
| `Colorbar`, `Mapscale` | `String2D<0,1>` | values, distance |
| `Ticks` | `String2D<0,0>` | tick labels (rotated) |
| `Grid` | `String3D<1,0>` | latitude and longitude labels |
| `Cities` | `String3D<1,0>` | city names |
| `FieldContour` | `String3D<0,1>` | contour values along the lines |
| `Field` (highs and lows) | `String3D<0,1>` | H, L |

`update` (`CHANGE = 1`) rewrites the letter ranks in place through a mapped
buffer: strings keep their length; shorter strings are padded with blanks,
and a call with a longer string is silently ignored (`Mapscale` reserves 15
characters, the message 30).

# 3. Font atlas

![The layout of a string: one quad per letter, baseline, cap top, and the anchor points of the nine alignments (glyphs of `fonts/08.bmp`).](fig/layout.png)

The atlases (`share/glgrib/fonts/NN.bmp`) hold 16 × 6 cells, ASCII 32 to 127
in reading order; the last cell (127) is empty and serves as the blank:
`Font::map` sends every byte $\leq$ 32 (space, control characters, and all bytes $\geq$
128, since `char` is signed) to it. Red lines separate the cells;
`Font::setup` finds them on row `h − 2` and column 1, stores their positions
(`xoff`, `yoff`, in texture units) and paints them white. It then measures:

- the descent `posb`: blank rows below the letter `i`, as a fraction of the
  cell height;
- the gap above the capitals `posu`: blank rows above `F`;
- the aspect of a cell (width / height).

| Atlas | size | cells | cell (pixels) | aspect | posb | posu | cap height |
|---|---|---|---|---|---|---|---|
| `01.bmp` | 4040 x 2776 | 16 x 6 | 252.5 x 462.7 | 0.546 | 0.245 | 0.108 | 0.647 |
| `02.bmp` | 2024 x 1388 | 16 x 6 | 126.5 x 231.3 | 0.547 | 0.242 | 0.108 | 0.649 |
| `04.bmp` | 1016 x 700 | 16 x 6 | 63.5 x 116.7 | 0.544 | 0.241 | 0.112 | 0.647 |
| `08.bmp` (default) | 512 x 352 | 16 x 6 | 32.0 x 58.7 | 0.545 | 0.241 | 0.121 | 0.638 |
| `16.bmp` | 260 x 176 | 16 x 6 | 16.2 x 29.3 | 0.554 | 0.241 | 0.138 | 0.621 |

(`tools/metrics.py` repeats the computation of `Font::setup`.) The texture is
a single-channel `GL_RED` texture, filtered with `GL_LINEAR`, without mipmaps.

# 4. Layout (`String::setup`)

For a font scale `s` (the cell height), a letter is `dx = s × aspect` wide
and `dy = s` high; the cap height is `dym = dy − posu × dy − posb × dy`.
For each string `j`:

1. The base point `(x, y)` is given, or, when there are fewer coordinates
   than strings, it is the previous one moved down by one cell height
   (`dy`): a multi-line block.
2. `yy = y − posb × dy` puts the baseline on `y` (alignment `S`).
3. Alignment (figure 1): `C`/`N`/`S` shift the string left by half its length
   (`len × dx / 2`), `E`/`NE`/`SE` by its length; `W`/`C`/`E` shift it down by
   half the cap height, `N`/`NW`/`NE` by the cap height. The vertical anchors
   are therefore the baseline, the middle of the capitals and the top of the
   capitals: descenders hang below `S`, accents would rise above `N`.
4. Each letter gets 9 floats in three instanced attributes:
   `letterPos = (xx, yy, dx, dy)` (lower-left corner and size, advancing by
   `dx`), `letterVal` (cell rank) and `letterXYZA` (the anchor `X, Y, Z` and
   the angle `A` in radians, the same for all the letters of a string). For a
   2D string the anchor is the centre of the string, the centre of rotation.

![The nine alignments: each `+` (aligned `C`) marks the point given for the string next to it.](fig/align.png)

The layout is computed once; `update` only changes the ranks. A string
object holds any number of strings, all drawn by one call.

# 5. Rendering

`String2D::render` and `String3D::render` select the font (atlas texture,
`xoff`, `yoff`, aspect), set the colours and draw `6` indices × `len`
instances (`glDrawElementsInstanced`). `FONT.vs` makes the corner from
`gl_VertexID` (0 to 3) and `letterPos`, giving `pos2` in font units.

## 5.1 2D strings

`pos2` is rotated by `A` around the anchor and drawn in the 2D frame of the
window: `y` from 0 (bottom) to 1 (top), `x` from 0 to `width / height` for
objects on the left side, from `1 − width / height` to 1 for objects on the
right side (`Object2D::side_t`). A letter is therefore `s` × window height
pixels high: `scale` 0.05 is 40 pixels in an 800-pixel window.

## 5.2 3D strings on the globe

With the `XYZ` projection the letters lie **in the tangent plane** at the
anchor `P` (scaled by `scaleXYZ`): `vx` points East
(`normalize (north × P)`), `vy` North; both are rotated by `A`; the corner is
`P + 50 × length10 × (pos2.x wx + pos2.y wy)`, where `length10` is the
distance covered by 10 pixels at the centre of the view
(`View::pixelToDistAtNadir`). A letter cell is thus 500 × `s` pixels high at
the centre of the view, whatever the zoom (figure 5), and the labels turn
and foreshorten with the globe: near the limb they are seen at a grazing
angle (figure 3, top left). Labels on the far side are hidden by the globe
(depth test).

## 5.3 3D strings on plane projections

With `LATLON`, `MERCATOR`, `POLAR_NORTH`, `POLAR_SOUTH`, the anchor is
projected (`compProjedPos`, the same code as the fields), then the corners
are offset **on the screen** by `50 × length10 × proj_ndc × pos2`, rotated by
`A` (corrected by the aspect ratio), at depth `−0.99` (in front of the map).
On polar projections `A` is measured from the direction of the pole on the
screen, so that longitude labels point outwards (figure 3, bottom right).
Size in pixels: the same as on the globe.

![Grid labels (`String3D`) on `XYZ`, `LATLON`, `MERCATOR` and `POLAR_NORTH`.](fig/proj.png)

## 5.4 Fragment shader

The fragment position within the quad gives texture coordinates within the
cell (`xoff[ix] … xoff[ix+1]`, `yoff[iy] … yoff[iy+1]`); the atlas value `a`
(1 on the white background, 0 in the black glyph) gives:

- without background colour (`color1.a = 0`): colour `color0`, alpha
  `1 − a`;
- with a background colour: `color1 × a + color0 × (1 − a)`, opaque: the
  whole quad is filled (contour labels, figure 4).

Fragments whose four components are all 0 are discarded.

# 6. Pictures

![Test cases using text: `text`, `title`, `cities`; `grid_labels`, `hilo`, `contourlabels`; `tickslabels`, `colorbar`, `mapscale`.](fig/tests.png)

![City labels at fov 2, 4 and 8: the labels keep their size on screen; at small scales they pile up (no collision handling).](fig/zoom.png)

![Longitude labels put at latitude 85 (left) and 90 (right). Near the pole the local East turns around the pole and the labels form a ring; at the pole they all share one point, oriented by rounding noise (`cos 90°` is $-4 \cdot 10^{-8}$ in single precision).](fig/pole.png)

# 7. Issues

## 7.1 Overlapping strings hide each other (bug)

`FONT.fs` discards a fragment only when `color` is `(0, 0, 0, 0)`. Without a
background colour, the transparent part of a quad has alpha 0 but the colour
of the text: for black text it is discarded, for any other colour it is drawn
(invisible) and **writes the depth buffer**. A string drawn later at the same
depth (2D strings, or 3D labels on plane projections, all at depth −0.99)
then fails the depth test wherever it overlaps the quads of the first one,
even where the first one has no ink.

![Left: current shader; right: discard when alpha is 0. Top: two white strings, the second (`XXXXXXX`) disappears under the quads of the first. Bottom: city labels (fov 4), overlapping names are cut (Rotterdam, The Hague, Düsseldorf, Duisburg).](fig/discard.png)

Fix (checked on these two cases):

```glsl
  if (color.a == 0.0f)
    discard;
```

(a threshold such as `color.a < 0.01` would also drop the faint fringes of
linear filtering).

## 7.2 Atlas resolution and filtering

The atlas is sampled with `GL_LINEAR` and no mipmaps, and the atlas is chosen
by the user (`font.bitmap.path`, `fonts/08.bmp` by default) independently of
the size on screen. When the cell on screen is much smaller than in the
atlas, the glyphs alias (`01.bmp`, 462-pixel cells, drawn at 20 pixels); when
it is larger, they blur (`16.bmp`).

![The same text at a 20-pixel cell height with the five atlases (`01` to `16`, top to bottom), magnified 3 times.](fig/fonts.png)

Options: select the atlas whose cell height is the closest above the size
on screen (the sizes are known at setup in 2D and at render time in 3D);
or mipmaps, which need a margin around each cell (so that the coarse levels
do not mix neighbouring glyphs); or a signed-distance-field atlas (one atlas,
sharp at every size, outline and halo for free).

## 7.3 Non-ASCII text

Strings are byte strings and the atlas covers ASCII only: each byte $\geq$ 128 is
drawn as a blank, so a UTF-8 `é` or `°` becomes two blanks. Field names,
units (°C) and city names with accents are affected.

![ASCII and UTF-8 text.](fig/nonascii.png)

Supporting Latin-1 (enough for western city names and `°`, `µ`, `±`) would
need 6 more rows in the atlases (characters 160–255), a UTF-8 decoder in
`String::setup`, and a `map` from code points to cells; the layout already
works on letters, not bytes, once decoded.

## 7.4 Size units

2D sizes are fractions of the window height; 3D sizes are fixed pixels
(500 × `scale`). The same `font.bitmap.scale` 0.05 gives 40-pixel letters for
a 2D text in an 800-pixel window, 25-pixel letters for a 3D label, and the 2D
text grows with the window while the 3D labels do not. Using pixels (or the
same fraction of the window) for both would make the options predictable.

## 7.5 Smaller points

- **`scene.text` positions** are attached to the right side of the window
  (`setSide (Object2D::RIGHT)` in `Scene::setTextOptions`): `x` runs from
  `1 − width / height` (left edge) to 1 (right edge), so `x = 0.05` is near
  the right edge of a wide window. Not documented in the option.
- **Title**: alignment `NW` at `y = 1` puts the top of the capitals exactly
  on the top edge (figure 4, top middle: `SURFNEBUL.TOTALE` touches the
  edge); a small margin would help.
- **Opaque backgrounds** fill whole quads: overlapping labels with a
  background hide each other completely (figure 2).
- **`update`** with a longer string does nothing, silently; truncating would
  be more useful.
- **Pole**: the East direction is undefined at the pole; labels exactly there
  get an arbitrary orientation (figure 6). A fallback (for instance the
  direction of the meridian of the label) would make it deterministic.
- **Client-side index arrays**: `glDrawElementsInstanced` is given a pointer
  to a local index array, with no element buffer bound. A core profile (which
  `Window` requests) does not allow it; Mesa accepts it, but it would fail on
  stricter drivers, and it cannot be ported to WebGL2. `glDrawArraysInstanced`
  with a 4-vertex triangle strip (corners from `gl_VertexID`) needs no index
  at all. The same pattern is used in `Field`, `FieldContour`, `FieldStream`,
  `FieldVertical`, `FieldScalar` and `Ticks`.
- **No collision handling** between labels (figure 5): cities, contour
  labels and highs/lows can pile up at small scales.
- **Line spacing** of multi-line blocks is one cell height; there is no
  newline handling inside a string (`\n` is a blank).

# 8. Recommendations

| Priority | Change | Effort |
|---|---|---|
| 1 | Discard on alpha in `FONT.fs` (7.1) | one line |
| 2 | Draw without client-side indices (7.5) | small, mechanical |
| 3 | Pick the atlas from the size on screen, or SDF atlas (7.2) | medium |
| 4 | Same size unit for 2D and 3D, documented `scene.text` frame (7.4, 7.5) | small, changes outputs |
| 5 | Latin-1 support: atlas rows, UTF-8 decoding (7.3) | medium |
| 6 | Label collision handling (cities, contour labels) | larger |

Figures: `tools/figures.sh` (glgrib renders), `tools/layout.py` (figure 1),
`tools/metrics.py` (atlas table); `fig/discard.png` was made by hand with the
one-line fix of 7.1.

The plan to fix these issues, with Unicode and proportional fonts: `PLAN.md`.
