---
title: "glgrib fields: fixes"
subtitle: "branch fields-fixes"
date: 2026-12-25
---

# Summary

This branch fixes the problems of `FIELDS.pdf` that need no decision and that belong to this topic:
F5, F6, F8, F9, F10, and the code items of F11 that are not owned by another study (proposals
FP4 to FP8, FP9 in part). The problems shared with other studies are left to their owners, and
the decisions F2 and F12 were left to the maintainer. F7 was fixed after the decision X1
(`share/doc/decisions/DECISIONS.md`): see "Decision X1"; F2 and F12 after the decisions FP10 and
FP12, with the preferences keyed by `paramId` (LP13 b): see "Decisions FP10, FP12, LP13 (b)".

`tools/check.sh` checks each fix (17 cases, 15 for X1, and 41 for FP10, FP12 and LP13 b, all
passing). It uses `tools/probe.cc`, with new cases `scale` and `vdiff`, and a few images.

| # | Status | How |
|---|------------|---------------------------------------------|
| F1 | fixed in loading-fixes | `missing` passed to the CONTOUR and vector loads (L9) |
| F2 | fixed (decision FP10) | `geometry.frame` for every type, `hilo` for ISOFILL and the vector types, `diff` for the vector types; warnings for `geometry.height` and `mpiview` |
| F3 | left for loading-fixes | slot checks (L1) |
| F4 | left for loading-fixes | missing value of diff and interpolation (L5) |
| F5 | fixed | missing points skipped, ties broken by index, at least one ring, one ring more |
| F6 | fixed | labels pushed in grid order |
| F7 | fixed (decision X1) | `Ctrl-S` saves the palette into `~/.glGribrc/glGrib.db`; only `--palette.*` applied; none in diff mode; database cleaned |
| F8 | fixed | `goto` checks the buffer and skips missing points; cursor prints `missing`, 6 digits |
| F9 | fixed | VERTICAL uses `visible.on` and `opts.scale` |
| F10 | fixed | virtual palette range; 0 .. max speed for STREAM and PARTICLE |
| F11 | fixed in part | ISOFILL derives from `Field`; CONTOUR protects a constant height; `setScale` rescales the contour labels. Left: `fatal.on` (windows W7), "vector components" message (loading L9), interpolation rebuilds (animation A4) |
| F12 | fixed (decision FP12) | sign kept and documented in the help; "NAME (difference)" in the title |
| LP13 (b) | done | preferences also keyed by `paramId` (table `PARAMID2OPTIONS`), lookup and `Ctrl-S` |

# Changes

## F5: high and low labels

`hiloCount` and `setupHilo` (`src/glGrib/Field.cc`):

- **Missing points.** A missing centre (value equal to `meta[0].valmis`) is not labelled. A missing
  neighbour is crossed by the rings but not compared, so that a coast does not stop the search
  and an island is compared with the land beyond the sea.
- **Flat areas.** A neighbour equal to the centre with a smaller index counts as greater (for a
  high) or smaller (for a low). On a plateau, all points but one stop at the first ring: one label
  per plateau at most, and no blow-up of the cost.
- **Radius below the mesh.** `r = max (1, int (radius / mesh))`, and the rings explored are
  1 .. r (they were 1 .. r − 1: with r = 1 no neighbour was looked at, and every point was "H").
- The search for a low is skipped when the point is already a high (it was labelled "H" anyway).

| Case (probe) | master H / L, set-up | branch H / L, set-up |
|---|---|---|
| t224 temperature, radius 10° | 27 / 38, 0.39 s | 24 / 31, 0.10 s |
| same, values above 280 K missing | 52,104 / 21 (52,102 on missing points), 12.3 s | 36 / 18 (none on missing points), 0.08 s |
| t49 orography, radius 10° | 1,676 / 784 | 66 / 28 |
| t49 orography, radius 1° (mesh 2.8°) | 4,096 / 0 | 142 / 87 |
| t1198 orography, radius 10° | 36 / 34, 4.6 s | 36 / 32, 1.0 s |
| t1198 low cloud cover, radius 1° | 548,318 / 216,558, 27.8 s | 5,152 / 4,505, 0.96 s |

