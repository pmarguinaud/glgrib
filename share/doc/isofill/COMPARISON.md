---
title: "glgrib isofill: the old and the new algorithm"
subtitle: "Proposal 1 of ISOFILL.md, implemented on the branch isofill"
date: 2026-12-05
---

# Summary

ISOFILL now chooses the band of each pixel in the fragment shader; the old algorithm (polygons
cut on the CPU, two passes) is kept behind an option.

| | Old (`--field[0].isofill.polygons.on`) | New (default) |
|---|---|---|
| Method | pass 1: triangles of one band (geometry shader); pass 2: other triangles cut on the CPU, one buffer per band | one pass over the triangles of the grid; band = number of levels ≤ value, per fragment |
| Bands | exact for the linear interpolation on each triangle | same |
| Value equal to a level | area lost (P1) | right |
| Missing values | filled with the top band (P2) | discarded, as in `SCALAR` |
| Levels not sorted | holes, wrong bands (P3) | sorted (and duplicates removed) |
| Colour of the outer bands | `level × 0.99 − 1`, wrong below −100 (P4) | regular steps (below) |
| `light` option | ignored | applied, as in `SCALAR` |
| Edges of the bands | antialiased by multisampling | blended over one pixel (`isofill.smooth.off`: sharp) |
| Run time, 1.9 M points, 80 levels | 3.05 s | 0.34 s (as `SCALAR`) |
| Peak memory, same | 1660 MB | 121 MB (as `SCALAR`) |
| Frames per second, same | 6.3 | 93.6 |
| Number of levels | any | any |
| GPU features | geometry shader | shader storage buffers (already needed by the palette) |

On the eight ISOFILL tests of the test suite, the new algorithm draws the same bands: pixels
differ only on the edges of the bands, and in the colour of the outer bands where it was wrong.

The old algorithm is unchanged: with `--field[0].isofill.polygons.on`, the image is identical
to master's, pixel for pixel.

Scripts: `tools/compare.sh` (scenes, run time, memory), `tools/compare.py` (figures, tables).

**Since this comparison, the old algorithm and its option `isofill.polygons.on` have been removed**
(with the shaders `ISOFILL1` and `ISOFILL2` and the test `isofill_polygons`). The scripts
`tools/compare.sh`, `tools/fps.sh` and `tools/isofill_gauss.sh` need a build that still has it.

# Changes

- **Shaders** `ISOFILL.vs`, `ISOFILL.fs` (107 lines). The vertex shader passes the value of the
  vertex and a flag for missing values; the fragment shader discards the fragments of triangles
  touching a missing value, finds the band by a binary search in the levels, and blends the two
  colours around the nearest level over the width of one pixel (`fwidth` of the value). Levels and
  colours are in shader storage buffers, so the number of levels is not limited.
- **`FieldIsoFill`** (`setupFragment`, `renderFragment`, about 140 lines): one buffer of values
  (4 bytes per grid point), the levels sorted and made unique, the colours of the bands; the field
  is loaded with the missing value options, as in `SCALAR`.
- **Colours of the bands**: the palette colour of the middle of the band. The outer bands get the
  width of their neighbour: below the first level, the colour of `level[0] − (level[1] − level[0]) / 2`;
  above the last one, symmetrically (with one level: the middle between the level and the field
  min or max). The steps of colour from band to band are now regular.
- **Options** (`--field[0].isofill.*`): `smooth.on` (default on), `polygons.on` (default off: the old
  algorithm).
- **Tests**: `isofill_polygons` (the old algorithm), `isofill_level` (cloud cover, a level at 100),
  `isofill_missing`, `isofill_negative` (pressure difference, levels below −100 given unsorted),
  `isofill_light`. The reference images of the eight existing ISOFILL tests are regenerated.

# The tests of the test suite

Each figure shows the first frame of the test with the old and the new algorithm, and the pixels
that differ: orange within one pixel of an edge between two colours, red elsewhere.

| Test | Pixels | Differ | Differ away from colour edges |
|---|---:|---:|---:|
| `isofill` | 960,000 | 186,037 (19.4 %) | 130,980 |
| `isofillwire` | 960,000 | 188,146 (19.6 %) | 89 |
| `isofilltemp` | 960,000 | 66,953 (7.0 %) | 3,625 |
| `isofilllambert` | 960,000 | 63,873 (6.7 %) | 10,318 |
| `isofilllatlon` | 960,000 | 47,005 (4.9 %) | 1,927 |
| `precipeurope` | 960,000 | 28,250 (2.9 %) | 0 |
| `precipfixed` | 960,000 | 37,372 (3.9 %) | 0 |
| `fixedpaltemp` | 960,000 | 23,028 (2.4 %) | 0 |

All the pixels that differ away from edges belong to an outer band whose colour changed (new
rule above):

| Test | Old colour | New colour | Band |
|---|---|---|---|
| `isofill` | (0, 0, 255) | (22, 22, 255) | below the first level |
| `isofilltemp` | (255, 29, 29) | (255, 18, 18) | above the last level |
| `isofilllambert` | (0, 0, 255) | (22, 22, 255) | below the first level |
| `isofilllatlon` | (111, 111, 255) | (124, 124, 255) | below the first level |

In `isofill`, the old colour of the lowest band was the end of the palette (the value
`294.18 × 0.99 − 1 = 290.2` is below `palette.min`, 294); the band steps were 0, 68, 113, 159…
(blue), they are now 22, 68, 113, 159…

![isofill.](fig/compare/test_isofill.png)

