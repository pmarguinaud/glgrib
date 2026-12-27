---
title: "glgrib map decorations: technical documentation and proposals"
subtitle: "master (18049ab8): grid, ticks, map scale, image, title, text, date, domain frame"
date: 2026-12-24
---

# Summary

Map decorations are the objects drawn on top of the fields to read the map: the latitude and
longitude grid (`Grid`, `--grid.*`), the ticks and labels along the window edges (`Ticks`,
`--ticks.*`), the map scale (`Mapscale`, `--mapscale.*`), a picture (`Image`, `--scene.image.*`),
the title, free texts and the date (`--scene.title.*`, `--scene.text.*`, `--scene.date.*`), and the
frame around the domain of a limited-area field (`--field[i].geometry.frame.*`, shader `FRAME`).
The code is small: `Grid.cc` 103 lines, `Ticks.cc` 385, `Mapscale.cc` 111, `Image.cc` 53, the
overlays in `Scene.cc`, and 7 shader pairs. Text rendering (fonts, glyphs) is covered by
`share/doc/string` and the colour bar by `share/doc/palette`; they are not studied here.

The decorations work in the common cases: the grid follows every projection, the ticks are placed
to 0.3 pixel in a square window, the title and texts are where the options say. The weak points:

- the ticks miss whole sides in `POLAR_SOUTH` and in rotated views, and a bad label format crashes glgrib;
- in plane projections the grid and the domain frame ignore their depth (scale), so the frame of a
  field is hidden by the field itself;
- the map scale is wrong by 6 % in the default view, and by a factor 2 in `LATLON` at 60°N;
- the BMP reader garbles any image whose width is not a multiple of 4, and a missing image aborts glgrib;
- 6 options have no effect.

Part 1 documents the code. Part 2 lists the problems; each one marked *verified* is reproduced on
master by `tools/run.sh` (output in `tools/run.out`, run from the top of the tree) or by the
figures in `fig/`; *code reading* marks the others. Part 3 proposes fixes, in two groups: fixes
that need no decision, and decisions for the maintainer.

| # | Problem | Severity | Effort | Decision |
|---|---------------------------------|------|------|-----|
| D1 | Ticks: no latitude tick on a side where the latitude decreases upwards (`POLAR_SOUTH`, `XYZ` with roll 180) or is not monotonic (near a pole) | high | small | no |
| D2 | Ticks: missing near the corners (first and last 1/39 of each side, 10 % of a short side) and near the limb of the globe | medium | small | no |
| D3 | `ticks.labels.format` not checked: `%s` crashes, a long format aborts (32-byte buffer), `%d` prints garbage | high | small | no |
| D4 | Ticks: N and S labels keep the leading spaces of the format (E and W are trimmed), so they are shifted off their tick | low | small | no |
| D5 | Shell: a change of `--ticks.labels.*` is applied only after the view changes (`clear` does nothing on `Ticks`) | medium | small | no |
| D6 | Ticks of kind 0 are drawn over their labels | low | small | yes |
| D7 | Plane projections: the grid and the domain frame are drawn at a fixed depth (+0.005); `grid.scale` is ignored and the frame is hidden by its own field when the field scale exceeds 1.005 | high | small | no |
| D8 | `XYZ`: grid labels lie at radius 1, not at the grid scale; any field hides them | medium | small | no |
| D9 | Grid: the southernmost parallel never has a label | low | tiny | no |
| D10 | Grid spacing set by `resolution` (number of bands): the default (9) gives lines at odd multiples of 10° and no equator; meridians and parallels share one spacing; fixed label format `%+4.0f` | medium | medium | yes |
| D11 | Grid labels upside down in `POLAR_SOUTH` (and above the pole in `POLAR_NORTH`) | low | small | yes |
| D12 | Grid and tick spacing options not checked: empty grid, divisions by zero in the shaders, ticks silently absent | low | tiny | no |
| D13 | Map scale wrong at the centre: `XYZ` measures a chord over a quarter of the window (+6 % at the default `fov`, ×2.2 at `fov` 60); `LATLON` uses the north-south scale for a horizontal bar (×2 at 60°N) | medium | small | no |
| D14 | Map scale: the scale of a plane projection varies across the window, nothing says where the bar is valid | low | small | yes |
| D15 | Domain frame: in plane projections the width is 0.3 times the requested width | medium | tiny | no |
| D16 | Image: the BMP reader ignores row padding, bit depth and orientation (odd widths garbled, 32-bit images striped); a missing or non-BMP file aborts glgrib; the path is not resolved like other data files | high | medium | no |
| D17 | `scene.image.align` has no effect | low | small | yes |
| D18 | Options without effect: `mapscale.color1`, `mapscale.color2`, `ticks.{N,S,W,E}.on`, `ticks.visible.on` | medium | small | no |
| D19 | `scene.text`: strings beyond the number of `x` or `y` values are dropped without a message | low | tiny | no |
| D20 | Overlays positioned in three different ways; the date has no position option; the text default side is the right | low | small | yes |
| D21 | Dead code and small defects (unused uniforms, enums and checks; unchecked metadata access) | low | small | no |

