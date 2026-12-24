---
title: "glgrib fields: features common to all field types"
subtitle: "master (18049ab8)"
date: 2026-12-24
---

# Summary

Every field of glgrib is an object of a class derived from `glGrib::Field`
(`include/glGrib/Field.h`, 276 lines; `src/glGrib/Field.cc`, 496 lines). The base class holds the
options, the metadata, the values kept in memory, the palette, the high/low labels and the domain
frame. `FieldPacked<N>` adds packing of values on N bits, the relief (`geometry.height`) and the
scalar mask. `Field::create` reads the user preferences of `glGrib.db`, chooses the class from
`--field[i].type` and calls its `setup`. The loading of the values, with slots, interpolation,
differences and missing values, is done by `Loader::load`.

The shared part is small, and each type uses it in its own way. Seven options look common to all
types but work for some of them only, without any warning. The slot index is never checked: six
ordinary mistakes crash glgrib. The high/low labels treat missing points and flat areas as
extrema, and can take minutes on a large grid. The user preferences store and restore every
option of a field, its type included: on master, a mean sea level pressure field asked for as a
raster is drawn as contours. Part 1 documents the code. Part 2 lists the problems, each
reproduced by `tools/run.sh` on master (output in `tools/run.out`). Part 3 proposes fixes. The
per-type problems studied before (`share/doc/{scalar,vector,contour,isofill,stream,particles,vertical}`)
are not repeated.

| # | Problem | Severity | Effort | Decision |
|---|------------------------------------|------|------|------|
| F1 | `--field[i].missing` ignored by CONTOUR, VECTOR, STREAM, PARTICLE | medium | small | no |
| F2 | `diff`, `hilo`, `geometry.height`, `mpiview`, `geometry.frame` work for some types only; ignored silently by the others | medium | medium | yes |
| F3 | Slot index never checked: a slot beyond the paths, an odd number of vector paths, `diff` on the last slot, interpolation of fields with different path counts all crash glgrib (segmentation fault) | high | small | no |
| F4 | Missing value of diff and interpolation chosen as 0 or 1.1 × max: the difference of two equal fields is entirely missing; the missing value lies inside the colour range | medium | small | no |
| F5 | High/low labels: missing points and flat areas labelled (52,102 labels on missing points, 1,676 on a 4,096-point orography), a radius below the mesh labels every point, minutes of set-up on large grids | high | small | no |
| F6 | High/low labels with `collision.on` change from run to run (OpenMP order) | low | small | no |
| F7 | User preferences: `Ctrl-S` stores every option of the field (type, contour levels, geometry); they are applied back to every field of that parameter; a diff gets the palette of the absolute field | high | small | yes |
| F8 | Values: `goto max` crashes with `no_value_pointer`; `goto max`/`min` and the cursor treat missing values as numbers; the cursor prints 3 significant digits | medium | small | no |
| F9 | VERTICAL ignores `visible.off` and the `H` key; its `getScale` returns 1 | low | small | no |
| F10 | `setPaletteOptions` gives STREAM and PARTICLE the range of the norm of (speed, direction): 180 .. 182.5 instead of 0 .. 29.9 | low | small | no |
| F11 | Code: `fatal` catches `std::runtime_error` only; ISOFILL derives from `FieldPacked<8>` and uses none of it; CONTOUR re-implements the relief; wrong error message; interpolation rebuilds every field at every frame | low | small | no |
| F12 | `diff` is first path minus second (earlier minus later), and nothing on the screen says the field is a difference | low | small | yes |

# Part 1: how fields work

## 1.1 Classes

| Class | Base | Values kept (`values`) | Metadata (`meta`) | Packing |
|---|---|---|---|---|
| `FieldScalar<N>` | `FieldPacked<N>` | 1 buffer | 1 | N = `scalar.pack.bits` (8, 16, 32; default 16) |
| `FieldVector` | `FieldPacked<8>` | norm, direction | 2 | 8 bits (norm, direction, relief) |
| `FieldContour` | `Field` | 1 | 1 | none (lines in floats) |
| `FieldIsoFill` | `FieldPacked<8>` | 1 | 1 | none (inherits `FieldPacked` without using it) |
| `FieldStream` | `Field` | norm, direction | 2 | none |
| `FieldParticle` | `Field` | norm, direction | 2 | none |
| `FieldVertical` | `Field` | none | 1 | 16 bits, own code (`packLevels`) |