![isofillwire. The wireframe shows the triangles that are drawn: in the old algorithm, the triangles of the grid of one band and the polygons of pass 2; in the new one, the triangles of the grid only.](fig/compare/test_isofillwire.png)

![isofilltemp.](fig/compare/test_isofilltemp.png)

![isofilllambert.](fig/compare/test_isofilllambert.png)

![isofilllatlon.](fig/compare/test_isofilllatlon.png)

![precipeurope.](fig/compare/test_precipeurope.png)

![precipfixed.](fig/compare/test_precipfixed.png)

![fixedpaltemp.](fig/compare/test_fixedpaltemp.png)

## Edges of the bands

![Test isofill, magnified 10 times. The old algorithm draws polygons whose edges are antialiased by multisampling. The new one computes the band per fragment: without blending, edges are staircases (bottom left); with the default blending over one pixel, they are smooth.](fig/compare/edges.png)

# The problems of the old algorithm

## P1: a value equal to a level

![Cloud cover with levels 10 30 50 70 90 100: overcast (100 %) is lost with the old algorithm (the landscape shows through), drawn with the new one. Test isofill_level.](fig/compare/level100.png)

## P2: missing values

![Clay fraction, sea missing. Old: the sea is filled with the top band. New: missing values are discarded. Test isofill_missing.](fig/compare/missing.png)

## P3: levels not sorted

![Levels 294.5 295.5 295. Old: holes and wrong bands. New: the levels are sorted.](fig/compare/unsorted.png)

## P4: levels below −100

![Difference of mean sea level pressure between two forecasts (Pa), levels −1500 … 1500 by 500. Old: the band below −1500 has the colour of the band −1500 … −1000 (the colour of −1500 × 0.99 − 1 = −1486): the cores of the lows disappear. New: they are drawn. Test isofill_negative (with the levels given unsorted).](fig/compare/negative.png)

## Light

![isofilltemp with --scene.light.on. Test isofill_light.](fig/compare/light.png)

# Cost

Run time of the whole program (load, setup, one frame written to a PNG file) and peak memory, for
5 to 80 levels, against `SCALAR` on the same field (14 threads):

| Field | Levels | Old : time (s) | Old : memory (MB) | New : time (s) | New : memory (MB) |
|---|---:|---:|---:|---:|---:|
| T t1798 (4.3 M points) | 5 | 1.47 | 165 | 0.37 | 153 |
| T t1798 | 10 | 1.46 | 177 | 0.36 | 154 |
| T t1798 | 20 | 1.35 | 207 | 0.38 | 154 |
| T t1798 | 40 | 1.52 | 256 | 0.40 | 154 |
| T t1798 | 80 | 1.80 | 356 | 0.39 | 154 |
| T t1798 | `SCALAR` | 0.44 | 153 | | |
| N t1198 (1.9 M points) | 5 | 1.09 | 271 | 0.34 | 121 |
| N t1198 | 10 | 1.28 | 378 | 0.31 | 121 |
| N t1198 | 20 | 1.39 | 567 | 0.33 | 121 |
| N t1198 | 40 | 2.21 | 930 | 0.34 | 121 |
| N t1198 | 80 | 3.05 | 1660 | 0.34 | 121 |
| N t1198 | `SCALAR` | 0.34 | 121 | | |

(T: temperature, smooth; N: cloud cover, noisy, many cuts.) The new algorithm costs what `SCALAR`
costs, whatever the number of levels; the old one grows with the number of levels and the
roughness of the field (up to 1.2 GB of GPU buffers for N with 80 levels, see `ISOFILL.md`).

![Run time and peak memory; dotted: SCALAR.](fig/compare/cost.png)

## Frame rate

Frames per second in a GLFW window of 1000 × 1000, earth rotating, vsync off (`vblank_mode=0`),
Intel Meteor Lake integrated GPU (Mesa). glgrib prints its frame rate when the window is closed
(`--render.statistics.on`), but counts from before the field is loaded: each case is run twice
(8 s and 20 s) and the rate is the difference of frames over the difference of time, so that
loading cancels out (`tools/fps.sh`). Repeated runs agree within 5 %.

| Levels | T t1798 : old | T t1798 : new | N t1198 : old | N t1198 : new |
|---:|---:|---:|---:|---:|
| 5 | 24.8 | 60.9 | 35.8 | 103.0 |
| 10 | 24.3 | 60.1 | 25.8 | 100.8 |
| 20 | 23.3 | 58.4 | 17.5 | 98.6 |
| 40 | 20.6 | 57.5 | 11.6 | 95.9 |
| 80 | 18.1 | 56.2 | 6.3 | 93.6 |
| 10, `isofill.smooth.off` | | 61.8 | | 105.1 |
| `SCALAR` | 44.0 | | 68.2 | |

The new algorithm is 2.5 to 3 times faster on the smooth field, 3 to 15 times on the noisy one,
and loses only 8 % from 5 to 80 levels (binary search); the old one slows down with the number of
polygons. Smoothing costs 2 to 4 %. The new ISOFILL is even faster than `SCALAR`, whose vertex
shader reads five attributes (value, height, MPI view, mask) and passes more values to the
fragment shader; this was not profiled further.

# Notes

- The blending uses `fwidth`, which overestimates the gradient up to √2 along diagonals; where
  several levels fall in one pixel, only the nearest one is blended.
- Missing values are detected by equality with the missing value of the field, as `SCALAR` does.
- The old algorithm loads the field as before (without the missing value options) and keeps its
  colours; its problems are not fixed.