# Part 1: how the decorations work

## 1.1 Scene objects and drawing order

`Scene` holds one object per decoration (`d.grid`, `d.ticks`, `d.mapscale`, `d.image`,
`d.strtitle`, `d.strdate`, `d.str[]`). Each one is set up from its options by `setObjectOptions`
(`glGrib::clear` then `setup` then `reSize`), at start-up and after a shell `set`.

There are two kinds of objects (`Object.h`):

- `Object3D` lives on the globe or the map. `Grid` is one; field frames belong to the fields.
  3D objects are sorted by `getScale ()` and drawn farthest first, in one pass per part of the map
  for cylindrical projections. They can be hidden (`visible.on`).
- `Object2D` lives in the window. `Ticks`, `Mapscale`, `Image` and the strings are 2D. They are
  drawn with one of two orthographic matrices built in `Scene::setViewport`: `MVP_L` maps
  x from 0 to `width/height` (left side) and `MVP_R` maps x from `1 - width/height` to 1 (right
  side); y goes from 0 (bottom) to 1 (top). All 2D lengths are therefore in window heights.
  `Object2D` has no visibility flag.

Drawing order in `Scene::render`: 3D objects (fields, coasts, grid, ... by scale), then the image,
the colour bar, the map scale, the arrow key, the pointer message, the pick panels, the date, the
title, the ticks, and the free texts last.

![The decorations in the five projections: grid with labels, ticks with lines, labels and frame (red), map scale. Same options, `--view.lat 45 --view.lon 10 --view.fov 30`.](fig/overview.png)

## 1.2 Grid (`Grid.cc`, `GRID.vs/fs`)

| Option | Default | Meaning |
|---|---|---|
| `on`, `visible.on` | off, on | create, show |
| `resolution` | 9 | number of latitude bands; parallels and meridians every `180/resolution` degrees |
| `points` | 200 | vertices along a parallel (`points/2` along a meridian) |
| `interval` | 2 | one solid line every `interval`, the others dashed |
| `dash_length` | 4 | length of a dash and its gap, degrees of great circle |
| `color`, `scale` | green, 1.005 | colour, radius (depth order) |
| `labels.on`, `labels.lon`, `labels.lat` | off, 0, 0 | labels of the parallels along meridian `labels.lon`, of the meridians along parallel `labels.lat` |
| `labels.angle`, `labels.font`, `labels.collision.on` | 0, scale 0.03125, off | label text |

Geometry. There is no vertex buffer: `GRID.vs` builds each vertex from `gl_VertexID`. A first
`GL_LINE_STRIP` of `(resolution-1)*(points+1)` vertices draws the parallels at latitudes
`-90 + i*180/resolution`, `i = 1 .. resolution-1`; a second of `2*resolution*(points/2+1)`
vertices draws the meridians at `i*180/resolution`. The segment that joins two lines inside one
strip is discarded in `GRID.fs` with `gl_PrimitiveID`. A line is dashed when its index is not a
multiple of `interval`, counted from the equator for parallels and from longitude 0 for meridians.
`GRID.fs` discards half of each `dash_length` with the geographic position of the fragment
(`cos(lat)*lon` along parallels, `lat` along meridians).

Position. In `XYZ` the vertex is `scale * applySchmidt (pos)`. In plane projections it is
`compProjedPos` (map coordinates with clip distances), and the depth is `x + 0.005`, whatever the
scale.

Labels. `Grid::setup` creates a `String3D` with one label per parallel (`i = 1 .. resolution-2`)
and one per meridian (`i = -resolution .. resolution-1`), printed with `%+4.0f`. The labels are at
radius 1. In `XYZ` the text is laid along the local east; in plane projections it is drawn in
front of everything (`z = -0.99`), and in polar projections it turns to stay tangent to the
parallel (`FONT.vs`).

## 1.3 Ticks (`Ticks.cc`, `TICKS.vs/fs`, `FTICKS.vs/fs`)