`Field` holds, all private with the subclasses as friends: `opts` (`OptionsField`, `mutable`),
`meta` (`FieldMetadata`: min, max, missing value, `CLNOMA`, GRIB2 keys, dates), `values`
(`BufferPtr<float>`), `palette`, `hilo` (`String3D`), `frame` and `frameNumber`. The constructor is
private; a `Privatizer` token makes `Field::create` the only way to build a field.

Virtual methods: `getKind`, `useColorBar` (true for all), `clone`, `getSlotMax`, `setup`,
`getValue`, `getMinValue`/`getMaxValue`, `getNormedMinValue`/`getNormedMaxValue` (one value
for one field, the Euclidean norm of the components otherwise; VECTOR overrides them, STREAM and
PARTICLE do not), `getNearestPoint`, `update`, and `render` from `Object3D`.

## 1.2 Life of a field

1. **Create.** `Scene::setFieldOptions` calls `Field::create (opts, &ld)`. An empty `path` gives
   no field. With `user_pref.on` (the default), `getUserPref` loads the metadata of the slot and
   looks up `CLNOMA2OPTIONS`, then `GRIB2OPTIONS` (discipline, category, number) in `glGrib.db`.
   The stored options are parsed with `parseUnseen`: every option not given on the command line or
   by the shell is replaced, the type included.
2. **Choose the class** from the upper-cased `type`, and for SCALAR from `scalar.pack.bits`.
3. **Setup** (per type): `Loader::load` with the slot, `diff` and `missing`; the palette from
   `getNormedMinValue`/`getNormedMaxValue`; the geometry from `path[slot]` (`path[0]` for CONTOUR
   and VERTICAL, `path[2 slot]` for the vector types); `setupHilo` if `hilo.on`; packing;
   `loadHeight`; `createMask`; `setupMpiView`; finally the values are pushed into `values`, or a null
   buffer with `no_value_pointer.on`.
4. **Errors.** A `std::runtime_error` thrown in steps 1-3 is caught: "Cannot load field : ..." is
   printed on stdout and the field is skipped, or the exception is re-thrown with `fatal.on`.
5. **Render** each frame, sorted by `getScale`, skipped when `visible.on` is false. SCALAR and
   VECTOR draw the domain frame; SCALAR and CONTOUR draw the high/low labels.
6. **Change.** The shell rebuilds the whole field (`setFieldOptions`) except for palette options
   (`setFieldPaletteOptions`). Keys change the scale (`G`, `Ctrl-G`: `setScale`), hide the field
   (`H`), and save the options (`Ctrl-S`: `saveOptions`). Interpolation and the slot keys of
   `WindowSet` rebuild the field with another slot.
7. **Clear.** The field is deleted by the scene; `clone` copies it for a new window.

## 1.3 Loading: slots, interpolation, differences, missing values

`Loader::load (ptr, path, geometry, slot, meta, mult, base, diff, missing)` reads
`path[mult × islot + base]`, with `islot = int (slot)`, `mult = 2` and `base = 0, 1` for the
u and v components.

| Case | Values | Range | Missing value |
|---|---|---|---|
| integer slot, no diff | message `path[mult islot + base]` | GRIB `minimum`, `maximum` | GRIB `missingValue` (9999 by default) |
| fractional slot | `(1 − b) f[islot] + b f[islot+1]`, `b = slot − islot` | of the result | 0, or 1.1 × max if a value is 0 |
| `diff.on` | `f[islot] − f[islot+1]` | symmetric, ±max \|v\| | same as interpolation |
| `missing.on` | values equal to the GRIB missing value or within `epsilon` of `missing.value` become `missing.value` | of the other points | `missing.value` |

A point is missing in the result when it is missing in one of the two inputs. The date of an
interpolated field is interpolated too.

`getSlotMax` returns the number of paths (SCALAR, CONTOUR, ISOFILL), half of it (VECTOR, STREAM,
PARTICLE) or 1 (VERTICAL, whose paths are levels). It is used to clamp the slot of the `WindowSet`
keys and of `scene.interpolation`, never to check `--field[i].slot`.

## 1.4 Packing

