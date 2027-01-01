---
title: "glgrib vertical sections: heights of the levels"
subtitle: "Detailed solution for V1 (invented default shape) and V2 (no real vertical coordinate)"
date: 2026-12-06
---

# The problem

A `VERTICAL` field takes one GRIB file per level. Each level needs a height, and today there are
three ways to get one (`FieldVertical::setup`, lines 381-505):

| Options | Height of level *k* | Buffer |
|---|---|---|
| none (default) | `k / (Nz − 1) × (0.1 + x (1 − x))`, *x* = position along the path, 0 to 1 | one per point and level (`Nx × Nz`) |
| `height.uniform.on` | `k × dz` Earth radii (`dz` = 0.05) | none |
| `height.constant.on` | `levels[k]` Earth radii, given by the user | one per level (`Nz`) |

- **V1:** the default gives the wall a bump that has nothing to do with the data. It is also
  the only mode that fills the per-point buffer, so no real per-point height is possible.
- **V2:** the two other modes take Earth radii chosen by hand. The data already carry the
  height: in the GRIB level of each file (500 hPa, 20 m above ground), or in a geopotential
  field on the same levels.

# The solution in short

1. **Make `uniform` the default** and remove the bump.
2. **Add two height sources:**
   - `height.level.on`: one height per level, read from the GRIB metadata of each file;
   - `height.path`: one height per point and level, from geopotential or height files.
3. **Use physical units for the new sources**, in metres, converted to Earth radii with an
   exaggeration factor. By default the factor is chosen automatically so that the top of
   the wall stands at 0.1 Earth radius, about the height of today's walls.

The shader needs no change: it already reads a height per level (`lconstantz`) or per point
(the default branch). Only the CPU side of `FieldVertical::setup`, the options and the
metadata change.

# Options

`--field[0].vertical.height.*`:

| Option | Default | Meaning | Status |
|---|---|---|---|
| `uniform.on` | **on** | `k × dz` Earth radii | default changed (V1) |
| `uniform.dz` | **0** | step in Earth radii; 0: `top / (Nz − 1)` | default changed (implementation) |
| `constant.on`, `constant.levels` | off | list of heights in Earth radii | unchanged |
| `level.on` | off | heights from the GRIB level of each file | new |
| `path` | empty | one geopotential or height file per level | new |
| `exaggeration` | 0 | metres to Earth radii: `z = exaggeration × h / 6371 km`; 0 means automatic | new |
| `top` | 0.1 | with automatic exaggeration, height of the top of the wall (Earth radii) | new |
| `ground.path` | empty | surface height or geopotential; points below the ground are hidden | new, optional |

Priority, when several are given: `path`, then `level.on`, then `constant.on`, then
`uniform`. With `path` or `level.on`, `uniform.on` (now on by default) is ignored without a
message.

Examples:

```
# Temperature on pressure levels, heights from the standard atmosphere
--field[0].type VERTICAL --field[0].vertical.lon 10 10 --field[0].vertical.lat -60 70
--field[0].path glob025/pl_1000_t.grib2 glob025/pl_850_t.grib2 ... glob025/pl_100_t.grib2
--field[0].vertical.height.level.on

# Same, real heights from the geopotential, exaggerated 50 times
--field[0].vertical.height.path glob025/pl_1000_z.grib2 glob025/pl_850_z.grib2 ... glob025/pl_100_z.grib2
--field[0].vertical.height.exaggeration 50

# TKE on heights above ground (test glob025verticaltke), without the list of heights
--field[0].path glob025/sfc_20_tke.grib2 ... glob025/sfc_3000_tke.grib2 --field[0].vertical.height.level.on
```

# Height sources

## `uniform` (new default, V1)

Unchanged, apart from becoming the default. In the implementation, the default step is also automatic (`dz` = 0: the top of the wall at `top`, 0.1 Earth radius): with the old 0.05, a wall of 12 levels was 0.55 Earth radius tall. An explicit `dz` keeps its meaning. Lines 391 and 505 go away: the bump
`z (0.1 + (1 − x) x)` disappears, and the per-point buffer is filled only by `height.path`.

## `level.on`: from the GRIB metadata

`FieldMetadata` gains two members, read by `Loader` (`src/glGrib/Loader.cc`, next to
`forecastTime`):

```cpp
std::string typeOfLevel;   // GRIB key typeOfLevel, e.g. "isobaricInhPa", "heightAboveGround"
double level = 0;          // GRIB key level, in the unit of typeOfLevel
```