| Option | Default | Meaning |
|---|---|---|
| `lines.on`, `lines.color` | off, white | tick marks |
| `lines.length`, `lines.width` | 0.025, 0.010 | window heights; width 0 draws a 1-pixel line |
| `lines.kind` | 0 | 0: rectangle, 1: triangle pointing inwards |
| `labels.on`, `labels.format`, `labels.font` | off, `%+06.2f`, scale 0.02 | labels, `printf` format of one float |
| `frame.on`, `frame.width`, `frame.color` | off, 0.01, red | band along the window edges |
| `N`, `S`, `W`, `E` | `on`, `dlon` 10, `dlat` 10, `nswe.on` off | per side: interval, N/S/E/W suffix instead of a sign |
| `visible.on` | on | (no effect, D18) |

Positions are computed on the CPU in `Ticks::reSize`, again each time the view or the window
changes. For each side, `createStr` samples the edge at 40 points along the width (`nx = 40`) or
`40*height/width` points along the height, skips the first and the last ("avoid corners"), and asks
`View::getLatLonFromScreenCoords` for the latitude (W, E sides) or longitude (N, S) of each sample.
Between two valid samples it looks for the multiples of `dlat` or `dlon` and interpolates the
position linearly. Longitudes are unwrapped and the pair is swapped when they decrease; latitudes
are not. The result is a list of strings with position and side.

Labels are a `String2D` aligned on the side (`N` labels hang below the top edge, and so on). The
tick marks use one instance per tick: `TICKS.vs` builds a rectangle (kind 0) or a triangle (kind 1)
from the anchor and the side. `FTICKS.vs` draws the frame as 4 instanced rectangles along
`view.clip`. Ticks follow `view.clip`: with a clipped view they are on the clip rectangle.

## 1.4 Map scale (`Mapscale.cc`, `MAPSCALE.vs/fs`)

| Option | Default | Meaning |
|---|---|---|
| `on` | off | |
| `position.xmin/xmax/ymin/ymax` | 0.05/0.25/0.05/0.07 | box of the bar, window heights from the left |
| `font` | dejavu-sans, 0.02 | label above the bar (`SW` at `xmin`, `ymax + 0.01`) |
| `color1`, `color2` | white, grey 80 | (no effect, D18) |

`Mapscale::reSize` takes the distance `d0` of a quarter of the window height at the centre of the
view (`View::fracToDistAtNadir (0.25)`), converts the box width into a distance, rounds it down
to one significant digit (2000 km, 300 m) and shortens the bar to match. The label is `N km` above
1000 m, `N m` below. `MAPSCALE.vs` draws 4 segments of alternating colours (8 triangles, vertices
from `gl_VertexID`). For plane projections `fracToDistAtNadir` is exact at the centre (vertical
direction); for `XYZ` it is the arc between the centre and the point a quarter of the window above,
or pi when that point is off the globe.

## 1.5 Image (`Image.cc`, `Bitmap.cc`, `IMAGE.vs/fs`)

| Option | Default | Meaning |
|---|---|---|
| `on`, `path` | off, none | BMP file |
| `x0`, `y0`, `x1`, `y1` | 0, 0, 1, 1 | box in window heights (left side), the image is stretched to it |
| `align` | none | (no effect, D17) |

`Bitmap` reads the 54-byte header, then `3*width*height` bytes at the data offset, and swaps BGR to
RGB. The texture is RGB, linear, repeated. `IMAGE.vs` draws one quad.

## 1.6 Title, texts and date (`Scene.cc`)

| Object | Options | Position | Side | Content |
|---|---|---|---|---|
| title | `on`, `text`, `x` 0, `y` 0.99, `a` NW, `font` 0.035 | `x`, `y`, `a` | left | `text`, or the name of the current field or observations |
| text | `on`, `s[]`, `x[]`, `y[]`, `a[]`, `side` RIGHT, `font` | per string | `side` | the strings; missing `a` gives C |
| date | `on`, `font` | fixed: (1, 0), SE | right | validity date of the current field, `YYYY/MM/DD_hh:mm:ss` |

The title is rebuilt when its text changes (`Scene::updateTitle`); the date is updated in place
(`updateDate`, a 20-character string). Text coordinates on the right side run from
`1 - width/height` to 1, so `x = 0.1` in a 1200×400 window is at 70 % of the width (Figure
`fig/text-wide.png`).

![Overlays in a 1200×400 window: title (top left), image (left), map scale (bottom left), text at `x = 0.1` with the default right side, date (bottom right).](fig/text-wide.png)

## 1.7 Domain frame (`Field.cc`, `FRAME.vs/fs`)

`--field[i].geometry.frame.on` draws the edge of a limited-area grid (lat/lon and Lambert
geometries build the edge points). Width 0 (default) draws a line strip; a positive width (pixels,
converted with `pixelToDistAtNadir`) draws a band with mitred corners, coloured in alternating
`color1`/`color2` blocks of `dlon`/`dlat` degrees. The depth is `scale * 1.001` of the field in
`XYZ`, and `x + 0.005` in plane projections, where the band width is also multiplied by 0.3.
No test covers it.