`FieldPacked<N>::pack` stores 0 for a missing value, and `1 + round (nmax (v − min)/(max − min))`
otherwise, with `nmax = 2^N − 2`; a constant field gets the middle level. `unpack` is the inverse.
The shaders read the levels as normalised integers. Error measured on the 1,924,228 points of the
t1198 orography (−450 .. 6,861 m), `tools/probe.cc`:

| Bits | Levels used | Maximum error | Of the range |
|---|---|---|---|
| 8 | 241 | 14.4 m | 0.197 % |
| 16 | 41,561 | 0.056 m | 0.00077 % |
| 32 | 1,155,975 | 0.00024 m | 0.0000033 % |

16 bits, the default for SCALAR since PR #24, is enough for display. VECTOR still packs norm,
direction and relief on 8 bits (reported as V11 of the vector study). The relief read from
another field (`geometry.height.path`) is packed with the bits of the field: 8 bits for VECTOR,
that is 29 m steps on this orography. The known mismatch of `scalar.widen.merge` (packing range
different from the unpacking range) is fixed in a pending PR.

## 1.5 Shared options and the types that support them

Matrix of the options of `OptionsField` outside the per-type blocks. "yes": verified by a render
or a probe; "code": from the code only; "no": ignored silently (verified when marked "no\*").

| Option | SCALAR | VECTOR | CONTOUR | ISOFILL | STREAM | PARTICLE | VERTICAL |
|---|---|---|---|---|---|---|---|
| `visible.on`, `H` key | yes | yes | yes | yes | yes | yes | no\* |
| `scale` | yes | yes | yes, labels not rescaled by keys | yes | yes | yes | yes (`getScale` = 1) |
| `path`, `slot` | yes | yes (u, v pairs) | yes (geometry of `path[0]`) | yes | yes | yes | levels; slot ignored |
| `diff.on` | yes | no\* | yes | yes | no | no | no |
| `missing.*` | yes | no\* | no\* | yes | no\* | no | own value |
| `hilo.*` | yes | no\* | yes | no\* | no\* | no\* | no |
| `geometry.height.*` | yes | yes (8 bits) | yes (own code) | no\* | no\* | no | own meaning (relief of the section) |
| `geometry.frame.*` | yes | yes | no\* | no\* | no\* | no | no |
| `mpiview.*` | yes | no (code) | no\* | no\* | no | no | no |
| `no_value_pointer.on` | yes | yes | yes | yes | yes | yes | nothing kept anyway |
| `user_pref.on` | yes | yes | yes | yes | yes | yes | yes |
| `fatal.on` | yes | yes | yes | yes | yes | yes | yes |
| value under the cursor | value | norm, direction | value | value | norm, direction | norm, direction | none |

![Highs and lows (`hilo.on`) asked for every type: drawn by SCALAR and CONTOUR only. PARTICLE is
black in its first frame.](fig/hilo_types.png)

## 1.6 High and low labels

`setupHilo` visits every grid point (OpenMP). For a point, `hiloCount` explores the neighbours ring
by ring, up to `r = radius / mesh` rings (`hilo.radius`, 10° by default; mesh from
`getLocalMeshSize`). It stops as soon as a neighbour is strictly greater (for a high) or strictly
smaller (for a low). A point that reaches ring `r` is a high or a low; if it is both, it is
labelled "H". Labels are pushed under `omp critical` into a `String3D`, with the font, colour,
collision flag and scale of the options. They have no value and no halo.

## 1.7 Values, cursor and preferences

- `getValue (index)` returns the value of each allocated buffer at a grid point;
  `Window::displayCursorPosition` prints them with `%8.3g` after the latitude, longitude and index.
- The shell command `goto min|max` searches `values[0]` with `std::min_element`/`max_element`.
- `GeoPoints::fieldAt` interpolates the field at observations (O−B, station plots); it checks
  `allocated ()` and the missing value.
- `saveOptions` (key `Ctrl-S`, "Save current palette") writes `opts.asOption (default)` without
  `path`, that is every option that differs from its default, into both tables of `glGrib.db`.

# Part 2: problems

Each problem was reproduced on master with `tools/run.sh`, unless stated "code reading". Images
are written in the scratch directory, one directory per run (`g.sh NAME options`); `pixdiff.py`
counts the pixels that differ between two images.