A function `levelHeight (const FieldMetadata &)` returns the height in metres:

| `typeOfLevel` | Height (m) |
|---|---|
| `heightAboveGround`, `heightAboveSea` | `level` |
| `isobaricInhPa` | standard atmosphere `H (level)` (below) |
| `isobaricInPa` | `H (level / 100)` |
| `surface` | 0 |
| FA files: name `P` + 5 digits in Pa (`P50000TEMPERATURE`; `P00000` is 1000 hPa), before the GRIB level | `H (Pa / 100)` |
| FA files: name `H` + 5 digits (`H00020TEMPERATURE`) | metres |
| anything else (model levels `hybrid`, FA `S001…`, potential temperature…) | error: *use height.path* |

Model levels have no fixed height: their height depends on the surface pressure. For them,
`height.path` is the way.

**Standard atmosphere (ICAO).** Geopotential height for a pressure *p*, layer by layer:
`H = Hb + Tb / L × ((p / pb)^(−L R / g) − 1)`, or `H = Hb + R Tb / g × ln (pb / p)` when
`L = 0`. The layers are:

| From | Base temperature *Tb* | Lapse rate *L* | Base pressure *pb* |
|---|---|---|---|
| 0 km | 288.15 K | −6.5 K/km | 1013.25 hPa |
| 11 km | 216.65 K | 0 | 226.32 hPa |
| 20 km | 216.65 K | +1 K/km | 54.75 hPa |
| 32 km | 228.65 K | +2.8 K/km | 8.68 hPa |

This covers pressures down to 1 hPa (48 km). Compared with the global mean of the
geopotential of the test data (glob025, `z / g`):

| Level (hPa) | Standard atmosphere (m) | Mean of z / g (m) | Difference (m) |
|---:|---:|---:|---:|
| 1000 | 111 | 76 | −35 |
| 925 | 762 | 722 | −40 |
| 850 | 1457 | 1414 | −43 |
| 700 | 3012 | 2974 | −39 |
| 500 | 5574 | 5558 | −17 |
| 300 | 9164 | 9174 | +10 |
| 200 | 11784 | 11826 | +42 |
| 100 | 16180 | 16154 | −25 |
| 50 | 20576 | 20395 | −182 |
| 10 | 31055 | 30601 | −453 |
| 1 | 47824 | 47063 | −761 |

The error is below 45 m (1 %) up to 100 hPa, and below 2 % above. At an exaggeration of 50,
45 m is a fifth of a pixel on a globe 1000 pixels wide.

The heights go into the existing per-level buffer (`Nz` floats). The shader takes the
`lconstantz` branch, as for `constant.on`.

## `path`: from geopotential or height fields

`height.path` takes one file per level, in the same order as `path`. For each level *k*,
`setup` loads the file, checks that its grid is the grid of the values, and interpolates it
at the points of the section with the same weights as the values:

- `(1 − a, a)` on the edges (or the nearest vertex with `rough.on`);
- barycentric weights at the two ends of each section.

The interpolation is moved into one function used for both values and heights:

```cpp
// Value at section point c of a field data defined on the grid; valmis if one vertex is missing
auto interp = [&] (const BufferPtr<float> & data, float valmis, const vertical_coords & c) -> float
```

The unit comes from the metadata:

| Field | Conversion to metres |
|---|---|
| `shortName` `z`, or FA name containing `GEOPOTENTIEL` | divide by *g* = 9.80665 |
| `shortName` `gh`, `h`, `orog`, or GRIB units `m` / `gpm` | none |
| anything else | error, unless `height.factor` is given (multiplier to metres, optional) |

The heights go into the per-point buffer (`Nx × Nz` floats). This is today's default branch
of the shader (`z = height[ixz]`), which reads them unchanged. A point whose height is missing
is marked missing, like a missing value.

This mode shows what the uniform and per-level modes cannot. At 500 hPa, the test geopotential
ranges from 4810 to 5930 m. Exaggerated 50 times, the 500 hPa surface rises and falls by
56 km (4 pixels on a globe 1000 pixels wide) between troughs and ridges, and the tropopause shows
in the spacing of the upper levels.

## Exaggeration

For `level.on` and `path`, heights in metres become Earth radii as
`z = exaggeration × h / 6 371 000`.

