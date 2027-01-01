---
title: "glgrib vertical sections: heights of the levels, master against the branch"
subtitle: "Implementation of HEIGHTS.md (V1, V2), branch vertical-heights"
date: 2026-12-06
---

# Summary

The branch implements the design of `HEIGHTS.md`:

| Option (`--field[0].vertical.height.*`) | Master | Branch |
|---|---|---|
| none | invented shape `z (0.1 + x (1 − x))` | uniform, top of the wall at 0.1 Earth radius |
| `uniform.on`, `uniform.dz` | `k × dz`, dz = 0.05 | unchanged when dz is given; default dz = `top / (Nz − 1)` |
| `constant.on`, `constant.levels` | list in Earth radii | unchanged |
| `level.on` | — | height of each file from its GRIB level (pressure: standard atmosphere; height above ground or sea); files in any order |
| `path` | — | one geopotential or height file per level, interpolated at each point |
| `exaggeration` | — | metres to Earth radii; 0 (default): top of the wall at `top` |
| `top` | — | 0.1 Earth radius |
| `ground.path` | — | surface height or geopotential: points below the ground are hidden |
| `factor` | — | conversion to metres when the unit of a height file is not known |

Against master, the reference:

- **Unchanged:** the five tests that give their heights (`constant.on`) are identical, apart
  from 0 to 3 pixels of noise. So are sections with an explicit `uniform.dz`.
- **Changed:** the tests without a height option (`wirevertical`, `roughvertical`) get flat
  walls instead of the invented bump. Their reference images are updated.
- **New:** pressure levels without typing heights; real heights from the geopotential;
  heights above ground; levels in any order; a ground mask. Four new tests cover them.

Run time: `level.on` costs nothing. `path` loads one more file per level: 0.74 s instead of
0.56 s for 12 levels of the 0.25° grid.

# Changes

| File | Change |
|---|---|
| `include/glGrib/FieldMetadata.h`, `src/glGrib/Loader.cc` | GRIB keys `typeOfLevel`, `level`, `units` read with each field |
| `include/glGrib/Options.h` | `uniform.on` on by default, `uniform.dz` 0 (automatic); `level.on`, `path`, `factor`, `exaggeration`, `top`, `ground.path` |
| `include/glGrib/FieldVertical.h` | height mode (uniform, constant, level, field) and step, set by `setup`, used by `render` |
| `src/glGrib/FieldVertical.cc` | standard atmosphere, `levelHeight`, `heightFactor`; one interpolation function for values, heights and ground; the four modes; sorting of the levels; ground mask; exaggeration; the invented shape removed |
| `scripts/runtest.pl` | tests `verticallevel`, `verticalgeopotential`, `verticalground`, `verticaltkelevel` |

The shader `VERTICAL.vs` does not change. `render` now selects its branch from the mode
computed by `setup`, not from the options. With `uniform.on` on by default, the options alone
no longer tell which mode applies.

Heights in metres come from three sources:

- **GRIB level:** `heightAboveGround` and `heightAboveSea` in metres; `isobaricInhPa` and
  `isobaricInPa` through the ICAO standard atmosphere (four layers, down to 1 hPa);
  `surface` and `meanSea` at 0.
- **FA field names:** `P50000…` (Pa; `P00000` is 1000 hPa) and `H00020…` (m).
- **Height files:** geopotential is recognised by its units (`m**2 s**-2`) or its FA name
  (`…GEOPOTENTIEL`) and divided by *g*; heights in `m` or `gpm` are used as they are;
  anything else needs `factor`.

A level type without a height stops the field with a message, for example on model levels:
`vertical.height.level.on : no height for level type 'hybridPressure' (S105TEMPERATURE); use vertical.height.path`.

# Comparison with master

`tools/compare.sh` renders every scene with master (a worktree) and with the branch.
`tools/compare.py` compares the images pixel by pixel.

| Scene | Pixels | Differ | By more than 30 | Time master (s) | Time branch (s) |
|---|---:|---:|---:|---:|---:|
| test `glob025verticaltke`, `constant.on` | 960,000 | 0 | 0 | 1.15 | 1.16 |
| test `tempvertical1`, `constant.on` | 960,000 | 3 | 0 | 1.25 | 1.26 |
| test `tempvertical2`, `constant.on` | 640,000 | 3 | 0 | 1.14 | 1.18 |
| test `tempvertical3`, `constant.on` | 640,000 | 0 | 0 | 0.62 | 0.67 |
| test `tempvertical4`, `constant.on` | 960,000 | 1 | 0 | 1.03 | 1.09 |
| test `wirevertical`, no height option | 640,000 | 12,211 (1.9 %) | 11,977 | 0.22 | 0.24 |
| test `roughvertical`, no height option | 640,000 | 32,840 (5.1 %) | 30,852 | 0.23 | 0.25 |
| no height option, 12 levels | 1,080,000 | 60,108 (5.6 %) | 56,441 | 0.56 | 0.57 |
| `uniform.on`, `dz` 0.01 | 1,080,000 | 0 | 0 | 0.58 | 0.58 |
| heights typed by hand (master) / `level.on`, exaggeration 50 | 1,080,000 | 843 (0.1 %) | 6 | 0.55 | 0.57 |
| typed heights (master) / geopotential, exaggeration 50 | 1,080,000 | 10,745 (1.0 %) | 1,380 | 0.56 | 0.74 |
| same, 1000-500 hPa, exaggeration 300 | 1,080,000 | 52,914 (4.9 %) | 4,147 | 0.49 | 0.60 |
| TKE: typed heights (master) / `level.on` | 960,000 | 216,949 (22.6 %) | 209,284 | 1.15 | 1.19 |