## 1.8 Behaviour per projection

| Decoration | `XYZ` | `LATLON`, `MERCATOR` | `POLAR_NORTH`, `POLAR_SOUTH` |
|---|---|---|---|
| grid lines | right | right, depth fixed (D7) | right, depth fixed (D7) |
| grid labels | hidden under fields (D8) | right | tangent; upside down south of the view centre in `POLAR_SOUTH` (D11) |
| ticks | right in usual views; none on the sides of a rotated view (D1) | right except corners (D2) | `POLAR_SOUTH`: no W/E ticks (D1) |
| map scale | chord, +6 % to ×2.2 (D13) | `LATLON` ×1/cos(lat) (D13); varies across the window (D14) | right at the centre (D14) |
| domain frame | right | width ×0.3, hidden by its field (D7, D15) | same |
| 2D overlays | independent of the projection | | |

## 1.9 Tests

68 of the 207 tests draw the grid, 4 draw grid labels (`grid_labels`, `precipeurope`,
`precipfixed`, `shading`), 1 draws ticks (`tickslabels`), 1 the map scale, 1 an image, 27 the
title, 5 texts, 3 the date. No test draws ticks in a polar projection, the ticks frame, the domain
frame, or decorations in a non-square window.

# Part 2: problems

## D1 Ticks missing where the latitude decreases along a side (verified)

`createStr` loops `for (ilat = ilat0; ilat <= ilat1; ilat++)` between two samples. When the
latitude decreases along the side (`lat0 > lat1`), the loop is empty. Longitudes are swapped when
needed, latitudes are not. When the latitude has a maximum between two samples, the tick near the
maximum is also lost. `tools/probe.cc` runs the real `createStr` on a `View` and compares with an
exact search (every 1/20 pixel):

| View (`--view.fov 10`, ticks every 5°) | W/E ticks expected | drawn |
|---|---|---|
| `POLAR_NORTH`, lat 60 | 6 | 6 |
| `POLAR_SOUTH`, lat -60 | 6 | 0 |
| `XYZ`, lat 50, `roll` 180 | 9 | 0 |
| `XYZ`, lat 85 | 5 | 3 |

In `POLAR_SOUTH` the north is down, so every normal view loses its W and E ticks.
Severity high (a whole side is empty in one of the five projections); effort small.

![Ticks on the four sides (yellow labels). `POLAR_SOUTH` and the rotated `XYZ` view have no latitude ticks on the left and right sides.](fig/ticks-missing.png)

## D2 Ticks missing near the corners and the limb (verified)

The side is sampled at 40 points and the first and last intervals are skipped. In a square 800-pixel
window, the first and last 20 pixels of each side get no tick: the probe finds 2 missing ticks per
side in `LATLON` (`-15` at pixel 1, `35` at pixel 799). In a 1600×300 window the short sides have
only 5 samples: 4 of 11 ticks are lost (`30` at pixel 30 of 300). Near the limb of the globe
(`XYZ`), an interval with one sample off the globe is dropped: 6 of 43 ticks lost on the top side
of a 1600×300 window. The linear interpolation is accurate: 0.3 pixel in a square window, 2.9
pixels at worst (polar, 1600×300). Severity medium; effort small.

## D3 Tick label format not checked (verified)

The labels are printed with `sprintf (tmp, opts.labels.format.c_str (), lat)` into `char tmp[32]`.
`tools/run.sh`, D3: `--ticks.labels.format %40.30f` aborts glgrib (`buffer overflow detected`,
exit 134), `%s` crashes it (segmentation fault, exit 139), `%d` prints integers taken from
garbage (`1998385440`, `100`). The colour bar had the same defect (`share/doc/palette`, C2) and
its format is now checked. Severity high (crash from an option); effort small.

## D4 Leading spaces kept on N and S labels (verified)

E and W labels are trimmed of leading spaces, N and S labels are not. A label is centred on its
tick, spaces included, so with `%8.0f` the visible digits of N and S labels sit to the right of the
tick (Figure `fig/ticks-labels.png`, right). Severity low; effort tiny.

![Left: default ticks (kind 0, width 0.01) are drawn over the labels. Right: with `%8.0f`, the top label is shifted off its tick; the left label is trimmed.](fig/ticks-labels.png)

## D5 Shell changes of tick labels not applied (verified)