With `exaggeration` 0 (the default), the factor is computed once in `setup`:
`exaggeration = top × 6 371 000 / hmax`, where `hmax` is the largest height over the
section. With `top` = 0.1:

| Top level | hmax | Automatic exaggeration |
|---|---:|---:|
| 100 hPa | 16 km | 40 |
| 3000 m above ground (TKE test) | 3 km | 212 |
| 1 hPa | 48 km | 13 |

The factor must be known before the first frame, for all sections at once: `hmax` is the
maximum over all points of all sections.

## Below the ground (`ground.path`, optional)

Pressure levels below the ground are extrapolated in model output. Over the Himalaya, the
1000 hPa level is "at" a few hundred metres, inside the mountain, and the test geopotential at
1000 hPa goes down to −320 m. Two rules:

- **Without `ground.path`:** negative heights are clamped to 0, so the wall never goes into
  the globe. Levels below the ground remain visible.
- **With `ground.path`** (surface geopotential or orography, same grid): the ground height is
  interpolated at the points of the section. A point is missing at level *k* when its height
  is below the ground. The quads touching it are discarded, as for missing values, and the
  bottom of the wall follows the relief.

`ground.path` only makes sense with `level.on` or `path`. With `uniform` or `constant`, the
heights are not in metres.

# Changes to the code

| File | Change | Size |
|---|---|---|
| `include/glGrib/FieldMetadata.h` | `typeOfLevel`, `level` | +2 lines |
| `src/glGrib/Loader.cc` | read `typeOfLevel` (string) and `level` (double) | +10 |
| `include/glGrib/Options.h`, `OptionsVertical` | `uniform.on = true`; `level.on`, `path`, `exaggeration`, `top`, `ground.path`, `factor` | +20 |
| `src/glGrib/FieldVertical.cc` | `levelHeight`, standard atmosphere, `interp` shared, the four sources, exaggeration, ground mask; lines 391 and 505 removed | +150, −30 |
| `src/glGrib/shaders/src/VERTICAL.vs` | none | 0 |

The setup becomes:

```
load the values of each level (as today)
heights:
  path          -> load each height file, convert to metres, interp at each point   -> Nx x Nz buffer
  level.on      -> levelHeight (meta of each value file)                              -> Nz buffer
  constant.on   -> levels (Earth radii, as today)                                     -> Nz buffer
  otherwise     -> uniform, k x dz (as today)                                         -> no buffer
if path or level.on:
  ground.path   -> interp ground height; mark points below it missing
  clamp negative heights to 0
  exaggeration  -> given, or top x R / hmax
  convert metres to Earth radii
```

The shader uniforms stay the same: `luniformz` for uniform, `lconstantz` for `constant.on`
and `level.on`, and neither for `path`.

# Order of the levels

With `level.on`, every level has a known height. `setup` can sort the files by height, so
that the user may list them in any order (the shader draws quads between consecutive files).
With `path`, the heights vary from point to point, so the files must be given in order. A
check warns if the mean height does not increase from one level to the next.

# Tests

| Test | Command | Checks |
|---|---|---|
| `wirevertical`, `roughvertical` | unchanged | reference images change: uniform walls instead of the bump (V1) |
| `verticallevel` | glob025 `pl_*_t`, `height.level.on` | pressure levels to heights |
| `verticalgeopotential` | same with `height.path pl_*_z`, `exaggeration 50` | per-point heights |
| `verticalground` | same with `ground.path` | levels under the relief hidden |
| `glob025verticaltke` | its `constant.levels` replaced by `level.on` | heights above ground |

The existing tests with `constant.on` keep their images.

# Compatibility

- **Default changes:** walls without a height option become uniform (0.05 Earth radius per
  level) instead of the bump. Someone relying on the bump gets a different, flat-topped wall.
- **Unchanged:** `uniform` and `constant` keep their units (Earth radii). Only the new sources
  are in metres.
- **Unused options:** `vertical.palette`, `vertical.path`, `vertical.scale` (V7) can be
  removed at the same time. The new `height.path` does not clash with `vertical.path`, which
  is unused.

# Not covered

- Terrain under the wall: with `geometry.height.on`, the ground is raised by a normalised
  height (`height_scale`), not in metres. The wall and the relief use different scales until
  the relief is also given in metres.
- Model levels without a height field: their height needs the surface pressure and the
  coefficients of the vertical coordinate (A, B). `height.path` with a geopotential on model
  levels covers the need.