![High and low labels on master (top) and on the branch (bottom): values above 280 K missing, flat
sea of the t49 orography, radius 0.5° below the mesh.](fig/fix_hilo.png)

## F6: reproducible labels with collision

The threads now write the label of each point into an array (`0`, `H` or `L`); the labels are then
pushed in the order of the grid. Three runs with `hilo.radius 2.5 hilo.collision.on` give the same
image (they differed by 572 and 637 pixels).

## F8: `goto max` and the cursor

- `Shell::do_goto` returns when the buffer is not allocated (`no_value_pointer.on`: segmentation
  fault before), and searches the minimum or maximum among the points that are not missing:
  `goto max` on the SST goes to 22° S, 123° E instead of the missing point at 83.6° N, 330° E.
- `getPointerString` (`src/glGrib/Window.cc`) reads the buffers and the metadata of the field:
  a missing value prints `missing`, the others `%8.6g` (285.37 K prints `285.37`, not `285`). The
  cursor needs a window; this part is checked on the code only.

## F9: VERTICAL `visible` and scale

The private `_visible` and the `getScale` returning 1 are removed from `FieldVertical.h`: the
section follows `visible.on` (option, `H` and `Ctrl-F1..F10` keys) and is sorted by its scale.
`visible.off` now gives the image without the field.

## F10: palette range of STREAM and PARTICLE

`Field` gets two virtual methods, `getPaletteMinValue` and `getPaletteMaxValue`, used by
`setPaletteOptions`; by default they return the normed range as before. STREAM and PARTICLE
return 0 and the maximum speed, the range of their `setup`. After `set --field[0].palette...`
the palette goes from 0 to 29.896 on t224 (180 .. 182.466 before).

## F11: code

- `FieldIsoFill` derives from `Field` instead of `FieldPacked<8>`, which it did not use.
- `FieldContour`: a constant height field (`geometry.height.path`) gave 0 / 0 for the height of
  the lines, and no line was drawn; the height is now 0, as for a missing height (master: 23,523 pixels differ from the run without height; branch: 0).
- `Field::setScale` is virtual; `FieldContour` overrides it to rescale its labels with the lines
  (keys `G`, `Ctrl-G`), as `setup` does (`1.001 × scale`).

Not done here: catching `std::exception` and `fatal.on` (windows W7), the error message "Vector
components have different geometries" (loading L9), the rebuild of every field at every frame of an
interpolation (animation A4). Moving the relief of CONTOUR to the shared code of `FieldPacked`
and the 13 friend classes of `Field` are refactorings without a visible effect; they are left.

# Decision X1: preferences and `Ctrl-S` (F7)

Decided: the palette only, saved into `~/.glGribrc/glGrib.db`, no preferences in diff mode, and
the installed database cleaned.

- **What `Ctrl-S` saves.** `Field::saveOptions` (called by `Window::saveCurrentPalette`) copies
  the palette of the field into default options and writes their difference from the default:
  only `--palette.*` options. A default palette writes an empty entry (the preference is reset).
- **Where.** Always `~/.glGribrc/glGrib.db`. If it does not exist, the directory is created and
  the database found by `Resolve ("glGrib.db")` (normally the installed one) is copied there. The
  source tree and the installation are never written. The key prints what it did:
  `Created ~/.glGribrc/glGrib.db from ...` the first time, then
  `Saved the palette of SURFTEMPERATURE into ~/.glGribrc/glGrib.db : --palette.name ...`. Errors
  (no CLNOMA nor GRIB2 parameter, directory not writable, copy failed, SQL error) are printed as
  `Cannot save the palette into ... : reason`; glgrib goes on.
- **`$HOME`.** The user directory (`glGrib::userDir`, used by `Resolve` and `saveOptions`) is now
  `$HOME/.glGribrc`, with the password database only when `HOME` is not set (before: always the
  password database). This lets the checks use a temporary home; for a normal session it is the
  same directory.