Orange: the pixel differs; red: by more than 30 levels out of 255 on a channel.

## Tests of the test suite

The five tests with `constant.on` are unchanged:

![tempvertical1.](fig/compare/test_tempvertical1.png)

![glob025verticaltke.](fig/compare/test_glob025verticaltke.png)

The two tests without a height option lose the invented bump. Their two levels are now 0 and
0.1 Earth radius:

![wirevertical.](fig/compare/test_wirevertical.png)

![roughvertical.](fig/compare/test_roughvertical.png)

## No height option (V1)

![12 pressure levels without a height option. Master: the invented shape, up to 0.35 Earth radius in the middle. Branch: uniform steps, top at 0.1 Earth radius.](fig/compare/default.png)

## Heights from the GRIB levels (V2)

In master, the user types the heights of the levels in Earth radii. Here they are the
standard atmosphere heights, rounded to 10 m and exaggerated 50 times. With `level.on` and
`exaggeration 50`, the branch computes them from the pressure of each file. The images differ
by 843 pixels, from the rounding of the typed heights. Without `exaggeration`, the factor is
automatic: 39.4 here, so that 100 hPa (16.2 km) stands at 0.1 Earth radius.

Given in a shuffled order (500, 1000, 150, 700 …), the same files give the same image to
the pixel: `level.on` sorts the levels by height.

![Master: heights typed by hand. Branch: level.on. Bottom right: automatic exaggeration.](fig/compare/level.png)

## Heights from the geopotential (V2)

With `path`, each point of each level takes its height from the geopotential of the same
level. At 500 hPa, the geopotential height of the test data ranges from 4810 to 5930 m over the globe. With an
exaggeration of 300, the levels follow the troughs and ridges, while the standard atmosphere
draws concentric arcs.

![Levels 1000-500 hPa, exaggeration 300. Master: standard atmosphere heights typed by hand. Branch: geopotential.](fig/compare/geopotential.png)

## Ground mask

The test data have no orography on the grid of the pressure levels. The 925 hPa geopotential
stands in for the ground, to check the mechanism: the 1000 hPa level lies below it, so the
quads between 1000 and 925 hPa are hidden, and the wall starts at 925 hPa.

![Left: geopotential, exaggeration 300. Right: same, with ground.path set to the 925 hPa geopotential.](fig/compare/ground.png)

## Heights above ground: TKE

The test `glob025verticaltke` types seven heights, `0.002 0.05 0.1 … 0.30`, for levels at
20, 500, 1000 … 3000 m above ground. Those heights are not proportional: 20 m gets 0.002 and
500 m gets 0.05. With `level.on`, the heights come from the GRIB levels and are proportional,
with the top at 0.1 Earth radius (automatic exaggeration 212). The new test
`verticaltkelevel` covers this case; `glob025verticaltke` keeps its typed heights.

![TKE, 12 sections. Master: typed heights. Branch: level.on.](fig/compare/tke.png)

# New tests

| Test | Checks |
|---|---|
| `verticallevel` | 8 pressure levels given in a shuffled order, `level.on` |
| `verticalgeopotential` | 8 pressure levels, heights from the geopotential, exaggeration 50 |
| `verticalground` | 5 levels, geopotential, exaggeration 300, 925 hPa geopotential as the ground |
| `verticaltkelevel` | the TKE sections with `level.on` (heights above ground) |

# Compatibility

- Without a height option, walls are uniform and their top is at 0.1 Earth radius. Before,
  they had the invented bump.
- `uniform.on` without `dz` now spreads the levels up to 0.1 Earth radius. Before, the step was
  0.05 per level whatever the number of levels. An explicit `dz` behaves as before.
- `constant.on` is unchanged.
- With several options, the order is `path`, `level.on`, `constant.on`, `uniform`.

# Limits

- No orography on the same grid as pressure levels in the test data: the ground mask is
  tested with a stand-in.
- Model levels need `path` (a geopotential on the same levels).
- The relief drawn under the wall (`geometry.height.on`) has its own scale, not in metres.