## F1: `missing` ignored by four types

*Severity medium, effort small. Verified.*

- `FieldContour::setup` calls `Loader::load` without `opts.missing`; so do the u and v loads of
  VECTOR, STREAM and PARTICLE.
- With `--field[0].missing.on --field[0].missing.value 280 --field[0].missing.epsilon 10` on
  temperature, SCALAR and ISOFILL lose the 270-290 K band (70,423 and 71,435 pixels change);
  CONTOUR is unchanged (0 pixels).
- On the wind, `missing.value 0 missing.epsilon 5` leaves STREAM unchanged (0 pixels) and VECTOR
  unchanged within noise (3 pixels, one grey level).
- So a mask given by the user (a `0` sea, a `-999` fill value) works for a raster and not for the
  contours drawn on top of it.

![`missing` on SCALAR and ISOFILL (black: missing), and on CONTOUR with and without the
option.](fig/miss.png)

## F2: options that work for some types only

*Severity medium, effort medium. Verified, except `mpiview` on VECTOR (code reading).*

The matrix of section 1.5 has 25 "no" cells. None prints a warning. The verified ones:

- `diff.on` with paths `U V U V` should give a zero wind; VECTOR shows the wind (0 pixels differ
  from the run without `diff`). STREAM and PARTICLE do not pass `diff` either.
- `hilo.on` is drawn by SCALAR and CONTOUR only (figure of section 1.5). ISOFILL has the same data
  as SCALAR; VECTOR, STREAM and PARTICLE have a norm.
- `geometry.height` with the t1198 orography: SCALAR changes (95,331 pixels); ISOFILL and STREAM
  do not (0 pixels).
- `mpiview` on ISOFILL and CONTOUR: 0 pixels differ.
- `geometry.frame` is drawn by SCALAR and VECTOR only; the frame code is in the base class.

![`geometry.height` (scale 0.1): relief for SCALAR, none for ISOFILL and STREAM (the coast lines
show the flat sphere).](fig/height.png)

![`geometry.frame.on`, width 5, on a Lambert grid: drawn by SCALAR and VECTOR only.](fig/frame.png)

## F3: slots out of range crash glgrib

*Severity high, effort small. Verified.*

`Loader::load` and the `setup` functions index `path` with `operator []`, without any check. Each
of these runs ends with a segmentation fault (status 139):

| Run | Paths read |
|---|---|
| `--field[0].slot 1` with one path | `path[1]` |
| `--field[0].slot 0.5` with one path | `path[1]` (interpolation) |
| `--field[0].slot -1` | `path[-1]` |
| VECTOR with 3 paths, slot 0.5 | `path[3]` |
| VECTOR with 1 path | `path[1]` (v) |
| `diff.on`, 2 paths, slot 1 | `path[2]` |
| `scene.interpolation.on`, field 0 with 2 paths, field 1 with 1 path | `path[1]` of field 1 |

- `Scene::updateInterpolation` takes the largest `getSlotMax` of all fields and gives the same
  slot to every field.
- `WindowSet` clamps the slot to `getSlotMax () − 1`, but `diff` reads one path further (code
  reading).
- `getUserPref` loads the metadata of `path[slot]` with `mult = 1`: for a vector at slot 1 it reads
  the v component of slot 0 (code reading).
- The out-of-range read is not a `std::runtime_error`, so `fatal.off` does not save the session.

## F4: missing value of differences and interpolation

*Severity medium, effort small. Verified.*

`Loader::load` starts from `valmis = 0` and changes it to `valmax × 1.1` when a valid result is
exactly 0. Probe results on `interp/01.grb` and `36.grb` (803,757 points, 138,078 missing):

| Load | Range | Missing value | Points equal to it |
|---|---|---|---|
| slot 0 | 255.6 .. 304.4 | 9999 | 138,078 |
| diff 01 − 36 | −49.9 .. 49.9 | 1.36651 | 138,078 |
| slot 0.5 | 263.9 .. 317.6 | 0 | 138,078 |
| diff 01 − 01 | 0 .. 0 | 0 | **803,757** |

- The difference of two equal fields is entirely missing: glgrib draws nothing, with a colour bar
  of −1 .. 1 (figure of F12). Two runs that agree on a field look as if the field were absent.
  The same happens to any result whose maximum is 0 and that contains zeros (an interpolated
  field with only zeros and negative values, such as CIN).