- **What is applied.** `getUserPref` still reads the entry of the parameter (CLNOMA, then GRIB2),
  parses it over the options of the field (options given by the user win, as before), but copies
  back the palette only: `--type`, `--contour.*`, `--geometry.*`, `--vector.*` of old entries (in
  a user database made by an older glgrib) are ignored.
- **Diff mode.** With `diff.on`, `Field::create` does not read the preferences: the preference of
  a parameter is a palette for its values, not for a difference. The palette is then the one given
  (or the default palette) on the symmetric range of the difference, as before; `--diff A B` and
  the batch diff set `cold_hot` themselves, as before. `Ctrl-S` on a difference saves nothing
  ("the palette of a difference is not saved"), so that it cannot overwrite the palette of the
  parameter with that of a difference.
- **Installed database** (`share/glgrib/glGrib.db`, a file tracked in git). Removed: `CLNOMA =
  diff`, and the two pressure entries `MSLPRESSURE` and GRIB2 0/3/1 (`--type CONTOUR`, levels,
  labels and a one-colour palette: without the contour options their palette, black only, would
  draw a scalar pressure field in black). Stripped: `--vector.arrow.color` of `SURFAOSIP` and
  `--geometry.triangle_strip.on` of GRIB2 192/128/235 (their palettes stay). The tables
  `CLNOMA2OPTIONS` (43 entries) and `GRIB2OPTIONS` (6) now hold `--palette.*` options only. A
  `sqlite3 .dump` of the whole database before and after differs by these 7 lines only;
  `db/prefs-before.sql`, `db/prefs-after.sql` and `db/prefs.diff` keep the dumps of the two
  tables.

The checks use `tools/probe.cc` (new cases `pref`, the type and palette of a field after the
preferences, and `save`, which calls `Field::saveOptions` as `Ctrl-S` does; no command of the
shell reaches the key) and a temporary `HOME`, so the real `~/.glGribrc` is never read or written.
They check that the installed database is unchanged by `Ctrl-S`, that the saved palette comes
back, that an old user database (the `glGrib.db` of master, plus an entry with `--geometry` and
`--vector` options) gives its palettes only, and that a difference renders the same image with and
without `user_pref`.

# Decisions FP10, FP12, LP13 (b)

Decided (`share/doc/decisions/ANSWERS.md`): FP10, implement `geometry.frame` for every type,
`hilo` for ISOFILL and the vector types, `diff` for the vector types (this replaces the rejection
of LP14), and warn for the rest; FP12, keep the sign, document it, "difference" in the title;
LP13 (b), preferences also keyed by `paramId`.

## FP10: shared options

- **`geometry.frame`.** `Field::renderFrame` now checks `geometry.frame.on` and that the geometry
  has a frame, and every type calls it at the end of its `render`: CONTOUR, ISOFILL, STREAM,
  PARTICLE and VERTICAL were added to SCALAR and VECTOR. VERTICAL draws the frame of the grid of
  its fields (also on plane projections, where the section itself is not drawn).
- **`hilo`.** ISOFILL calls `setupHilo` on its values, as SCALAR does; VECTOR, STREAM and PARTICLE
  on the norm (after `uv2nd`, so with the map factor of stretched grids, and with the missing
  points of the norm). The labels are drawn after the field.
- **`diff` for the vector types.** VECTOR, STREAM and PARTICLE pass `diff.on` to the two loads of
  the components: `Loader::load` with `mult = 2` reads `path[2 slot + base] − path[2 (slot + 1) + base]`,
  that is u and v of the pair `slot` minus those of the pair `slot + 1`. The norm and the direction
  are then those of the difference vector; STREAM draws the lines of the difference, PARTICLE moves
  its particles with it. No rejection of `diff.on` for vectors was left on this branch (it was on
  `loading-fixes` only, removed by 9e86a1ac). `tools/probe.cc vdiff` compares the norm and the
  direction with the difference computed from the four files at 7 points (700 and 925 hPa winds
  of `glob01`): equal to 10^−3^ m/s and 10^−2^ degree for the three types.
