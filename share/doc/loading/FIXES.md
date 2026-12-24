---
title: "glgrib data loading: fixes"
subtitle: "branch loading-fixes"
date: 2026-12-25
---

# Summary

This branch fixes the problems of `LOADING.pdf` that need no decision: L1, L2, L4, L5, L7, L8,
L11 and L12, the no-decision parts of L3 and L9, and most of L13 (proposals LP1 to LP10, LP11 in
part). It also fixes the shared problems that the loading topic owns: the slot crashes of the
fields (F3) and animation (A2) studies, the missing value of the fields study (F4) and the wrong
"vector components" message (F11).

`tools/check.sh` checks each fix (58 cases, all passing). It uses `tools/probe.cc`, updated to the
new code (walk by position, no `forecastTime`, an `md5` case). `tools/run.out` is left as it was:
it shows master.

| # | Status | How |
|---|----------------|---------------------------------------------|
| L1 | fixed | `Loader::load` checks the slot and the number of files; each field keeps its own last slot in `scene.interpolation`; `mpiview.path` read as one reference |
| L2 | fixed | LFI errors come back as codes; missing article and FA file without article reported; files and handles closed on every path |
| L3 | loop fixed | selectors left as decision (LP12); review, review batch, batch diff and diff windows walk the file by position and stop at its end |
| L4 | fixed | dates from `dataDate`/`dataTime` and `validityDate`/`validityTime` |
| L5 | fixed | missing value chosen above the range, once the range is known |
| L6 | decision | LP13 |
| L7 | fixed | no decoding for metadata; range computed while converting; larger cache; indexed containers shared with review and diff |
| L8 | fixed | values compared by the native type of the key, whole value required, ecCodes codes checked |
| L9 | partly fixed | difference of vectors left as decision (LP14); `missing` passed to all field types; u and v grids compared; `diff.on` rejected for vectors; messages |
| L10 | decision | LP14 |
| L11 | fixed | `Grok` reports a missing file and finds GRIB after a header; `%` split only where it makes sense, written once |
| L12 | fixed | `$HOME` first, then `getpwuid` with a null check |
| L13 | partly fixed | dead code removed, `FieldMetadata` initialised, `getName` not cached, `MD5::asString` reentrant; the `load` API and the invalidation of caches are left |

# Fixes

## L1: slots and number of files

`Loader::load (paths, slot, ...)` now checks its arguments before reading `paths`:

- a negative (or NaN) slot: "Slot -1 is negative";
- too few files: it needs `mult × (int (slot) + 1)` files, or one slot more for a diff or a
  fraction: "Slot 0.5 needs 2 files, 1 given", "Slot 1 with diff.on needs 3 files, 2 given".
  For vector fields (`mult` = 2) this also catches 1 or 3 paths.

The errors are `std::runtime_error`: `Field::create` prints "Cannot load field" and skips the field
(or stops with `fatal.on`). Callers:

- `Scene::updateInterpolation` clamps the slot of each field to its own `getSlotMax () − 1`: a
  static field next to an animated one keeps its only slot (A2).
- `WindowSet` stops one slot earlier for a field in diff mode.
- `setupMpiView` loads `mpiview.path` as a single reference, whatever the slot.
- `getUserPref` reads `path[2 × slot]` (u) for vector, stream and particle fields, not v of the
  previous slot.
- `FieldContour` takes its geometry from `path[int (slot)]`, not `path[0]`.

## L2: FA errors and leaks

- `containerFA::open` passes `LLERFA = .FALSE.`: LFI returns its errors in `IREP` instead of
  aborting. A failed `lfiouv` leaves no unit to close.