- For a diff, `1.1 × valmax` is computed before the range is made symmetric: 1.36651 lies inside
  −49.9 .. 49.9. A real difference equal to it would be dropped.
- With `missing.on` and every point missing, the range is `FLT_MAX .. −FLT_MAX`.
- The error message for two slots on different grids is "Vector components have different
  geometries", also for scalar fields.

## F5: high and low labels

*Severity high, effort small. Verified with `tools/probe.cc` and renders.*

- **Missing points.** `setupHilo` receives the values with their missing value. With 9999 (the
  GRIB default, or `missing.value 9999`), every missing point is a maximum. Temperature on t224 with
  the values above 280 K made missing: 52,104 "H", 52,102 of them on missing points, and 12-20 s of
  set-up instead of 0.4 s.
- **Flat areas.** The comparisons are strict: a neighbour equal to the centre does not stop the
  search. Every point of a plateau wider than the radius is labelled. On the t49 orography (4,096
  points, flat sea): 1,676 H and 784 L at radius 10°. On the t1198 low cloud cover (1,924,228
  points, large areas at 0 and 1): 548,318 H and 216,558 L at radius 1°, 459,294 H and 293,425 L
  at radius 2°.
- **Radius below the mesh.** `r = int (radius / mesh)` can be 0; `hiloCount` then returns 0 and
  every point is "H": 4,096 H at radius 1° on t49 (mesh 2.8°).
- **Cost.** On a smooth field of 1.9 M points, 1.2 s. On the cloud cover the plateaus make each
  search go to the full radius: 12.7 s at 1°, 115 s at 2°, more than 300 s at the default 10° (the
  render was stopped after 5 minutes; without `hilo`, 0.95 s).

![Highs and lows on missing points, on a flat sea, and with a radius below the
mesh.](fig/hilo_err.png)

## F6: high/low labels with collision are not reproducible

*Severity low, effort small. Verified.*