- **Warnings.** `Field::create` holds a list of (option, types) and prints, for a field whose
  option is on and whose type is in the list,
  `Warning: geometry.height.on is not supported by ISOFILL fields; ignored`; the field is
  created. The list: `geometry.height.on` for ISOFILL, STREAM, PARTICLE; `mpiview.on` for every
  type but SCALAR; and, for VERTICAL, `hilo.on` and `diff.on` (the last two "no" cells of the
  matrix that the decision does not implement; VERTICAL has its own heights, so
  `geometry.height` is not in its list).

![`geometry.frame.on` (width 5) on the Lambert grid of `aro2.5`, for every type (PARTICLE is
black in its first frame; the section of VERTICAL, along 45 N .. 48 N, is too thin to see at this
scale). Before, only SCALAR and VECTOR drew it.](fig/fp10_frame.png)

![`hilo.on` for ISOFILL (t224 temperature), VECTOR, STREAM and PARTICLE (t224 wind, norm). Before,
none of them drew labels.](fig/fp10_hilo.png)

![`diff.on` with VECTOR: wind at 700 hPa, at 925 hPa, and their difference (norm in colour,
arrows of the difference). Before, `diff` was ignored and the image was the 700 hPa
wind.](fig/fp10_diff.png)

## FP12: sign and title of a difference

- The sign stays `path[slot] − path[slot+1]`. The help says so:
  `--field[0].diff.on`: "Show the difference path[slot] - path[slot+1] : first path minus second
  (u and v pairs for vector types)"; `--diff.on`: "Enable difference mode : first file of
  diff.path minus second".
- **Title.** When `scene.title.on` shows the name of the field (no `scene.title.text`),
  `Scene::updateTitle` appends " (difference)" for a field with `diff.on`: `t (difference)`,
  `SURFTEMPERATURE (difference)`. This short form was chosen because the title is one line in a
  corner and the order of the terms is in the help; the file names were not added (long paths).
  The name used in the file names of the snapshots (`%F`) is not changed.

![Title of `scalar_diff` with `scene.title.on`: the field has no CLNOMA nor shortName on this
branch, hence the GRIB2 numbers.](fig/fp12_title.png)

## LP13 (b): preferences keyed by `paramId`

- `FieldMetadata` gets `paramId`, read with ecCodes for GRIB1 and GRIB2 (0 when unknown).
- **Lookup.** `getUserPref` reads `CLNOMA2OPTIONS`, then `GRIB2OPTIONS`, then the new table
  `PARAMID2OPTIONS (paramId INTEGER PRIMARY KEY, OPTIONS VARCHAR (500))`. A user database made
  by an older glgrib has no such table: the third lookup is then skipped (checked in
  `sqlite_master`).
- **`Ctrl-S`.** `saveOptions` writes as before the CLNOMA entry (if the field has a CLNOMA) and the
  GRIB2 entry (if it has a GRIB2 parameter), and now the `paramId` entry when the field has a
  `paramId` and no CLNOMA. A GRIB2 field writes both its GRIB2 and its `paramId` entries: the GRIB2
  entry is read first, so writing only the `paramId` one would not bring the palette back. The
  table is created if the user database has none. Message:
  `Saved the palette of paramId 129 into ~/.glGribrc/glGrib.db : ...`, or
  `GRIB2 0/0/0 and paramId 130` for a GRIB2 field.