- `getHandleByExt` rejects an empty article ("An article is needed to read the FA file F :
  F%ARTICLE") and an article whose `lfinfo` length is 0 ("File F does not contain A"). It closes the
  unit before every throw. The dead `IREP` test after `close` is gone.
- `~containerFA` closes the unit; `Container::clear` deletes the containers.
- `searchHandleByExt` closes the file and frees the tested handle before "Malformed GRIB
  selector"; `handleFromFile` releases the container when `getHandleByExt` throws; `Shell::do_list`
  holds its container in a `unique_ptr`.

20 failed loads of each kind now leave the number of open descriptors at 6 (it went from 6 to 26).

## L3: walking a file by position

`Container` gets `size ()` and `getExt (rank)`; `getNextExt` and `getPrevExt` are removed.
`WindowReviewSet` and `WindowDiffSet` keep the rank of the message shown; `Batch` loops over the
ranks. The walk ends after the last message: the batch review of `joachim_surf.grib` writes 25
images (it looped until `timeout`), that of `wgust_ens.grib` 153, and the batch diff of
`joachim_surf.grib` with itself 25.

The selectors are unchanged: a message whose extension repeats an earlier one is still shown as the
first one. Naming each message uniquely is LP12.

## L4: validity date

The loader reads `base` from `dataDate` and `dataTime` (plus `second` when defined) and `term` from
`validityDate` and `validityTime`, which ecCodes computes for GRIB1 and GRIB2, every time unit and
statistical processing. The switch on `indicatorOfUnitOfTimeRange` and the members
`indicatorOfUnitOfTimeRange`, `forecastTime`, `forecastTerm` of `FieldMetadata` (used nowhere else)
are removed. When ecCodes cannot compute the validity (GRIB1 with time unit 254), `term` is the base
instead of an exception.

| Field | master | branch |
|---|---|---|
| `t850.grb` (GRIB1, 24 h) | 2010-03-15 03:00 | 2010-03-05 12:00 |
| `ATMONEBUL.BASSE.grb` (54–60 h) | 2019-01-03 06:00 | 2019-01-03 12:00 |
| GRIB1, unit 13 (15 min), 24 steps | 2010-03-04 12:00 + 24 s | 2010-03-04 18:00 |

No test image shows the date of such a field: no reference image changes.

![Date of a GRIB1 field: master (left), branch (right).](fig/fix_date_grib1.png)

![Date of an accumulated GRIB2 field: master (left), branch (right).](fig/fix_date_accum.png)

## L5: missing value of diff and interpolation

`load` computes the values and the range of the valid points first, makes the range symmetric for
a diff, then picks `valmax + 1 + (valmax − valmin)` as the missing value (with a fallback when this
rounds to `valmax`), and writes it at the missing points. With no valid point the range is 0..0.
The same 0..0 range replaces `FLT_MAX..−FLT_MAX` for a single field whose points are all missing
with `missing.on`.

| Probe | master | branch |
|---|---|---|
| diff of `01.grb` and itself | 803757 points missing | 138078 (the missing points) |
| diff A − B, B = A + 2 east of 2°E | 470097 | 138078 |
| diff `01.grb` − `36.grb` | valmis 1.37, inside −49.9..49.9 | valmis outside the range |

![Diff A − B: master (left) drops the zero differences, branch (right).](fig/fix_diff_zero.png)

## L7: cost of loading

- A metadata-only load (`load (nullptr, ...)`, used by `getUserPref`) no longer reads `minimum` and
  `maximum`: 0.1 ms with a cached handle instead of 50 to 190 ms on a 4.3-million-point field.
- The range is computed in the loop that converts the values to `float`, with OpenMP. The values
  are still decoded as `double`: `codes_get_float_array` fails on IEEE packing ("Cannot unpack key
  'codedValues' as float", seen on the probe's test files), so the `float` path of LP6 is not used.
- `Scene::setup` sizes the handle cache with two handles per vector, stream or particle field, × 4
  with `scene.interpolation`, and at least 4: a vector field reads u and v once each (4 and 2 reads
  before), a field set by the shell once (3 before).
- `handleFromFile` uses the shared container (`Container::create (file, true)`): the review and
  diff modes, which build the index, read each message at its offset. `getHandleByExt` stops at the
  first index entry that matches (it read every match and leaked all but the last).

A selector typed by the user still searches the file from its first message: the index keys do not
match arbitrary selectors (part of LP12).

## L8: GRIB selectors

`matchKey` compares a selector value by the native type of the key (`codes_get_native_type`):

- a value in double quotes, or any value for a string key, as a string, with a buffer sized by
  `codes_get_length`: `stepRange=24` matches only the step 24, not `18-24`;
- for a double key, a number read with `std::stod`; otherwise an integer read with `std::stol`; the
  whole value must be read: `level=24abc`, `level=0.5`, `level=` are "Malformed GRIB selector";
- a failing ecCodes call is a mismatch.

## L9: checks in the callers (no-decision part)

- `FieldContour`, `FieldVector`, `FieldStream` and `FieldParticle` pass `missing` to the loader.
- `Loader::loadVectorGeometry` loads the grids of u and v of the slot and throws "Components u and
  v have different grids" when they differ; vector, stream and particle fields use it (it also
  fixes `path[int (2 × slot)]`, which picked v for a fractional slot).
- Vector, stream and particle fields reject `diff.on`: "diff.on is not supported by vector fields"
  (until LP14 is decided).
- Two grids in `load`: "The two fields of the diff have different grids" or "Slots 0 and 1 have
  different grids".

## L11: file type

- `splitFieldRef` splits a reference at its last `%`, except when the whole reference is a file and
  the part before `%` is not (`50%/t850.grb`). `Grok` and `Loader` use it.
- `Grok` returns the new value `MISSING` for a file that cannot be opened; `glgrib FILE` then prints
  "Cannot open FILE" and exits with status 1 (it started the review mode).
- `Grok` looks for `GRIB` followed by an edition number (1 to 3) in the first 4 kB: a GRIB file
  with a WMO header is shown, a shell script that contains the word GRIB is still a script.

## L12: Resolve

`Resolve` takes the home directory from `$HOME`, then from `getpwuid` if `$HOME` is empty, and
skips `~/.glGribrc` when neither exists.

## L13: code (part)

- Removed: the `if (false)` block of `load`, the null tests of handles, `Geometry::md5string`, the
  `IREP` test after `close`, `getNextExt`/`getPrevExt`.
- `FieldMetadata::valmis`, `valmin`, `valmax` are initialised; `getName` computes the name at each
  call (no `mutable` cache carried by copies).
- `MD5::asString` keeps the digest: a second call returns the same string (`update` after it
  throws).
- `load` checks the return codes of `missingValue`, `values` and the arrays.

Left: the request structure for the nine arguments of `load` (an API change with no effect on
behaviour, best done with LP12 to LP14), and the detection of files changed on disk by the caches.

# Checks

`share/doc/loading/tools/check.sh` (run from the top of the tree after the build): 58 checks, 0
failures.

| Problem | Checks |
|---|---|
| L1 | 7 error messages (slots, diff, vectors with 1 or 3 files), interpolation of fields with 2 and 1 slots (4 frames), mpiview at slot 1 |
| L2 | missing article, FA file without article, a good article after a missing one, descriptors after 20 failed loads of 5 kinds |
| L3 | batch review of `joachim_surf.grib` (25 images) and `wgust_ens.grib` (153), batch diff (25) |
| L4 | validity of 5 fields, GRIB1 unit 13, GRIB1 unit 254 without exception |
| L5 | points missing in 4 diffs and interpolations; missing value outside the range |
| L7 | reads of u, v and of a field set by the shell; metadata load time; bytes read by a review |
| L8 | 3 malformed values, string compare of `stepRange`, integer `level` |
| L9 | 3 messages, `diff.on` for vectors, `missing.on` changes contour and vector images |
| L11 | header, missing file (and exit status), `50%/`, shell script |
| L12 | `$HOME/.glGribrc` |
| L13 | MD5 digest read twice |

# Render comparison

The 207 tests were rendered with the branch and compared with master
(`merge-render/options-fixes`). No test failed. 18 tests differ by at least one pixel, all in the
known run-to-run noise: `citylight`, `mpihalo`, `palette_values`, `palette_values_grad`,
`particle_stream`, `ptypefixed`, `ssmigeopoint*` (3), `stream_*` (3), `streammotion`, and
`isofill_level`, `joachim`, `precipeurope`, `precipfixed`, `verticaltkelevel` by 1 to 10 pixels (0
to 2 with a 3 % fuzz). No difference comes from the fixes: no test uses review or batch diff, a GRIB1
field with its date, a diff of equal fields or a vector field with `missing.on`.

# Reference images

None updated.

# What is left

- **Decisions:** LP12 (unique selectors: the review still shows repeated messages as the first
  one), LP13 (`shortName`, preferences of GRIB1 fields), LP14 (`diff.on` with preferences, the
  difference of vector fields).
- **L7:** `codes_get_float_array` is not used (see above); user selectors still search the file
  linearly; `scene.interpolation` rebuilds the fields at each frame (fixed by the animation topic,
  A4).
- **L13:** the request structure for `load`, cache invalidation.
- **Seen while testing, not a loading problem:** on master, `--colorbar.on` with a field that
  cannot be loaded crashes in `Palette::set` (the palette branch does not crash).
