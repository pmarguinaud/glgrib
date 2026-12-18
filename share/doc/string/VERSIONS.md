---
title: "glgrib text rendering: master, phase A, phase B"
subtitle: "Pictures of the differences (PR #19 and PR #20)"
date: 2026-12-05
---

# Versions compared

| Name | Branch | Content |
|---|---|---|
| master | `master` (ed37a516) | before the text work |
| A | `text-fixes` (PR #19) | fixes of `STRING.md`: discard on alpha, element buffers, `update` truncates, pole orientation, title margin, `scene.text.side` |
| B | `text-glyphs` (PR #20) | table of glyphs, layout from glyph metrics; no change of output intended |

The same six scenes were rendered with the three builds (`tools/versions.sh`; the commands
only use options that exist in master). Each row shows a magnified crop of master, A and B,
then two difference maps: the dimmed image with the pixels that differ in red (brighter for
larger differences, |difference| × 8), from master to A and from A to B. The numbers count the
pixels that differ in the whole image.

| Scene | master → A | A → B |
|---|---|---|
| Two overlapping white strings | 1941 px | 0 |
| Overlapping city labels | 3297 px | 0 |
| Title | 6385 px | 0 |
| Labels at latitude 90 | 966 px | 0 |
| Small high/low label | 97 px | 0 |
| Colour bar labels | 850 px (at most 13 levels of 255) | 0 |

**A changes what it was meant to change; B changes nothing.**

# Overlapping strings

![`OVERLAP` drawn first, then `XXXXXXX` (both white, no background). In master, the transparent part of the quads of `OVERLAP` writes the depth buffer and hides `XXXXXXX` wherever the quads overlap: only the top of the X's is left. In A and B, the second string is drawn; small nicks remain where the ink of the two strings crosses (the first drawn wins the depth test at its soft edges).](fig/versions/versions_overlap.png)

![City labels around the Ruhr (white, fov 1.5). In master, Essen is hidden by the quads of Duisburg, and parts of The Hague, Rotterdam, Dusseldorf, Cologne and Brussels are cut by neighbouring labels and points. In A and B, all labels are drawn.](fig/versions/versions_cities.png)

# Title

![Default title (field name). In master, alignment `NW` at `y = 1` puts the top of the capitals on the edge of the window; in A and B, `scene.title.y` defaults to 0.99. The whole string moves down by 1 % of the window height, hence the large count.](fig/versions/versions_title.png)

# Labels at the pole

![Longitude labels put at latitude 90 (`--grid.labels.lat 90`). Labels lie in the tangent plane, oriented by the local East, which vanishes at the pole: in master, each label gets the direction of rounding noise (a rosette); in A and B, the East of longitude 0 is used, and all labels share one orientation.](fig/versions/versions_pole.png)

# Faint fringe of the glyphs

![A small `L` (high/low label, polar stereographic projection, magnified 8 times). A discards the fragments whose alpha is below 0.05: the faintest pixels of the fringe of linear filtering disappear. They were invisible on their own but wrote the depth buffer.](fig/versions/versions_hilo.png)

![Colour bar labels: the same effect, at most 13 levels of 255. This is the change seen in most reference images of PR #19.](fig/versions/versions_colorbar.png)

# All scenes

![All rows.](fig/versions/versions.png)