`Ticks::operator=` returns without doing anything when the source is not ready. `glGrib::clear`
assigns a default (not ready) object, so it leaves the ticks untouched. `setup` then stores the new
options, but `reSize` returns early because the view and the window have not changed: the old
labels stay. In `tools/run.sh` D5, the snapshot after `set --ticks.labels.format %+08.3f` is
pixel-identical to the one before; the new format shows only after `set --view.lon 5`
(Figure `fig/shell-ticks.png`). The same applies to the label font and colours. Severity medium;
effort small.

![Top: start. Middle: after `set --ticks.labels.format %+08.3f`, unchanged. Bottom: after `set --view.lon 5`.](fig/shell-ticks.png){width=50%}

## D6 Ticks drawn over their labels (verified)

Labels and tick marks are anchored at the same point on the edge. Tick marks are drawn first, then
the labels, but a kind 0 tick (a 0.01 × 0.025 rectangle by default) covers the middle digits of the
label (Figure `fig/ticks-labels.png`, left). With kind 1 (`tickslabels` test) the label sits
inside the triangle, which looks intended. Severity low; effort small; changing it moves labels,
hence a decision.

## D7 Fixed depth of the grid and the domain frame in plane projections (verified)

In plane projections the layers are ordered by depth `x = scale - 1` (`scalePosition`, `scale.h`).
`GRID.vs` and `FRAME.vs` use `pos.x + 0.005` instead. Consequences, `tools/run.sh` D6 and D10:

- `--grid.scale 1.05` over a field at 1.03: in `XYZ` the grid is drawn over the field; in `LATLON`
  the image is pixel-identical to the image without grid. The grid is drawn last (sorted by scale)
  but at depth 0.005, behind the field at 0.03, so the depth test removes it.
- A domain frame of 10 pixels is visible on a field at scale 1.0 (3 white pixels on a column) and
  absent on the same field at scale 1.01 (0 pixels): the frame is at 0.005, the field at 0.01.
  Fields are usually drawn at 1.01 or more, so the frame is hidden in plane projections.

Severity high for the frame (the feature does not work), medium for the grid; effort small.

![Left pair: `--grid.scale 1.05` over a cloud field at 1.03, `XYZ` and `LATLON`. Right pair: grid labels (red) with the same field: hidden in `XYZ` (D8), shown in `LATLON`.](fig/grid-depth.png)

## D8 Grid labels at radius 1 in `XYZ` (verified)

`Grid::setup` never calls `setScale` on its labels, so they lie on the unit sphere while the grid
is at 1.005 by default. Any field with a scale above 1 hides all the labels: in `tools/run.sh` D7,
the image with `--grid.labels.on` is pixel-identical to the image without. Contour labels do it
right (`FieldContour.cc`: `setScale (opts.scale * 1.001)`). In plane projections the labels are in
front of everything, so `XYZ` and the plane projections disagree. Severity medium; effort small.

## D9 Southernmost parallel without label (verified)

Parallels are drawn for `i = 1 .. resolution-1`; labels are made for `i = 1 .. resolution-2`. The
probe lists the lines without label: `-70` for the default resolution 9, `-80` for 18, `-64.3` for 7.
Severity low; effort tiny.

![Grid labels at longitude 10. Left and middle: the southernmost parallel has no label. Right: in `POLAR_SOUTH` the labels south of the pole are upside down (D11).](fig/grid-labels.png)

## D10 Grid spacing and label format (verified)

`resolution` is a number of latitude bands, not an interval:

- the default 9 gives parallels every 20° at ±10, ±30, ±50, ±70: no equator;
- meridians use the same spacing (`180/resolution`); a 10° by 20° grid is impossible;
- a spacing that is not a whole number of degrees is labelled rounded (`+13` for 12.86° with 7);
- the label format is fixed (`%+4.0f`, so `+0`), without the N/S/E/W suffix that the ticks offer;
- the ticks use `dlat`/`dlon` in degrees (10 by default), so default ticks and grid do not match.

Changing the default moves the lines of the 68 tests with a grid: decision. Severity medium;
effort medium.

## D11 Grid labels upside down in polar projections (verified)

In polar projections `FONT.vs` turns each label to be tangent to its parallel, with the top towards
the pole in `POLAR_SOUTH` and away from it in `POLAR_NORTH`. Labels between the pole and the
bottom of the window are therefore upside down in `POLAR_SOUTH` (Figure `fig/grid-labels.png`,
right), and labels above the pole are upside down in `POLAR_NORTH`. The rule is in the shared font
shader, so city and contour labels in polar projections behave the same way (code reading).
Severity low; decision (orientation rule).

## D12 Spacing options not checked (verified)

