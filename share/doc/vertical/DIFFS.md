---
title: "glgrib vertical sections: master against PR #23"
subtitle: "The 18 VERTICAL tests rendered by both versions"
date: 2026-12-07
---

# Summary

Each of the 18 `VERTICAL` tests of `scripts/runtest.pl` is rendered by master (`ed37a516`) and by
PR #23 (branch `vertical-heights`, `3e49380f`). Seven tests use options that master does not have.
For those, master renders the same scene with the heights typed by hand (`constant.levels`, standard
atmosphere), as a user of master would have done.

In the table, *Differ* counts the pixels that differ and *> 30* those that differ by more than 30; *Master options* says whether master ran the same options or typed heights.

Each figure shows master, PR #23, and a difference map: dark copy of the PR #23 image, orange where
a pixel differs, red where it differs by more than 30 (of 255) in one colour channel.

| Test | Master options | Differ | > 30 | What changes |
|-------------------|-----------|---------------:|------:|------------------------------|
| `glob025verticaltke` | same | 4,207 (0.44 %) | 2,577 | points no longer dropped |
| `tempvertical1` | same | 8,005 (0.83 %) | 3 | exact unpacking of the values |
| `tempvertical2` | same | 4,738 (0.74 %) | 137 | same, and the ends of the sections |
| `tempvertical3` | same | 2,883 (0.45 %) | 225 | same, and the edge of the missing values |
| `tempvertical4` | same | 2 (0.00 %) | 0 | none |
| `wirevertical` | same | 13,252 (2.07 %) | 12,794 | flat top instead of an invented bump |
| `roughvertical` | same | 36,373 (5.68 %) | 31,854 | same |
| `verticalshort` | same | 271 (0.04 %) | 271 | short sections drawn |
| `verticalsingle` | same | 5,478 (0.86 %) | 5,469 | a single level drawn as a ribbon |
| `verticalplane` | same | 0 (0.00 %) | 0 | none: nothing drawn by either |
| `verticalcap` | same | 5,190 (0.81 %) | 2,607 | gap of the polar cap bridged |
| `verticallevel` | typed | 1,752 (0.18 %) | 4 | heights read from the GRIB levels |
| `verticalgeopotential` | typed | 8,454 (0.88 %) | 1,082 | heights from the geopotential |
| `verticalground` | typed | 43,432 (4.52 %) | 7,603 | same, and the band below the ground hidden |
| `verticaltkelevel` | typed | 217,054 (22.61 %) | 209,325 | real heights above ground |
| `verticallight` | typed | 5,390 (0.84 %) | 4,983 | the wall is lit |
| `verticalhybrid` | typed | 7,804 (1.22 %) | 3,689 | model levels; wall hidden below the ground |
| `verticalrelief` | typed | 883 (0.14 %) | 425 | the wall stands on the relief |

In short:

- **Same picture, small noise:** `tempvertical1` to `tempvertical4`, `verticallevel`. The values
  are now stored and unpacked exactly, and no point is dropped along the sections. This changes the
  colours of scattered pixels by a few levels.
- **Shapes changed on purpose:** `wirevertical`, `roughvertical` (no height option: flat walls),
  `verticaltkelevel` (real heights above ground instead of arbitrary ones), `verticalground` and
  `verticalhybrid` (walls hidden below the ground).
- **Drawn now, not drawn by master:** `verticalsingle`, `verticalshort`, and the part of
  `verticalcap` inside the polar cap.
