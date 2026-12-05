---
title: "glgrib text rendering: master against the final version"
subtitle: "Phases A to G of PLAN.md (PR #19, PR #20, branch text-unicode)"
date: 2026-12-05
---

# Versions compared

| Name | Branch | Content |
|---|---|---|
| master | `master` (ed37a516) | before the text work |
| final | `text-unicode` (6759051f) | phases A to G of `PLAN.md` |

The phases of the final version:

| Phase | Content |
|---|---|
| A (PR #19) | fixes of `STRING.md`: discard on alpha, element buffers, `update` truncates, pole orientation, title margin, `scene.text.side` |
| B (PR #20) | table of glyphs, layout from glyph metrics; no change of output |
| C | UTF-8 text with a Latin-1 fallback; a box for missing characters |
| D | atlases made by `fontatlas` (FreeType) from DejaVu Sans and DejaVu Sans Mono, character set S2; proportional layout and kerning |
| E | signed distance field (SDF) atlases; option `font.halo.width` |
| F | labels on the map: `scale` is a fraction of the window height, as for 2D text |
| — | default font: DejaVu Sans, SDF (`fonts/dejavu-sans.sdf.txt`) |
| G | optional collision handling of labels on the map, off by default |

All scenes were rendered with both builds (`tools/results.sh`, figures by `tools/results.py`).
The commands only use options that exist in master, except the halo and the collision.
Since master draws the labels on the map 500 × `scale` pixels high and the final version
`scale` × window height, the final version gets the scales of master × 500 / 800: in a window
of 800 pixels, labels have the same size. Crops are magnified without smoothing, so pixels
show.

# Characters outside ASCII

![`scene.text` with UTF-8 strings. Master draws one cell per byte and has no glyph above code 127:
each accented letter becomes two blank cells. The final version decodes UTF-8 and has the 542
characters of set S2 (Latin, Greek, Cyrillic, symbols such as °, ≥, −, arrows, superscripts).](fig/results/results_unicode.png)

# Fonts

## Large text

![Text 180 pixels high (`scene.text`, crop). Master magnifies the default bitmap font (`fonts/08.bmp`, glyphs about 40 pixels high): the
edges are blurred. The final version uses a distance field: edges stay sharp at any size.](fig/results/results_large.png)

## Small text

![Text 10 pixels high (crop, magnified 3.7 times). Master reduces a monospaced bitmap: strokes
drop out ("hPa" becomes "lPa", "m/s" becomes "n/s"). The proportional DejaVu Sans keeps the
letters readable, and the longest line is 16 % shorter.](fig/results/results_small.png)

## Default fonts: title, colour bar

![Title and colour bar with default options (1200 × 800, crop). The title is larger in the final
version: DejaVu Sans has taller capitals for the same line height, and its bottom now touches the
top label of the colour bar ("100"). See the last section.](fig/results/results_default.png)

![Grid labels with default options (crop of the same scene). Sizes are comparable.](fig/results/results_grid.png)

![High/low label in a polar projection (magnified 18 times): the same 15 pixels, with smoother
strokes.](fig/results/results_hilo.png)

# Labels on the map

## Overlaps

![City labels around the Ruhr (crop). In master, the transparent part of each label hides its
neighbours (Essen disappears behind Duisburg; Dusseldorf, Cologne, The Hague are cut). In the final
version all labels are drawn; Essen and Duisburg now overlap visibly (the case of the collision
handling below).](fig/results/results_cities.png)

## Background: box or halo

![The same labels with a black background. Master draws a box per letter. The final version, with
`--cities.labels.font.halo.width 0.12`, draws an outline of the background colour around the
letters (SDF fonts only; without this option, boxes are drawn as in master).](fig/results/results_halo.png)

## Collision handling

![Cities of more than 300 000 inhabitants over Europe. Master and the final version by default
draw all labels. With `--cities.labels.collision.on`, a label that would overlap a label of a
larger city is hidden; labels already shown are kept first when the view changes. The same option
exists for grid labels, contour labels and high/low labels, where the priority is the order of the
labels.](fig/results/results_collision.png)

## Size of the window

![The same scene in windows of 400 and 1200 pixels (each reduced to the same width; master on top). In master,
labels are 20 pixels high whatever the window: they cover the map in a small window and become
tiny in a large one. In the final version, labels are a fraction of the window height, like 2D
text: both windows look alike. City points still have a size in pixels.](fig/results/results_window.png)

## Labels at the pole

![Longitude labels at latitude 90 (crop). In master, each label gets the direction of rounding
noise; in the final version, all labels share the orientation of longitude 0 (phase A). They still
overlap, as they should at a single point.](fig/results/results_pole.png)

# Tests

- 143 tests; with the new default font, 54 of them change (98 reference images regenerated); the
  89 others are unchanged.
- New tests: `text_unicode`, `text_proportional`, `cities_proportional`, `text_sdf`, `cities_sdf`,
  `cities_collision`.
- The collision handling changes no output when it is off.
- Bitmap fonts (`fonts/16.bmp` and others) and the coverage atlases (`fonts/dejavu-sans.txt`) can
  still be selected with `font.bitmap.path`.

# Open points

- **Title against the colour bar**: with default options, the bottom of the title touches the
  top label of the colour bar (figure above). Possible fixes: a smaller default title scale, or
  starting the colour bar lower.
- **Collision handling**: label boxes are computed as seen from the nadir: labels near the edge of
  the globe look smaller on screen than their box. The rotation of labels in polar plane
  projections is ignored. The behaviour while zooming was not tested interactively.
- **Scales of the labels on the map**: user scripts that set `*.labels.font.bitmap.scale` must
  multiply it by 500 / (window height) to keep the size in pixels they had in master.