`tools/run.sh` D13: `--grid.resolution 0` or `-3` and `--grid.points 0` give no grid and no
message (pixels identical to the image without grid); `--grid.interval 0` and
`--grid.dash_length 0` make the shaders compute a modulo by zero (undefined; different images on
another driver). `--ticks.N.dlon 0` and `--ticks.E.dlat -10` remove the ticks of that side
silently (`(lat + 90) / 0` converted to `int`: undefined behaviour). Severity low; effort tiny.

## D13 Map scale wrong at the centre (verified)

`tools/run.sh` D9 compares the scale used by `Mapscale` (km per window height) with the scale of a
20-pixel horizontal step at the centre of the view:

| View | `Mapscale` | horizontal at the centre | ratio |
|---|---|---|---|
| `XYZ`, `fov` 20 (default) | 11903 | 11236 | 1.06 |
| `XYZ`, `fov` 30 | 20099 | 17077 | 1.18 |
| `XYZ`, `fov` 60 | 80063 | 36836 | 2.17 |
| `LATLON`, `fov` 10, lat 60 | 5574 | 2787 | 2.00 |
| `MERCATOR`, `fov` 10, lat 60 | 5574 | 5574 | 1.00 |
| `POLAR_NORTH`, `fov` 10, lat 60 | 5574 | 5574 | 1.00 |

In `XYZ`, a quarter of the window is a chord, not a local scale: the default "2000 km" bar spans
1890 km. When the point a quarter of the window above the centre is off the globe, the distance
falls back to pi (80063 km per height). In `LATLON`, the north-south scale is used for a horizontal
bar; east-west distances shrink by cos(lat). Severity medium; effort small.

![Map scale moved to the centre of the view, grid every 10°. `LATLON` at 60°N: the bar says 1000 km but spans 500 km (one 10° meridian step is 556 km). `MERCATOR`: right. `XYZ` at `fov` 60: 10000 km for about 4600 km.](fig/mapscale.png)

## D14 Where the map scale is valid (code reading and verified)

In `MERCATOR` and polar projections the scale varies across the window: with the default position
(bottom left) and the views of D13, the true scale along the bar is 9737 km per window height in
`MERCATOR` (1.75 times the scale at the centre) and 4752 in `POLAR_NORTH` (0.85 times). The label does not say that it is
valid at the centre of the view. Severity low; decision (which point, and whether to say it).

## D15 Domain frame narrower in plane projections (verified)

`FRAME.vs` multiplies the band width by 0.3 in plane projections
(`posB = posA + width * 0.3 * normalize (posB - posA)`). With `frame.width 10`, `tools/run.sh`
D10 counts 11 white pixels across the top edge in `XYZ` and 3 in `LATLON` and `POLAR_NORTH`.
Severity medium; effort tiny.

![Domain frame of AROME 2.5 km, `frame.width 10`. `XYZ`: 10 pixels. `LATLON`: 3 pixels. `LATLON` with the field at scale 1.01: hidden (D7).](fig/frame.png)

## D16 Image: BMP reader and errors (verified)

`Bitmap` assumes a 24-bit, bottom-up, uncompressed BMP with unpadded rows:

- BMP rows are padded to 4 bytes. For a width that is not a multiple of 4, the BGR swap runs on
  shifted bytes and OpenGL (unpack alignment 4) reads past the buffer: a 101×120 red and blue image
  shows colour stripes; the red half samples `#5A00A5` instead of `#FF0000`;
- a 32-bit BMP is read as 24-bit: stripes over the whole image;
- the header size, bit depth, compression and sign of the height are not checked; a failed header
  read builds a `std::runtime_error` without `throw`;
- a PNG given as BMP gives `std::bad_alloc` (exit 134); a missing file also aborts glgrib
  (`terminate called after throwing`), where a missing field only prints a message;
- `Image` passes the path as given, while the landscape and the fonts use `Resolve` (current
  directory, then `~/.glGribrc`, then the installation).

The landscape and the bitmap fonts use the same reader (code reading). Severity high (wrong image,
abort); effort medium.

![The same red/blue/yellow test image as BMP: width 100 (right), width 101 (garbled), 32 bits (striped).](fig/image-bmp.png)

## D17 `scene.image.align` has no effect (verified)

The option is declared with the values `C N S W E NE SE NW SW`, and `Image.h` defines an
`align_t` enum and `str2align`, but nothing calls them: the images with and without
`--scene.image.align NE` are pixel-identical. Severity low; decision (meaning of the option).

## D18 Other options without effect (verified)

Pixel-identical images with and without the option (`tools/run.sh` D4, Figure `fig/no-effect.png`):

- `mapscale.color1`, `mapscale.color2`: `Mapscale::render` never sets the uniforms; the shader
  defaults (white, grey 77) are used;