- **Colours or values given: no preference.** A first full render showed that `contour5`,
  `contour9`, `shading`, `tempcontour` and `z500t850` changed: they show GRIB1 temperatures
  (paramId 130 and 167) with `--palette.colors` and/or `--palette.values` but no `--palette.name`,
  and the per-option rule of X1 (options given win, the others come from the preference) gave
  them the name `cold_hot_temp` and the range 253.15 .. 313.15 of the new entries over their own
  colours. This is not the intended preference. `getUserPref` now returns without applying the
  preference when the field was given `--palette.colors` or `--palette.values` (a colour table
  of the user's own). Other palette options given (`name`, `min`, `max`...) still win option by
  option over the preference, as with X1: a first try that skipped the preference for any
  `--palette.*` option changed 22 other tests (`isofilltemp`, `interpolation`, the `vertical*`
  tests...), which give a palette name and take the range from the CLNOMA or GRIB2 preference.
- **Installed database.** `share/glgrib/glGrib.db` gets the table, filled from `GRIB2OPTIONS` by
  `tools/paramid.sh`: for each GRIB2 entry it writes a GRIB2 message from the sample of ecCodes
  with `grib_set` (discipline, category, number) on six usual levels (surface, 850 hPa, 2 m and
  10 m above the ground, hybrid level 1, entire atmosphere) and reads its `paramId` with
  `grib_get` (ecCodes 2.34.1); every `paramId` found gets the options of the entry. The GRIB2
  lookup of glgrib ignores the level, so a GRIB2 entry gives several `paramId`. Discipline 192,
  category 128 is the ECMWF local encoding of the GRIB1 table 128, whose `paramId` is the number
  (ecCodes still maps 192/128/4, 5, 6 so); ecCodes 2.34 no longer maps 192/128/235 (skt, now
  WMO 0/0/17), so the script adds this rule. The 8 entries (palette options only, X1) are in
  the table below.

| GRIB2 entry | `paramId` | Palette |
|---|---|---|
| 0/0/0 | 130 t, 167 2t | `cold_hot_temp` 253.15 .. 313.15 |
| 0/3/5 | 156 gh, 228002 orog | `topo` 0 .. 8000 |
| 0/6/1 | 228164 tcc | `cloud` 0 .. 100 |
| 0/19/11 | 260155 tke | `brg` |
| 2/3/18 | 260360 sot | `cold_hot_temp` 253.15 .. 313.15 |
| 192/128/235 | 235 skt | `cold_hot_temp` 253.15 .. 313.15 |

- `db/paramid.sql` is the SQL applied, `db/paramid.diff` the difference of the `sqlite3 .dump`
  of the whole database before and after (the table and its 8 rows only).
- **Tests.** No test image changes: the GRIB1 tests that show a field of these `paramId`
  (temperatures 130 and 167: `contour5`, `contour9`, `shading`, `tempcontour`, `z500t850`) all
  give their palette; the other GRIB1 tests show parameters without an entry (`sst` 34, `z` 129,
  `msl` 151, `tp` 228, `u`/`v`, `vo`, `10fg6`). A GRIB1 temperature shown without a palette, such as
  `glgrib share/glgrib/testdata/t850.grib`, now gets `cold_hot_temp` 253.15 .. 313.15, as the
  same field in GRIB2 does.
- Note for the merge with `palette-fixes`: the decision P4 removes the built-in palettes
  `cold_hot_temp` and `cloud`, used by 6 of the 8 new entries as by the GRIB2 entries.

![`t850.grib` (GRIB1, paramId 130) without a palette: before (default palette) and after
(preference `cold_hot_temp` 253.15 .. 313.15 of the GRIB2 temperature).](fig/lp13_t850.png)

# Checks

`share/doc/fields/tools/check.sh`, run from the top of the tree after the build:

```
## F5 : high and low labels
ok     no label on missing points (values above 280 K missing)
ok     t49 orography, radius 10 : fewer than 100 H (was 1676)
ok     radius below the mesh : not every point is H (was 4096)
ok     low cloud cover t1198, radius 1 : set-up below 5 s (was 28 s)
## F6 : high and low labels with collision are reproducible
ok     runs 1 and 2 identical
ok     runs 1 and 3 identical
## F8 : goto max, cursor value
ok     goto max on the SST : not the missing point 83.6 N 330 E
ok     goto max with no_value_pointer.on : no crash
ok     cursor : 'missing' and %8.6g (code)
## F9 : VERTICAL visible and scale
ok     visible.off hides the section
ok     visible.off gives the image without field
ok     getScale returns opts.scale
## F10 : palette range of STREAM and PARTICLE after setPaletteOptions
ok     STREAM : 0 .. max speed
ok     PARTICLE : 0 .. max speed
## F11 : code
ok     FieldIsoFill derives from Field
ok     CONTOUR on a constant height : lines drawn
ok     setScale rescales the contour labels
## X1 : preferences (palette only, saved in ~/.glGribrc, none in diff mode)
ok     Ctrl-S creates ~/.glGribrc/glGrib.db from the installed one
ok     Ctrl-S prints what and where
ok     Ctrl-S stores the palette only
ok     Ctrl-S leaves the installed glGrib.db unchanged
ok     the saved palette is applied back
ok     Ctrl-S on a difference saves nothing
ok     Ctrl-S without a writable home : message, no abort
ok     old entry of prmsl (--type CONTOUR, levels) : SCALAR, its --palette.colors only
ok     old entry with --geometry and --vector options : palette only
ok     an option given wins over the preference
ok     diff of two temperatures : no preferences (default palette)
ok     diff rendered with and without user_pref : same image
ok     installed glGrib.db : no option other than --palette.*
ok     installed glGrib.db : no CLNOMA = diff, no prmsl entry
ok     prmsl with the installed glGrib.db : SCALAR, default palette
## FP10 : geometry.frame, hilo, diff for every type; warnings
ok     geometry.frame drawn by SCALAR
ok     geometry.frame drawn by CONTOUR
ok     geometry.frame drawn by ISOFILL
ok     geometry.frame drawn by VECTOR
ok     geometry.frame drawn by STREAM
ok     geometry.frame drawn by PARTICLE
ok     geometry.frame drawn by VERTICAL
ok     hilo labels drawn by ISOFILL
ok     hilo labels drawn by VECTOR
ok     hilo labels drawn by STREAM
ok     hilo labels drawn by PARTICLE
ok     VECTOR diff : norm and direction of (u1 - u2, v1 - v2) at 7 points
ok     STREAM diff : norm and direction of (u1 - u2, v1 - v2) at 7 points
ok     PARTICLE diff : norm and direction of (u1 - u2, v1 - v2) at 7 points
ok     geometry.height.on on ISOFILL : warning, field created
ok     geometry.height.on on STREAM : warning, field created
ok     geometry.height.on on PARTICLE : warning, field created
ok     mpiview.on on VECTOR : warning
ok     mpiview.on on STREAM : warning
ok     mpiview.on on PARTICLE : warning
ok     mpiview.on on CONTOUR : warning
ok     mpiview.on on ISOFILL : warning
ok     mpiview.on on VERTICAL : warning
ok     no warning for SCALAR with geometry.height.on and mpiview.on
## FP12 : sign of a difference in the help, difference in the title
ok     help of --field[].diff.on gives the sign
ok     title of a difference : NAME (difference)
ok     title of a field : NAME
## LP13 (b) : preferences keyed by paramId (table PARAMID2OPTIONS)
ok     installed glGrib.db : 8 paramId entries, palette options only
ok     GRIB1 t850 (paramId 130) : palette of GRIB2 0/0/0
ok     GRIB1 2 m temperature (paramId 167) : same palette
ok     GRIB1 z500 (paramId 129, no entry) : default palette
ok     colours given : the preference is not applied (no name nor range of the preference)
ok     GRIB2 temperature : GRIB2 entry before paramId entry
ok     GRIB1 temperature : paramId entry
ok     Ctrl-S on a GRIB1 field : stored under its paramId
ok     Ctrl-S on a GRIB1 field : PARAMID2OPTIONS entry
ok     Ctrl-S on a GRIB1 field : palette applied back
ok     Ctrl-S on a field with a CLNOMA : no paramId entry
ok     Ctrl-S leaves the installed glGrib.db unchanged
ok     user database without PARAMID2OPTIONS : GRIB1 field, default palette, no error
ok     user database without PARAMID2OPTIONS : Ctrl-S creates the table

0 failure(s)
```

# Render of the 207 tests

All 207 tests were rendered with the branch (`merge-tools/renderall.sh`) and compared with the
master render: no test failed (as on master; `shell_batch` writes no image on either side).

- 186 tests have identical frames. 20 differ by run-to-run noise only (MSAA of the Intel
  driver): the known noisy tests (`citylight`, `mpihalo`, `palette_values*`, `particle_stream`,
  `ptypefixed`, `ssmigeopoint*`, `stream_*`, `streammotion`) and `joachim`, `precipfixed`,
  `verticaltkelevel`, `z500t850` (1 to 15 pixels), `isofill_level`, `obstrackaircraft`,
  `precipeurope` (1 to 14 pixels, none left with `-fuzz 3%`).
- **`hilo`** (163 pixels, also with `-fuzz 3%`): two "L" labels less (north of Scandinavia and at
  the southern tip of Africa). The rings now go up to the radius (F5): these points have a smaller
  value in the last ring. No test uses missing values or flat areas with `hilo`.

![The `hilo` test on master and on the branch.](fig/fix_hilo_test.png)

## Render after the decision X1

The 207 tests were rendered again with the X1 commit (`merge-render/fields-x1`) and compared with
the render of the fields fixes (`merge-render/fields-fixes`): no test failed, 185 tests have
identical frames, and the 21 others differ by run-to-run noise only (`citylight`, `mpihalo`,
`palette_values*`, `particle_stream`, `ptypefixed`, `ssmigeopoint*`, `stream_*`, `streammotion`,
and `contourlabels`, `glob025verticaltke`, `obskmglobe`, `verticaltkelevel`, `isofill_level`,
`obstrackaircraft`, `precipeurope`, `precipfixed` by 1 to 11 pixels). No test uses a preference
that the cleaning removed (16 tests give `user_pref.off`, the pressure tests give their type), so
no reference image changes for X1.

## Render after the decisions FP10, FP12, LP13 (b)

The 207 tests were rendered again with the three commits (`merge-render/fields-decisions`) and
compared with the render of X1 (`merge-render/fields-x1`): no test failed, the warnings printed
are the same, 184 tests have identical frames, and the 23 others differ by run-to-run noise only
(`citylight`, `mpihalo`, `palette_values*`, `particle_stream`, `ptypefixed`, `ssmigeopoint*`,
`stream_*`, `streammotion`, and `contourlabels`, `glob025verticaltke`, `isofill_level`,
`joachim`, `obskmglobe`, `obstrackaircraft`, `obstrackbuoy`, `precipeurope`, `precipfixed`,
`verticaltkelevel` by 1 to 10 pixels). No test combines `geometry.frame`, `hilo` or `diff` with
the types that now support them, nor `scene.title` with `diff`; the GRIB1 tests that show a
temperature give their colours (see LP13 above). No reference image changes.

# Reference images

One reference image updated: `share/doc/glgrib/samples/hilo/TEST_0000.png` (none for X1, nor for
FP10, FP12 and LP13 b).

# What is left

- **Decisions:** none left for this topic. F7 is done (decision X1; the help of `Ctrl-S` is
  changed on `windows-fixes`), F2 and F12 (decisions FP10, FP12), and the `paramId` preferences
  (LP13 b).
- `geometry.height` on ISOFILL, STREAM and PARTICLE and `mpiview` on the types other than SCALAR
  print a warning; implementing them needs shader changes (FP10: later).
- The `glGrib.db` of a user made before this branch has no `PARAMID2OPTIONS` table, and, as it is
  found before the installed one, gives no `paramId` preferences until the first `Ctrl-S` on a
  field with a `paramId` (which creates the table, empty but for that entry).
- **Other topics:** F1 (loading-fixes, L9), F3 (loading, L1), F4 (loading, L5), and in F11 the
  `fatal.on` abort (windows, W7), the "vector components" message (loading, L9) and the
  interpolation rebuilds (animation, A4).
- `goto max` and `goto min` still work for one-buffer fields only (not on the norm of a vector
  field).
