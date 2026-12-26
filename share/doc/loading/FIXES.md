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

A last round finishes the items that the first one had left although they need no decision (see
"Items left by the first round"): user selectors that use the index of the file and a request
structure for `load` (L7, L13). Decoding into `float` with `codes_get_float_array` was tried and
left as a decision, since it changes the values by float rounding and about 40 test images by a
few pixels.

It then implements the decisions taken by the maintainer on 2026-12-25 for this branch: LP12
(unique selectors), LP13 (a) (`shortName`) and LP14/FP10 (the rejection of `diff.on` by vector
fields removed); see "Decisions LP12, LP13 (a), LP14".

The maintainer finally answered the two decisions left by the last round: Q7, "update to float" (the values are
decoded into `float`, 41 reference images updated), and Q8 (a) (the caches check the size,
modification time and inode of each file and drop what they hold for a file changed on disk); see
"Decisions Q7 and Q8 (a)".

`tools/check.sh` checks each fix (106 cases, all passing). It uses `tools/probe.cc`, updated to the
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
| L7 | fixed | no decoding for metadata; range computed while converting; larger cache; indexed containers shared with review and diff, used by user selectors; values decoded into `float` (decision Q7) |
| L8 | fixed | values compared by the native type of the key, whole value required, ecCodes codes checked |
| L9 | fixed | `missing` passed to all field types; u and v grids compared; messages; `diff.on` of vectors no longer rejected (decision LP14/FP10: the difference itself comes from fields-fixes) |
| L10 | other topic | LP14/FP10: no preferences in diff mode (X1) and difference of vectors, both on fields-fixes |
| L11 | fixed | `Grok` reports a missing file and finds GRIB after a header; `%` split only where it makes sense, written once |
| L12 | fixed | `$HOME` first, then `getpwuid` with a null check |
| L13 | fixed | dead code removed, `FieldMetadata` initialised, `getName` not cached, `MD5::asString` reentrant, `Loader::Request` for `load`; caches check the files changed on disk (decision Q8 (a)) |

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
  of simple and second-order packings are decoded into `float` (decision Q7, see "Decisions Q7
  and Q8 (a)").
- `Scene::setup` sizes the handle cache with two handles per vector, stream or particle field, × 4
  with `scene.interpolation`, and at least 4: a vector field reads u and v once each (4 and 2 reads
  before), a field set by the shell once (3 before).
- `handleFromFile` uses the shared container (`Container::create (file, true)`): the review and
  diff modes, which build the index, read each message at its offset. `getHandleByExt` stops at the
  first index entry that matches (it read every match and leaked all but the last).

A selector typed by the user reads the messages already indexed at their offset (see "Items left
by the first round").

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

The nine positional arguments of `load` are replaced by a request structure (see "Items left by
the first round"). The caches detect the files changed on disk (decision Q8 (a), see "Decisions
Q7 and Q8 (a)").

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

# Items left by the first round

Three items of L7 and L13 were left by the first round although they need no decision. Two were
done, one commit each; the third, decoding into `float`, changed test images and was left as a
decision, then decided (Q7) and done.

## L7: values decoded into `float` (decided and done, Q7)

A patch decoded the values with `codes_get_float_array` (ecCodes 2.30 or later; the build uses
2.34.1) when `packingType` is `grid_simple` or `grid_second_order`, and kept the `double` path
for the other packings: on `grid_ieee` the call fails and ecCodes prints "Cannot unpack key
'codedValues' as float". Load of the values from a cached handle (best of 5) and growth of the
peak memory during the first load, `double` path and `float` path:

| Field | Points | Packing | Time (ms) | Peak memory (MB) |
|---|---:|---|---:|---:|
| `t1798/SURFNEBUL.BASSE.grb` | 4299136 | `grid_simple` | 18.9 → 7.1 | 48 → 16 |
| `t1798/Z.grb` | 4299136 | `grid_simple` | 39.6 → 21.5 | 58 → 21 |
| `glob025/pl_1000_t.grib2` | 1038240 | `grid_second_order` | 1.6 → 1.0 | 24 → 16 |
| `t1198c2.2/Z.grb` | 1924228 | `grid_ieee` | unchanged | 21 |

The values are not always those of the `double` decoding converted to `float`: ecCodes computes
in `float`. Over the 2659 messages of the test data with these packings, 1006 are identical bit
for bit; the others differ on some points by at most 1.8e-7 in relative value (one or two units
in the last place). Minimum, maximum and mean of the fields above are the same (the mean of
`SURFNEBUL.BASSE` at the 9th digit). But these differences move contours, isofill and colour
classes: with the patch, 58 tests of the full render differ from the baseline, 40 of them outside the run-to-run noise (`aro` 1508
pixels, `tharmonic4` 1152, `vector_norm_mask` 680, `interpolation` 407, `mercator` 148,
`contour_diff` 71, ...); with the patch compiled out, the same tests render identically.

*Decision Q7 of the maintainer:* "update to float". The patch is on the branch (commit "Loader:
decode GRIB values into float with codes_get_float_array (L7, LP6, decision Q7)"), and the
reference images of the 41 tests it changes are updated (see "Render comparison").
`tools/probe.cc decode FILE` compares the loaded values with the `double` decoding: `check.sh`
requires the same minimum and maximum, the same mean (relative difference at most 1e-7) and a
relative difference of at most 2e-7 on each point, on `SURFNEBUL.BASSE` and `Z` of `t1798`
(largest 7.1e-8 and 7.3e-8, means 1.5e-8 and 4e-10 apart) and `pl_1000_t.grib2` (identical), and
identical values for the `grid_ieee` field.

## L7: user selectors and the index

The loader shares the container of the review and diff modes since the first round, but a
selector typed by the user (`file.grb%shortName=u,level=700`) still read the file from its first
message. Now the index of a GRIB file is built while selectors search it:

- `containerPlain::indexNext` reads the message at the current position and adds it to the
  index, with its extension and, for the keys of the index and `shortName`, `paramId` and
  `step`, the values that `matchKey` compares (native type, string, integer or real number).
- `searchHandleByExt` first tests the messages already indexed on these values, in order, and
  reads a message at its offset only if they do not reject it; a key outside them reads the
  message, which is then tested as before. If no indexed message matches, the rest of the file
  is read and indexed as before (linear search), until a message matches; at the end of the
  file the index is complete (`rank=N` appended to colliding extensions, as `buildIndex` does,
  which now just finishes it).
- The terms of a selector are taken in the same order as the linear search, and an error
  ("Malformed GRIB selector") is raised for the same message: after a term the index cannot
  decide, the next terms may reject a message only if that term cannot raise an error (a quoted
  value, or a value that is a whole integer and a whole number).

The same message is found, with the same errors: 181 selector results on `joachim_surf.grib`,
`wgust_ens.grib`, `ghtuv.grib`, `data_uv.grib` and a file holding a message twice (quoted and
unquoted values, `rank=N`, unknown keys, malformed values after decided and undecided terms),
with one shared container and with a new container each time, are the same messages (hash of
the bytes) and errors as with the library before the change. Bytes of `joachim_surf.grib` (4839000 bytes, 25 messages) read by the 5
selectors `rank=25`, `shortName=tp,stepRange=30`, `shortName=2t,stepRange=36`,
`shortName=10u,stepRange=36`, `stepRange=36,shortName=10v`: 22662320 before (the file 4.7
times), 5448098 after (1.1 times). The first selector of a file reads as many bytes as before.

## L13: request structure of `load`

`Loader::Request` holds the paths, the slot, the layout of the components (`ncomp` components
per slot, `comp` the one read: 2 and 0 or 1 for vector fields), `diff` and the missing values:

```
ld->load (&data_u, Loader::Request (opts.path, opts.slot)
                      .setComponent (0, 2).setMissing (opts.missing),
          opts.geometry, &meta_u);
```

The nine positional arguments are gone; the load of a single reference keeps its signature.
No change of behaviour (callers: scalar, contour, isofill, vector, stream, particle and
vertical fields, `Field::getUserPref`, the probe).

# Decisions Q7 and Q8 (a)

The maintainer answered on 2026-12-25: Q7 "update to float", Q8 "(a)". One commit each, then the
reference images of Q7.

## Q7: values decoded into `float`

Done as described in "L7: values decoded into `float`" above: simple and second-order packings
are decoded by `codes_get_float_array`, other packings (IEEE, ...) and ecCodes older than 2.30
keep the `double` path. 41 reference images are updated (see "Render comparison").

The largest changes are pixels moved along the boundaries of colour classes and contours: `aro`
(1508 pixels, a land-sea mask with a class boundary at the coast), `tharmonic4` (1152 over 41
frames), `vector_norm_mask` (680 over 6 frames) and `interpolation` (407 over 72 frames) show
isolated pixels only. The two evenly-spaced streamline tests (`stream_glob025`, `stream_eurat01`)
change more, since a seed that moves by one point changes the placement of the following lines;
the flow drawn is the same.

![`aro`, a part of the image: double decoding (left), float decoding (middle), pixels that differ (right).](fig/fix_q7_aro.png)

## Q8 (a): caches and files changed on disk

A `FileStamp` holds the size, the modification time (to the nanosecond) and the inode (with the
device) of a file, from one `stat`; two stamps of a missing file are equal.

- *Handle cache of the loader.* Each entry keeps the file of its reference and its stamp.
  `handleFromFile` takes the stamp of the file (one `stat` per lookup) and uses an entry only if
  its stamp is the same; otherwise it drops every entry of that file and reads the message again.
  An unchanged file is not read again.
- *Container cache.* Each container keeps the stamp of its file. `Container::create (file, true)`
  compares it with the file (one `stat`, only when the handle cache misses): when it changed, the
  container forgets its messages (the index of a GRIB file, the article names of an FA file) and,
  if its index was complete, builds it again. The container object stays the same, so the review
  and diff windows and the batch keep a valid pointer. If the file changed type (GRIB replaced by
  FA or the reverse), a new container takes its place in the cache; the old one is kept until
  `Container::clear` because a window may still point to it. `Container::remove` no longer deletes
  a container of the cache passed by mistake, and deletes a private one even when the cache holds
  another container of the same file.
- *Review and diff.* Before moving to the next or previous message, the windows ask the cache for
  their container again: a file changed on disk is indexed again and the walk keeps its rank
  (clamped to the new number of messages). The batch review and diff walk the container shared
  with the loader, which is indexed again the same way.

The geometry cache is keyed by the grid parameters and is not concerned. The cost is one `stat`
per lookup of the handle cache (about a microsecond), plus one per container lookup after a miss.

Checks (with copies in the work directory of `check.sh`, never the test data): `probe reload`
loads a copy of `t850.grb`, loads it again (about 110 bytes read: the read of `/proc/self/io`
itself, nothing from the file), overwrites the copy in place with `joachim_surf.grib` and loads
it again with the same loader (new minimum 96535.2, the first message read), then loads it again
unchanged (nothing read). The same with the copy replaced by a rename of `z500.grb` (same size as
`t850.grb`, another inode): new minimum 47503.5. `probe reindex` indexes the copy of `t850.grb` in
the shared container (1 message), overwrites it with `joachim_surf.grib`: the same container now
has 25 messages; replaced by an FA file, a new container (of FA type, 21 GRIB2 articles) is returned.

# Checks

`share/doc/loading/tools/check.sh` (run from the top of the tree after the build): 106 checks, 0
failures. Run it with `TMPDIR` set to a scratch directory: the checks of Q8 write their copies of
the test files there.

| Problem | Checks |
|---|---|
| L1 | 7 error messages (slots, diff, vectors with 1 or 3 files), interpolation of fields with 2 and 1 slots (4 frames), mpiview at slot 1 |
| L2 | missing article, FA file without article, a good article after a missing one, descriptors after 20 failed loads of 5 kinds |
| L3 | batch review of `joachim_surf.grib` (25 images) and `wgust_ens.grib` (153), batch diff (25) |
| L4 | validity of 5 fields, GRIB1 unit 13, GRIB1 unit 254 without exception |
| L5 | points missing in 4 diffs and interpolations; missing value outside the range |
| L7 | reads of u, v and of a field set by the shell; metadata load time; bytes read by a review; float decoding of 3 fields within 2e-7 of the `double` decoding (same extrema and mean), `grid_ieee` identical (decision Q7); 45 user selectors on 4 files give the same message (MD5) or error with the shared container (index) and with a new one (search from the start); bytes read by 5 selectors |
| L8 | 3 malformed values, string compare of `stepRange`, integer `level` |
| L9 | 3 messages, `missing.on` changes contour and vector images |
| L11 | header, missing file (and exit status), `50%/`, shell script |
| L12 | `$HOME/.glGribrc` |
| L13 | MD5 digest read twice; `load` takes a `Loader::Request`; files changed on disk (decision Q8 (a)): new values after an overwrite in place and after a rename, nothing read for an unchanged file (twice), the file read again after a change, index of the shared container rebuilt (1 then 25 messages), a new container when a GRIB file is replaced by an FA file |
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

After the user selectors and the request structure of `load` (L7, L13), the 207 tests were
rendered again (`merge-render/loading-left`) and compared with the render of the decisions
(`merge-render/loading-decisions`). No test failed. 20 tests differ by at least one pixel, all in
the known noise: `citylight`, `mpihalo`, `particle_stream`, `streammotion`, `stream_*` (3),
`ssmigeopoint*` (2), `palette_values`, `palette_values_grad`, `ptypefixed` (49 pixels), and
`contourlabels`, `isofill_level`, `joachim`, `obsombmodel`, `obstrackaircraft`, `obstracksonde`,
`precipeurope`, `precipfixed` by 1 to 12 pixels. 14 tests read their fields with selectors (`paramId`, `shortName`, `stepRange`, `year`, ...),
among them `select_grib`: they render the same.

With the float decoding (decision Q7), the 207 tests were rendered again (`merge-render/loading-q7`)
and compared with `merge-render/loading-left`. No test failed. 60 tests differ by at least one
pixel. The differing tests were rendered a second time with the same build
(`merge-render/loading-q7b`): 17 of them differ between the two runs, all in the known noise
(`citylight`, `mpihalo`, `streammotion`, `stream_*` (3), `ssmigeopointlatlon`,
`ssmigeopointspolar`, `palette_values`, `palette_values_grad`, `particle_stream`, `ptypefixed`,
`isofill_level`, `joachim`, `obskmglobe`, `obstrackaircraft`, `precipeurope`). Four more
(`contourlabels`, `precipfixed`, `obstracksonde`, `obsombmodel`, 1 to 6 pixels) differ by as
much between the two earlier renders of the branch and are counted as noise. `stream_glob025`
(99716 pixels) and `stream_eurat01` (32961), among these 17, differ by only 2 and 11 pixels
between the two runs: their change comes from the float decoding. The 15 other tests of the 17
are left as they are. The 41 tests changed by the float decoding, with the
number of pixels that differ (all frames): `stream_glob025` 99716, `stream_eurat01` 32961, `aro`
1508, `tharmonic4` 1152, `vector_norm_mask` 680, `interpolation` 407, `mercator` 148,
`isofill_negative` 144, `travelling` 111, `contour_diff` 71, `contour_latlon4` 67, `myproc22` 43,
`offscreen` 37, `isofilllatlon` 36, `eurat01` 25, `tharmonic2` 24, `particle_glob025` 16,
`harmonic` 14, `harmonic_stretch` 10, `scalar_diff` 9, `contour_latlon3` 7, `contour3` 7,
`reliefshading` 6, `tharmonic1` 3, `t1198_3l` 3, `verticalground` 2, and 1 pixel for
`verticallevel`, `title`, `tharmonic3`, `text`, `tempvertical4`, `ssmigeopoints`, `shell`,
`select_grib`, `orography_height`, `optionsfile`, `image`, `debug`, `colorbar`, `bw`,
`background`. Their reference images are updated.

With the caches checking the files (decision Q8 (a)), the 207 tests were rendered again
(`merge-render/loading-q8`) and compared with `merge-render/loading-q7`. No test failed. 20 tests
differ by at least one pixel, all in the known noise: `streammotion`, `mpihalo`, `ptypefixed`,
`citylight`, `stream_*` (3), `ssmigeopoint*` (3), `palette_values`, `palette_values_grad`,
`particle_stream`, `isofill_level`, `obstrackaircraft`, `precipeurope`, `precipfixed`,
`obstrackbuoy`, `obskmglobe`, `joachim` (1 to 13 pixels). No image changes because of Q8: no test
changes a file while it runs.

# Reference images

None updated for the fixes, the decisions and the last round. Decision Q7 (float decoding)
updates the frames (and `TEST.gif`) of 41 tests in `share/doc/glgrib/samples`, in the commit
"Reference images of the tests changed by float decoding" (list in "Render comparison").

# What is left

- **No decision is left on this branch:** Q7 (float decoding) and Q8 (a) (files changed on disk)
  are done.
- **Done on other branches:** LP13 (b) (preferences keyed by `paramId`), LP14 (no preferences in
  diff mode, with X1) and FP10 (the difference of vector fields) are done on fields-fixes; on
  this branch alone a vector field in diff mode is drawn as without `diff.on`. The crash of
  `--colorbar.on` with a field that cannot be loaded (`Palette::set`, seen on master) is fixed
  on palette-fixes. `scene.interpolation` rebuilding the fields at each frame (L7) is for the
  animation topic (A4).