- `ticks.N.on`, `ticks.S.on`, `ticks.W.on`, `ticks.E.on`: `createStr` is called for every side;
- `ticks.visible.on`: `Ticks` is an `Object2D`, which has no visibility, and the option is not read.

Severity medium; effort small.

![Options without effect: map scale colours, ticks sides off, ticks invisible, image alignment.](fig/no-effect.png)

## D19 Texts dropped silently (verified)

`Scene::setTextOptions` stops at the first string without an `x` or `y` value. With three strings
and two coordinates, the third is not drawn and no message is printed (`tools/run.sh` D12: the
image is identical to the one with two strings). A missing alignment silently becomes `C`.
Severity low; effort tiny.

## D20 Three ways to position an overlay (code reading)

- the title has `x`, `y`, `a`, on the left side;
- texts have `x[]`, `y[]`, `a[]` and `side`, default right; `x` is then measured from
  `1 - width/height`, which surprises in a wide window (`fig/text-wide.png`);
- the date has no position, side or format option: bottom right, `YYYY/MM/DD_hh:mm:ss`, validity
  date only;
- the image and the map scale use a box (`x0..y1`, `position.*`) on the left side.

Severity low; decision (option names and defaults).

## D21 Dead code and small defects (code reading)

- `GRID.vs`: `do_alpha` unused; `GRID.fs`: `frag_resolution` set but unused;
- `Ticks.cc`: the clamp of `lines.kind` duplicates the option check (`DESC_C "0 1"`);
- `Image.h`: `align_t` and `str2align` unused (D17);
- `Scene::updateDate` reads `meta[0]` of the current field without checking the size
  (`getDate` checks it);
- the default tick format `%+06.2f` prints `+40.00` for ticks every 10°;
- `Grid::setup` and `Mapscale::setup` do not store the options when `on` is off, so
  `getOptions` returns the defaults instead of what was given.

Severity low; effort small.

# Part 3: proposals

## 3.1 Fixes that need no decision

**DP1 Exact tick search (D1, D2).** Sample each side every 2 pixels including the corners. For
each pair of valid samples, look for multiples of `dlat` (or `dlon`, unwrapped) between the
smaller and the larger value, whatever the direction, and refine each crossing by bisection.
When one sample of a pair is invalid, bisect to the limb first. Keep `probe.cc` as a check:
expected 0 missing ticks in all cases of `tools/run.sh`. Test image `tickslabels` may gain corner
ticks.

**DP2 Checked tick format (D3, D4).** Check `ticks.labels.format` when the options are read, as
for `colorbar.format`: exactly one floating conversion (`e f g E F G`), no `%s` or `%n`; print
with `snprintf` into a buffer sized by a first call. Trim leading spaces on all four sides. No test
image changes.

**DP3 Ticks rebuilt after a shell `set` (D5).** Make `Ticks::operator=` reset the object when the
source is not ready (as the default assignment would), or set `width = 0` in `setup` so that
`reSize` always rebuilds. No test image changes.

**DP4 Depth from the scale in plane projections (D7).** Replace `pos.x + 0.005` by
`scalePosition` in `GRID.vs` (scale `grid.scale`) and in `FRAME.vs` (scale `scale0`, already set
to `field scale * 1.001`). With the default grid scale 1.005 the depth does not change: no test
image changes (no test has a frame or a non-default grid scale in a plane projection; to confirm
with the full run).

**DP5 Grid labels at the grid scale (D8).** Call `d.labels.setScale (d.opts.scale)` in
`Grid::setup` and in `setScaleOptions`. Test images with grid labels in `XYZ` change slightly
(`grid_labels`, `precipeurope`, `precipfixed`, `shading`): the labels move from radius 1 to 1.005.

**DP6 Label of the southernmost parallel (D9).** Loop `i = 1 .. resolution-1`. Test images with
grid labels may gain one label.

**DP7 Checks (D12, D19).** Ranges: `grid.resolution` >= 2, `grid.points` >= 2, `grid.interval`
>= 1, `grid.dash_length` > 0, `ticks.*.dlon` and `dlat` > 0. `scene.text`: error when `x` or `y`
has fewer values than `s`. No test image changes.

**DP8 Local horizontal map scale (D13).** Compute the scale at the centre from a small horizontal
step (a few pixels, in double precision) with `getLatLonFromScreenCoords`, as `probe.cc` does, or
analytically for plane projections (`kc` and cos(lat) for `LATLON`). Test image `mapscale` changes:
the bar grows by 6 % (same label).

**DP9 Domain frame width (D15).** Remove the factor 0.3 in `FRAME.vs`; the width in pixels is
already converted with `pixelToDistAtNadir` and `scalingFactor`. No test.