- **Nothing drawn by either:** `verticalplane` (plane projection; master drew the wall flattened to a
  line of zero area, PR #23 skips it).

# Tests that master already had

## glob025verticaltke

![](fig/diffs/glob025verticaltke.png)

TKE on 13 meridian sections, heights typed by hand. The walls are the same; the differences are on
the thin spikes of high TKE over the Indian Ocean and along the edges. Master dropped about 30 % of
the points along each section, PR #23 keeps them all (12,854 points instead of 8,936), so the
spikes are sharper.

## tempvertical1

![](fig/diffs/tempvertical1.png)

Temperature on a closed path, heights typed by hand. Only scattered pixels inside the wall differ,
by one or two colour levels: master packed the values on fewer bits; PR #23 unpacks them exactly.

## tempvertical2

![](fig/diffs/tempvertical2.png)

Two crossing sections. Same noise inside the walls; the red pixels are at the ends of the sections,
where PR #23 starts and stops at the exact end points.

## tempvertical3

![](fig/diffs/tempvertical3.png)

Sections with missing values (limited-area field). Same noise; at the edge of the missing values
the outline of the hidden part moves by one pixel here and there.

## tempvertical4

![](fig/diffs/tempvertical4.png)

Identical apart from 2 pixels.

## wirevertical and roughvertical

![wirevertical](fig/diffs/wirevertical.png)

![roughvertical](fig/diffs/roughvertical.png)

These tests give no height option. Master drew an invented shape, `z (0.1 + x (1 − x))`, a bump
higher in the middle of the section. PR #23 draws a uniform wall whose top is at 0.1 Earth radius.
This change comes from the first part of the PR (RESULTS.pdf).

# Tests added by PR #23 that master can run

## verticalshort

![](fig/diffs/verticalshort.png)

Four sections shorter than one degree. Master draws none of them; PR #23 draws all four
(the short marks on the left limb).

## verticalsingle

![](fig/diffs/verticalsingle.png)

A single file (850 hPa temperature). Master draws nothing, since it needs at least two levels.
PR #23 draws a ribbon from the ground to the top of the wall (issue 2). The first section is seen
edge-on and shows as a line.

## verticalplane

![](fig/diffs/verticalplane.png)

A plane projection (Mercator). Neither shows the sections. Master computed the wall and drew it as a line
of zero area; PR #23 does not draw it at all (issue 6), without a message.

## verticalcap

![](fig/diffs/verticalcap.png)

A meridian section from 6° S to 86° S on the stretched grid `t31c2.4`, whose southern polar cap is
wide. Master stops at the edge of the cap and leaves a gap (red in the difference map). PR #23
bridges the cap, and the end point inside it takes the values of the nearest points (issue 8).

# Tests that need the options of PR #23

For these tests, master stops with `Unknown option`. Its image is the same scene with the heights
typed by hand: the heights of the standard atmosphere, multiplied by the exaggeration that PR #23
uses.

## verticallevel

![](fig/diffs/verticallevel.png)

Eight pressure levels, given in random order, `level.on`. Master needs the files sorted and the
heights typed. The pictures are the same, apart from the noise of the exact unpacking: PR #23 finds
the same heights by itself, whatever the order of the files.

## verticalgeopotential

![](fig/diffs/verticalgeopotential.png)

Heights from the geopotential of each level, exaggeration 50. The levels now follow the actual
height of each pressure surface instead of its standard-atmosphere height, so the colours move
slightly along the wall (orange), and the outline of the wall moves by a pixel here and there (red).

## verticalground

![](fig/diffs/verticalground.png)

Same, 1000 to 500 hPa, exaggeration 300, and a ground (the 925 hPa geopotential stands in for the
orography). Since the stand-in ground is the 925 hPa
surface itself, the 1000 hPa level is below the ground all along the section: the band between
1000 and 925 hPa is hidden, and the wall starts at 925 hPa, above the globe instead of on it. This
is the large orange area. With exaggeration 300, the troughs and ridges of the pressure surfaces
also show in the outline of the wall.

## verticaltkelevel

![](fig/diffs/verticaltkelevel.png)

The same TKE as `glob025verticaltke`, with `level.on`. The heights typed by hand in the old test
(0.002 to 0.3 Earth radius) had nothing to do with the levels (20 to 3000 m above ground). PR #23
reads them from the GRIB files and stretches the wall to a top of 0.1 Earth radius. The walls are
lower, hence the large red area; the field inside them is the same.

## verticallight

![](fig/diffs/verticallight.png)

Four pressure levels, light from 30° W, 30° N. Master ignores the light for vertical sections:
the wall has the plain palette colours. PR #23 shades it according to its orientation (issue 7),
which is why every pixel of the wall differs.

## verticalhybrid

![](fig/diffs/verticalhybrid.png)

Three levels along 20° S: the surface, 900 hPa and model level 32, with the surface pressure. In
master the heights must be typed, one for each level, the same everywhere. PR #23 computes the
height of the model level from the hybrid coefficients of the file and the surface pressure, at
each point (issue 5). Where the surface pressure is below 900 hPa, the 900 hPa level is below the
ground and the wall is hidden from the surface to level 32: over the Altiplano (68° W to 64° W)
and on a narrow strip near 47° W (surface pressure 891 to 900 hPa).

## verticalrelief

![](fig/diffs/verticalrelief.png)

A ribbon across the Alps over the T1798 orography, relief scale 0.03. Master ignores the
`geometry.height` options of a vertical field: the wall starts from the sphere, under the relief,
and the highest peaks poke through its lower part (green patches on the ribbon in the zoom). In
PR #23 the levels are stacked on the relief, and the top of the wall is 0.03 Earth radius above it
(issue 9). Seen from above, the difference is along the top and bottom edges of the ribbon.

# Reproducing

From the top of the tree of the branch, with a built tree of master in `MASTER` (e.g. a git worktree
with `share/glgrib/testdata` as a symbolic link to the test data):

```
share/doc/vertical/tools/compare_master.sh $MASTER OUT
perl -ne 'print "$1\n" if (m/^\s*.VERTICAL.\s*,.*,\s*(\w+)\s*=>/)' scripts/runtest.pl > OUT/tests.list
python3 share/doc/vertical/tools/compare_master.py OUT OUT/fig
```
