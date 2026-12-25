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

It then implements the decisions taken by the maintainer on 2026-12-25 for this branch: LP12
(unique selectors), LP13 (a) (`shortName`) and LP14/FP10 (the rejection of `diff.on` by vector
fields removed); see "Decisions LP12, LP13 (a), LP14".

`tools/check.sh` checks each fix (88 cases, all passing). It uses `tools/probe.cc`, updated to the
new code (walk by position, no `forecastTime`, an `md5` case, the range of the field). `tools/run.out` is left as it was:
it shows master.

| # | Status | How |
|---|----------------|---------------------------------------------|
| L1 | fixed | `Loader::load` checks the slot and the number of files; each field keeps its own last slot in `scene.interpolation`; `mpiview.path` read as one reference |
| L2 | fixed | LFI errors come back as codes; missing article and FA file without article reported; files and handles closed on every path |
| L3 | fixed | review, review batch, batch diff and diff windows walk the file by position and stop at its end; unique selectors (decision LP12) |
| L4 | fixed | dates from `dataDate`/`dataTime` and `validityDate`/`validityTime` |
| L5 | fixed | missing value chosen above the range, once the range is known |
| L6 | fixed in part | GRIB fields named by `shortName` (decision LP13 (a)); preferences by `paramId` (LP13 (b)) left for fields-fixes |
| L7 | fixed | no decoding for metadata; range computed while converting; larger cache; indexed containers shared with review and diff |
| L8 | fixed | values compared by the native type of the key, whole value required, ecCodes codes checked |
| L9 | fixed | `missing` passed to all field types; u and v grids compared; messages; `diff.on` of vectors no longer rejected (decision LP14/FP10: the difference itself comes from fields-fixes) |
| L10 | other topic | LP14/FP10: no preferences in diff mode (X1) and difference of vectors, both on fields-fixes |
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
first one. Naming each message uniquely was decided later (LP12, see "Decisions LP12, LP13 (a), LP14").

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
match arbitrary selectors.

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
- Vector, stream and particle fields rejected `diff.on` ("diff.on is not supported by vector
  fields"); this rejection was removed by decision LP14 (see below).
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

# Decisions LP12, LP13 (a), LP14

The maintainer decided on 2026-12-25 (`share/doc/decisions`, rows LP12, LP13, LP14, FP10). One
commit per decision.

## LP12: unique selectors in review and diff

- The index of a GRIB file (`containerPlain::buildIndex`) adds `typeOfLevel`, `stepRange`,
  `number`, `dataDate` and `dataTime` to its keys, each when it is defined in the message.
- After the index is built, the messages whose extension is still shared by another message get
  `,rank=N`, N being the position of the message in the file, **counted from 1** (as the `count`
  key of ecCodes and the numbering of `grib_ls`). All the colliding messages get it, the first one
  included, so each selector names one message.
- The selector parser (`searchHandleByExt`) understands the pseudo-key `rank`: `rank=N` matches the
  N-th message; a value that is not a whole integer is "Malformed GRIB selector". It can be
  combined with real keys or used alone (`file.grb%rank=3`). The extensions of the index are still
  read at their offset.

The extensions shown by the review mode (and the diff windows, the batch review and batch diff,
which use the same index) are longer. Before and after, for the 6th message of `joachim_surf.grib`:

```
master   level="0",indicatorOfParameter="msl",indicatorOfTypeOfLevel="sfc",table2Version="128"
branch   level="0",indicatorOfParameter="msl",indicatorOfTypeOfLevel="sfc",table2Version="128",
         typeOfLevel="surface",stepRange="18",number="0",dataDate="20111215",dataTime="1200"
```

The messages of `joachim_surf.grib` (5 parameters × 5 steps) are told apart by `stepRange`, those
of `wgust_ens.grib` (4 members) by `number`: neither file needs `rank`. GRIB1 messages and
deterministic GRIB2 messages of these files define `number` (0); a GRIB2 message without an
ensemble template does not, and its extension has no `number`. Only true duplicates (the same
message twice, or messages that differ only by keys outside the index, such as the values) get
`rank=N`. No test uses the review or the batch diff: no test image changes.

## LP13 (a): names of GRIB fields

The loader reads `shortName` into `FieldMetadata::shortName`; `getName` already preferred
`CLNOMA`, then `shortName`, then the numbers. Titles of GRIB fields show `t` (GRIB1 `t850.grb`,
`255/255/255` before), `prmsl` (GRIB2, `  0/  3/  1` before), `2t`. When ecCodes does not know the
parameter it returns `unknown`: the loader takes it as no name, and the title keeps the numbers
(`  0/  3/250`), which say more than `unknown`. FA fields keep their `CLNOMA`.

`GeoPoints` names the model field of O−B by its `CLNOMA` (FA) or "model", no longer by its short
name: the legends of `obsomb`, `obsomb500` and `obsombmodel` still read "airTemperature − model"
(before LP13 the short name was never set, so they read "model" too).

The second part of LP13 (preferences keyed by `paramId`, table `PARAMID2OPTIONS`) is for
fields-fixes, after X1.

![Title of a GRIB1 field (top) and a GRIB2 field (bottom): master (left), branch (right).](fig/fix_lp13_title.png){width=60%}

## LP14: `diff.on` of vector fields

The maintainer decided (FP10) that vector fields get a real difference (u and v, then norm and
direction); it is implemented on fields-fixes. To keep the two branches consistent after the
merge, this branch removes the rejection of `--field[i].diff.on` by vector, stream and particle
fields added for L9 (LP8). On this branch alone, `diff.on` is again ignored by these fields, as on
master; the difference itself comes from fields-fixes. The other checks of L9 stay (u and v grids,
`missing`, messages). The preferences in diff mode (first part of LP14) are done with X1 on
fields-fixes.

# Checks

`share/doc/loading/tools/check.sh` (run from the top of the tree after the build): 88 checks, 0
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
| L9 | 3 messages, `missing.on` changes contour and vector images |
| L11 | header, missing file (and exit status), `50%/`, shell script |
| L12 | `$HOME/.glGribrc` |
| L13 | MD5 digest read twice |
| LP12 | distinct selectors without `rank` for `joachim_surf.grib`, `wgust_ens.grib` and files of two messages that differ only by `dataDate`, `dataTime`, `stepRange` or `typeOfLevel`; `rank=1..3` for a file with duplicates; the selectors of the index load the right message (minimum compared with `grib_get -w count=N`); `stepRange` and `rank` in a selector; `rank=4`, `rank=x`; review of the file with duplicates (3 images, the second different) |
| LP13 (a) | names `t`, `prmsl`, `2t`, an FA name, numbers for an unknown parameter; titles of `t850.grb` and of a GRIB2 `prmsl` equal to the title given as text; `obsomb`, `obsomb500`, `obsombmodel` equal to their references (legend "model") |
| LP14 | `diff.on` on a vector field is not rejected (one frame) |

# Render comparison

The 207 tests were rendered with the branch and compared with master
(`merge-render/options-fixes`). No test failed. 18 tests differ by at least one pixel, all in the
known run-to-run noise: `citylight`, `mpihalo`, `palette_values`, `palette_values_grad`,
`particle_stream`, `ptypefixed`, `ssmigeopoint*` (3), `stream_*` (3), `streammotion`, and
`isofill_level`, `joachim`, `precipeurope`, `precipfixed`, `verticaltkelevel` by 1 to 10 pixels (0
to 2 with a 3 % fuzz). No difference comes from the fixes: no test uses review or batch diff, a GRIB1
field with its date, a diff of equal fields or a vector field with `missing.on`.

After the decisions LP12, LP13 (a) and LP14, the 207 tests were rendered again
(`merge-render/loading-decisions`) and compared with the same master render. No test failed. 18
tests differ by at least one pixel, all in the known noise: `citylight`, `mpihalo`,
`particle_stream`, `streammotion`, `ssmigeopoint*` (3), `stream_*` (3), `palette_values`,
`palette_values_grad`, `ptypefixed` (38 pixels), and `contourlabels`, `glob025verticaltke`,
`isofill_level`, `joachim`, `verticaltkelevel` by 1 or 2 pixels. No difference comes from the
decisions: no test uses the review or the batch diff (LP12); the tests that show a title with a
GRIB field select the observations (`scene.select.field_rank -1`), whose title is their own, or
show an FA field with a `CLNOMA` (`title`), and the O−B legends keep "model" (LP13); no test uses
`diff.on` with a vector field (LP14).

# Reference images

None updated (neither for the fixes nor for the decisions).

# What is left

- **Other branch (fields-fixes):** LP13 (b) (preferences keyed by `paramId`), LP14 (no
  preferences in diff mode, with X1) and FP10 (the difference of vector fields). Until then, a
  vector field in diff mode is drawn as without `diff.on`; `WindowSet` already stops one slot
  earlier for it, as for any field in diff mode.
- **L7:** `codes_get_float_array` is not used (see above); user selectors still search the file
  linearly; `scene.interpolation` rebuilds the fields at each frame (fixed by the animation topic,
  A4).
- **L13:** the request structure for `load`, cache invalidation.
- **Seen while testing, not a loading problem:** on master, `--colorbar.on` with a field that
  cannot be loaded crashes in `Palette::set` (the palette branch does not crash).