**DP10 BMP reader and image errors (D16).** Read the header fields (size, bits 24 or 32,
compression 0, height sign), skip the row padding, honour the orientation, throw on any failure
(add the missing `throw`). Catch the exception in `Image::setup` and print `Cannot load image :
...` like fields do. Resolve the path with `Resolve`. Test images unchanged (`B.bmp` is 100 pixels
wide); landscape and font images are multiples of 4 (to check) and do not change.

**DP11 Options without effect (D18).** Pass `color1` and `color2` to `MAPSCALE`; skip a side in
`Ticks::reSize` when its `on` is off; test `opts.visible.on` in `Ticks::render`. Test image
`mapscale` changes: the grey becomes 80 instead of 77.

**DP12 Clean-up (D21).** Remove the unused uniforms, the clamp and the unused enum; check
`meta.size ()` in `updateDate`; store the options in `Grid::setup` and `Mapscale::setup` before
returning. No test image changes.

## 3.2 Decisions for the maintainer

**DP13 Tick labels and tick marks (D6).** Should labels be moved beyond the tick marks?

- (a) keep: labels on the marks (kind 1 is a "label in a flag" style);
- (b) offset the labels by `lines.length` when `lines.on` and kind 0, keep kind 1 as it is;
- (c) a new option `labels.offset`.

Consequences: (b) changes no test (`tickslabels` uses kind 1). Recommendation: (b).

**DP14 Grid spacing in degrees (D10).** Should the grid get `dlat`/`dlon` options and a label
format?

- (a) keep `resolution` only;
- (b) add `grid.dlat`, `grid.dlon` (lines at multiples, so through the equator and Greenwich),
  `grid.labels.format` and `grid.labels.nswe.on`; keep `resolution` as an alternative; defaults
  reproduce the current grid;
- (c) as (b), with new defaults `dlat = dlon = 20` measured from the equator.

Consequences: (b) changes no image; (c) moves the parallels of the 68 tests with a grid (equator
drawn, ±10 parallels gone) and needs new reference images. Recommendation: (b) now, (c) later with
a batch of reference updates if wanted. Also consider a default tick format `%.0f` (no test
change: `tickslabels` sets its format).

**DP15 Label orientation in polar projections (D11).** Should 3D labels in polar projections stay
readable?

- (a) keep tangent labels as now;
- (b) tangent, but turned by 180° when they would be upside down (angle between 90° and 270°);
- (c) always horizontal.

Consequences: the rule is in `FONT.vs`, so grid, city and contour labels change in polar tests
(those that show labels, to be listed with the full run). Recommendation: (b).

**DP16 Map scale reference point (D14).** Where is the bar valid?

- (a) the centre of the view (current, after DP8), not said;
- (b) the position of the bar;
- (c) the centre, and the label says the latitude when the projection is not `XYZ`
  (`1000 km at 60°N`).

Consequences: (b) changes the `mapscale` image and is meaningless when the bar is off the globe;
(c) changes no `XYZ` image. Recommendation: (c).

**DP17 Meaning of `scene.image.align` (D17).** Options: (a) remove the option and the dead enum;
(b) keep the aspect ratio of the picture inside the box `x0..y1` and place it at the given
alignment; empty value keeps the current stretch. Consequences: none for the `image` test with an
empty value. Recommendation: (b), which makes the option useful.

**DP18 Positioning of the overlays (D20).** Options: (a) leave as is and document; (b) give the date
`x`, `y`, `a`, `side` and `format` options with defaults equal to today's (1, 0, SE, RIGHT,
`%Y/%m/%d_%H:%M:%S`), and the title a `side`; (c) as (b) and make the text default side LEFT.
Consequences: (b) changes no image; (c) moves texts placed with the default side in non-square
windows (`text_proportional`, `text_unicode` use 900-pixel-wide windows; the text tests set `side`
in part). Recommendation: (b).

## 3.3 Suggested order

1. DP3, DP7, DP2, DP11, DP12: crashes, checks and dead options; no or tiny image changes.
2. DP1 (ticks), with `probe.cc` as a check.
3. DP4, DP9, DP5, DP6: depth and labels of the grid and the frame.
4. DP10 (BMP reader), shared with the landscape and the fonts.
5. DP8 (map scale), then the decisions DP16, DP13, DP17, DP18, DP15, DP14.

## Files

- `tools/run.sh`: reproduces D1–D5, D7–D10, D12, D13, D15, D16, D18, D19; output `tools/run.out`
  (run from the top of the tree; needs ImageMagick).
- `tools/probe.cc`: runs `Ticks::createStr` and the map scale computation on a `View` without
  OpenGL and compares them with exact values; also lists grid lines and labels.
- `fig/`: the figures of this report, cropped from glgrib renders of master.