Labels are pushed under `omp critical`, in the order the threads arrive. Collision handling hides
the later of two overlapping labels. Three runs with `hilo.radius 2.5 hilo.collision.on` differ by
572 and 637 pixels; without collision, two runs are identical. The MPI view had the same kind of
problem (fixed in PR #14).

## F7: user preferences store and restore every option

*Severity high, effort small. Verified.*

- `Ctrl-S` is labelled "Save current palette", but `saveOptions` writes every option that differs
  from its default: type, contour levels and labels, `geometry.triangle_strip`... `diff.on`,
  `slot`, `hilo` and `mpiview.path` would be stored too (code reading).
- The installed `glGrib.db` already holds such entries: `MSLPRESSURE` (FA) and GRIB2 0/3/1 store
  `--type CONTOUR` with levels and labels; GRIB2 192/128/235 stores `--geometry.triangle_strip.on`;
  `CLNOMA = diff` stores `cold_hot` with `min 0 max 0`.
- `getUserPref` runs before the class is chosen, and `parseUnseen` replaces every option not given
  by the user. So `--field[0].path .../lfpw_0_3_1_sfc_0_prmsl+0000.grib2`, with the default type
  SCALAR, is drawn as black contours with white labels.
- A difference looks up the preferences of the parameter, not of a difference: `diff.on` on two
  temperatures gets `cold_hot_temp` 253 .. 313 K, and the field (−50 .. 50 K) is uniformly blue.
  The tests `scalar_diff` and `contour_diff` escape it only by giving a palette or `user_pref.off`.
- OPTIONS.md O5 dealt with the preferences that came back after a shell `set` (fixed in PR #38);
  this problem is what is stored and what is applied.

![Preferences on (default) and off: mean sea level pressure becomes a contour field; a temperature
difference gets an absolute temperature palette.](fig/pref.png)

## F8: values, `goto` and the cursor

*Severity medium, effort small. Verified, except the cursor (code reading and `printf`).*

- With `no_value_pointer.on`, SCALAR and the other types push a null buffer; `goto max` checks
  only `values.size () == 1` and dereferences it: segmentation fault.
- `goto max` on the SST goes to 83.6° N, 330° E: a missing point of value 9999.
- The cursor prints a missing point as `9999` (or `1e+20`), like a value.
- `%8.3g` keeps 3 significant digits: 285.37 K prints `285`, 101,325 Pa prints `1.01e+05`.

## F9: VERTICAL ignores `visible`

*Severity low, effort small. Verified.*

`FieldVertical` overrides `getVisibleRef` with a private `_visible = true`. `visible.off` gives the
same image (0 pixels differ), and the `H` and `Ctrl-F1..F10` keys cannot hide a section.
`getScale` returns 1 while `render` uses `opts.scale`, so the drawing order ignores the scale.

## F10: palette range after a shell change, STREAM and PARTICLE

*Severity low, effort small. Verified with the probe; no visible effect today.*

At setup, STREAM and PARTICLE build their palette on 0 .. max speed. `setPaletteOptions`, called by
`set --field[i].palette...`, uses `getNormedMinValue`/`getNormedMaxValue`, which STREAM and
PARTICLE do not override: the norm of (speed, direction) gives 180 .. 182.466 instead of
0 .. 29.896 on t224. The streamline shader normalises with `valmin`/`valmax` of the metadata, so
the lines keep their colours; anything that reads `Palette::getMin`/`getMax` (the colour bar
labels) gets the wrong range.

## F11: code

*Severity low. Code reading, except the first item (verified).*

- `Field::create` catches `std::runtime_error` only. With `fatal.on`, a missing file aborts with
  "terminate called after throwing an instance of 'std::runtime_error'" (status 134). Other
  exceptions (`std::out_of_range`, `std::bad_alloc`) are not caught, whatever `fatal`.
- `FieldIsoFill` derives from `FieldPacked<8>` but packs nothing, has no relief and no mask.
- `FieldContour` re-implements the relief, with its own normalisation; a constant height divides
  by zero.
- `Field.h` lists 13 friend classes; every subclass reaches into `opts`, `meta` and `values`.
- `toggleWireframe` in the base class changes `scalar.wireframe` and `scalar.points`, also used by
  ISOFILL.
- `Scene::updateInterpolation` rebuilds every field at every frame, also after the last slot and
  for VERTICAL whose slot is ignored, and each rebuild opens `glGrib.db` for the preferences.
- `setScale` (keys `G`, `Ctrl-G`) rescales the high/low labels but not the contour labels.

## F12: sign and labelling of differences

*Severity low. Verified.*

`diff.on` shows `path[slot] − path[slot+1]`. With the usual order of paths (earlier, later), it is
the earlier minus the later field: the temperature rise between 01 and 36 h shows in blue. Neither
the title nor the colour bar says the field is a difference.

![Differences: SCALAR and CONTOUR (01 − 36), SCALAR of a file minus itself (nothing drawn), VECTOR
(`diff` ignored).](fig/diff.png)

# Part 3: proposals

## Fixes that need no decision

### FP1: check the slot (F3)

- In `Field::create`, before `setup`: with `m = 2` for the vector types and 1 otherwise, require
  `path.size ()` to be a multiple of `m`, `0 <= slot`, and `m (int (slot) + 1) <= path.size ()`,
  plus one more slot when `slot` is fractional or `diff.on`. Throw a `std::runtime_error` that
  names the field: it becomes "Cannot load field : ..." or a fatal error.
- In `Scene::updateInterpolation` and `WindowSet`, clamp the slot of each field to its own
  `getSlotMax () − 1`, minus 1 with `diff`.
- In `getUserPref`, load the metadata of `path[m int (slot)]`.

No test image changes.

### FP2: `missing` for every type (F1)

Pass `opts.missing` to the `Loader::load` calls of CONTOUR, VECTOR, STREAM and PARTICLE (one
argument each). No test uses `missing` with these types.

### FP3: missing value of a computed field (F4)

After the loop of `Loader::load`, choose a missing value outside the final range: keep `meta1.valmis`
if it is outside, otherwise `max (|valmin|, |valmax|) × 2 + 1`. Apply it after the range is made
symmetric for `diff`. A difference of equal fields then shows a zero field. With `missing.on` and
no valid point, throw "all values are missing". Fix the error message ("Slots ... have different
geometries"). The `scalar_diff`, `contour_diff` and `interpolation` images should not change,
since no valid value equals the old missing value; this has to be checked.

### FP4: correct high/low labels (F5)

- Skip a centre that is missing, and ignore missing neighbours.
- Use `>=` and `<=` against the neighbours, and break ties by index: on a plateau, only the point of
  smallest index reaches the radius. This removes the flat-area labels and the cost blow-up.
- `r = max (1, int (radius / mesh))`.

The `hilo` test image may change where its field has equal neighbours; to be checked.

### FP5: reproducible labels (F6)

Collect the labels in a per-point array (or per-thread vectors) and keep them in grid order before
`hilo.setup`. Same cost; same image at each run.

### FP6: values, `goto` and cursor (F8)

- In `do_goto`, return if `values[0]` is not allocated, and skip missing points in the search.
- In `getPointerString`, print `missing` for a missing value, and use `%.6g`.
- `getValue` could return the missing state with the value (`std::pair`), or the field could
  expose `isMissing (index)`.

### FP7: VERTICAL visibility and scale (F9)

Remove the `_visible` override; return `opts.scale` from `getScale`. No test image changes.

### FP8: one palette range per type (F10)

Add a virtual `getPaletteRange ()`, used by `setup` and by `setPaletteOptions`: (min, max) of the
value for SCALAR, CONTOUR, ISOFILL, VERTICAL; (min, max) of the norm for VECTOR; (0, max speed) for
STREAM and PARTICLE.

### FP9: code (F11)

- Catch `std::exception` in `Field::create`; with `fatal.on`, print the message and exit with
  status 1 instead of aborting.
- Make `FieldIsoFill` derive from `Field`.
- Move the relief of CONTOUR to the shared normalisation, and protect a constant height.
- In `updateInterpolation`, rebuild a field only when its slot changes.
- Rescale the contour labels in `setScale` (make `setScale` virtual).

## Decisions for the maintainer

### FP10: which shared options every type supports (F2)

**Question.** For each "no" of the matrix of section 1.5: implement it, or reject the option with
a message?

| Option | Cost to implement | Recommendation |
|---|---|---|
| `geometry.frame` | small: the code is in `Field`; call `renderFrame` from each `render` | implement for all |
| `hilo` | small for ISOFILL (same data); VECTOR, STREAM, PARTICLE on the norm | implement for ISOFILL and the vector types |
| `diff` for vector types | small: difference of u and of v, then norm and direction | implement |
| `geometry.height` | medium for ISOFILL, STREAM, PARTICLE (shader changes) | warn for now |
| `mpiview` | medium; useful for raster only | warn |

Warning: a list of (option, types) in `Field::create`; a warning, not an error, so that a set of
options can be applied to several types. No test image changes: no test combines these options
with these types.

### FP11: what the preferences store and apply (F7)

**Question.** What should `Ctrl-S` save and `user_pref` restore?

- (a) The palette only, as the key's name says: `saveOptions` writes `--palette.*`; `getUserPref`
  keeps only `--palette.*` (and old entries are filtered on reading).
- (b) Everything, as today, but never the type, `path`, `slot`, `diff`, `geometry` and `mpiview`.
- (c) Keep as is and clean the database.

In all cases: do not apply the preferences of the parameter to a `diff` (or keep a separate key),
and remove the `--type`, `--geometry` and `CLNOMA = diff` entries of the installed `glGrib.db`.
**Recommendation:** (a), plus the `diff` rule and the cleaning. No test relies on the stored
contour of the pressure: 16 tests use `user_pref.off`, and the prmsl tests give their type. Test
images using contour preferences (`--contour.*` from the database) would change; none was found.

### FP12: sign and title of a difference (F12)

**Question.** Keep `path[slot] − path[slot+1]`, or show later minus earlier?

- Keeping it changes nothing; document it in the help of `diff.on`.
- Reversing it flips the colours of `scalar_diff` and `contour_diff` (2 reference images).

**Recommendation:** keep the sign, document it, and add "difference" to the title when
`scene.title` shows the field name.

## Suggested order

1. FP1 (crashes) and FP6 (crash of `goto`), both small.
2. FP4 and FP5 (high/low labels), small, one test image.
3. FP3 (missing value of computed fields), FP2 (`missing` everywhere).
4. FP11 after the decision: the default behaviour is wrong for every user of `glGrib.db`.
5. FP7, FP8, FP9 (code).
6. FP10 and FP12 after the decisions.
