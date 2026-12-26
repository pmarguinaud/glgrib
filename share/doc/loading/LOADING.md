---
title: "glgrib data loading: technical documentation and proposals"
subtitle: "master (18049ab8)"
date: 2026-12-24
---

# Summary

Every field of glgrib reads its values through `glGrib::Loader` (`Loader.h`, `Loader.cc`, 479
lines). The loader turns a *field reference*, a string such as `file.grb`,
`file.grb%shortName="u"` or `file.fa%SURFTEMPERATURE`, into a buffer of `float` values and a
`FieldMetadata` (range, missing value, date, name, level). It keeps the last ecCodes handles in a
small cache. It also combines two references: a time interpolation between two slots, or the
difference of two files. `glGrib::Container` (`Container.h`, `Container.cc`, 653 lines) opens plain
GRIB files and FA (LFI) files, finds a message, and lists the messages for the review and diff
modes. `Grok` guesses the type of a file for `glgrib FILE`, and `Resolve` finds the data files of
glgrib (`glGrib.db`, shaders, fonts, coastlines).

The code is short and the common case works: one message per file, or a selector that matches
one message. The weaknesses are in the checks and the edge cases:

- a slot or a number of files that does not fit crashes glgrib, and so does an FA article that
  does not exist;
- the date of a field is wrong for every GRIB1 file and for accumulated GRIB2 fields;
- the review and diff modes loop forever on files where two messages share a selector;
- the difference of two fields drops the points where it is zero;
- a field is decoded two or three times, and multi-message files are read from the start for each
  message.

Part 1 documents the code. Part 2 lists the problems, each reproduced by `tools/run.sh` (output in
`tools/run.out`) or `tools/render.sh` (figures) on master. `tools/probe.cc` links the library and
calls the loader directly. Part 3 proposes fixes, split between fixes that need no decision and
decisions for the maintainer.

| # | Problem | Severity | Effort | Decision |
|---|---------------------------------|------|------|-----|
| L1 | A slot past the last file, a negative slot, `diff.on` with one file, `scene.interpolation` with fields of different lengths, `mpiview` with a slot: out-of-range reads, segmentation faults | high | small | no |
| L2 | An FA article that does not exist, or an FA file without `%ARTICLE`: LFI aborts glgrib; error paths leak file descriptors and LFI units | high | small | no |
| L3 | Review and batch diff loop forever when two messages of a file share a selector (`joachim_surf.grib`, `wgust_ens.grib`); only the first of them can be reached | high | small + decision | yes (selectors) |
| L4 | Validity date: GRIB1 fields are dated base + 255 h; accumulated GRIB2 fields are dated at the start of the period; GRIB1 time units read with the GRIB2 table | high | small | no |
| L5 | Diff and time interpolation pick a missing value that can be a valid value: zero differences disappear, the diff of a file with itself is empty | medium | small | no |
| L6 | Field name: `shortName` is never read; titles show `  0/  3/  1` or `255/255/255`; GRIB1 fields never get user preferences | medium | small | yes |
| L7 | Cost: metadata-only loads decode the field; values decoded twice per setup; the handle cache is too small for vectors and for fields added by the shell; each selector reads the file from the start | medium | medium | no |
| L8 | GRIB selectors: `stoi` accepts `24abc` and truncates `850.5`; string keys compared as integers (`stepRange=24` matches `18-24`); ecCodes errors not checked | low | small | no |
| L9 | Options ignored without a message: `missing` by contour and vector fields, `diff.on` by vector fields; u and v grids not compared; wrong error message for diff and slots | medium | small | partly |
| L10 | `diff.on` with user preferences (the default) applies the palette of the field to the difference: a temperature difference is drawn on 253..313 K, all blue | medium | small | yes |
| L11 | `glgrib FILE`: a missing file is taken for an FA file, a GRIB file with a header for a shell script; a `%` in a directory name breaks the path | low | small | no |
| L12 | `Resolve` ignores `$HOME` and crashes if the user has no passwd entry | low | small | no |
| L13 | Code: dead code, leaks, three caches never invalidated, a nine-argument `load` | low | medium | no |

# Part 1: how data loading works

## 1.1 Files

| File | Lines | Content |
|---|---|---|
| `Loader.h`, `Loader.cc` | 49 + 430 | `Loader`: handle cache, `load` (one reference, or two combined), `uv2nd` |
| `Container.h`, `Container.cc` | 82 + 571 | `Container`, `containerPlain` (GRIB), `containerFA` (LFI), index, container cache |
| `Handle.h` | 36 | `Handle`: owns a `codes_handle`; `HandlePtr` is a `shared_ptr` |
| `FieldMetadata.h` | 48 | metadata of a loaded field, `getName` |
| `Grok.h`, `Grok.cc` | 19 + 56 | type of a file: `UNKNOWN`, `LFI`, `GRIB`, `LFI_EXT`, `GRIB_EXT` |
| `Resolve.h`, `Resolve.cc` | 11 + 74 | search path of the files of glgrib |
| `MD5.h`, `MD5.cc` | 27 + 40 | MD5 of the grid parameters, key of the geometry cache |

## 1.2 Field references and options

A field reference (`OptionFieldRef`, a string) is `FILE` or `FILE%EXT`; the text after the last
`%` is the extension:

| Kind of file | `EXT` | Message read |
|---|---|---|
| GRIB (one or more messages) | none | the first message |
| GRIB | `key=value,key="string",...` | the first message where every key is defined and equal (`searchHandleByExt`); a value in double quotes is compared as a string, any other as an integer |
| FA (LFI) | article name, e.g. `SURFTEMPERATURE` | the article, which must hold a GRIB message (`lfilec`, then `codes_handle_new_from_message_copy`) |

`Container::create` tells GRIB from FA with `lfi_grok`. The options of a field that drive the
loading are:

| Option | Default | Meaning |
|---|---|---|
| `path` | none | list of references; scalar fields: one per slot; vector fields: u and v for each slot |
| `slot` | 0 | slot shown; a fraction interpolates between two slots |
| `diff.on` | off | show `path[slot] − path[slot+1]` |
| `missing.on`, `.value`, `.epsilon` | off, 0, 0 | values within `epsilon` of `value` are missing |
| `user_pref.on` | on | read the options of the field from `glGrib.db` (`CLNOMA2OPTIONS`, `GRIB2OPTIONS`) |
| `fatal.on` | off | stop glgrib when the field cannot be created, instead of skipping it |
| `geometry.height.path`, `scalar.mask.path`, `mpiview.path` | none | extra fields on the same grid |

`--scene.interpolation.on` animates `slot` over all slots, `frames` images per slot. The keys of
the window move the slot of the current field by one (`WindowSet`). `--diff.path A B` and
`--review.path F` (or `glgrib F` for an FA file) iterate over the messages of files.

## 1.3 Flow of a field

`Scene::setFieldOptions` calls `Field::create (opts, &loader)`; there is one `Loader` per scene.

1. **Preferences.** With `user_pref.on`, `getUserPref` loads the metadata of `path[int (slot)]`
   (`load (nullptr, ...)`). It looks up `CLNOMA2OPTIONS` by FA name, then `GRIB2OPTIONS` by
   discipline, category and number, and parses the options found as "unseen" options (options
   given by the user win).
2. **Type.** The field object is made from `type` (`SCALAR`, `VECTOR`, ...).
3. **Setup.** Each `setup` loads its values, then its geometry:

| Caller | Call | Notes |
|---|---|---|
| `FieldScalar`, `FieldIsoFill` | `load (&data, path, geometry, slot, &meta, 1, 0, diff.on, missing)` | geometry of `path[int (slot)]` |
| `FieldContour` | same, without `missing` | geometry of `path[0]` |
| `FieldVector`, `FieldStream`, `FieldParticle` | `load (&u, path, ..., slot, &meta_u, 2, 0)` and `(..., 2, 1)` for v; then `uv2nd` | no `diff`, no `missing`; geometry of `path[int (2 slot)]` |
| `FieldVertical` | `load (data, path, ..., k, meta, 1, 0, false, missing)` for each level k | geometry of each level checked |
| `loadHeight`, `createMask`, `Landscape`, contour height | `load (&data, ref, geometry, &meta)` | geometry checked against the field |
| `FieldScalar::setupMpiView` | `load (&v, {mpiview.path}, ..., slot, &meta, 1, 0)` | one file, but the slot of the field |

Any `std::runtime_error` thrown during these steps is caught by `Field::create`: it prints
"Cannot load field : ..." and skips the field (or rethrows with `fatal.on`).

## 1.4 Loading one reference

`load (ptr, ref, geometry, meta, missing)`:

1. `handleFromFile (ref)` returns the cached handle, or splits `ref` at the last `%`, creates a
   container, gets the message, and caches it.
2. It reads `missingValue`, `minimum` and `maximum`. With `ptr`, it decodes `values` into a
   `double` array and copies them into a `float` buffer. With `missing.on`, the values equal to
   `missingValue` or close to `missing.value` become `missing.value`, and the range is
   recomputed without them.
3. It fills the metadata:

| Member | ecCodes key | Default |
|---|---|---|
| `valmis`, `valmin`, `valmax` | `missingValue`, `minimum`, `maximum` | none |
| `CLNOMA` | `CLNOMA` (FA articles) | `""` |
| `typeOfLevel`, `level`, `units`, `pv` | same names | `""`, 0, `""`, empty |
| `discipline`, `parameterCategory`, `parameterNumber` | same names | 255 |
| `indicatorOfUnitOfTimeRange`, `forecastTime` | same names | 255 |
| `uvRelativeToGrid` | same name | 1 |
| `base` | `year`, `month`, `day`, `hour`, `minute`, `second` | 255 each |
| `term` | `base` + `forecastTime` × unit (GRIB2 code table 4.4) | |
| `shortName` | never read | `""` |

`getName` returns `CLNOMA`, else `shortName`, else `"%3ld/%3ld/%3ld"` of discipline, category and
number. It is the title of the scene (`--scene.title.on`); `term` is the date
(`--scene.date.on`) and the time of the model in the O−B mode of geopoints.

## 1.5 Combining two references

`load (ptr, paths, geometry, slot, meta, mult, base, diff, missing)` reads
`paths[mult × i + base]` for i = `int (slot)` and i + 1:

- **Interpolation.** With a fraction b = slot − i, the values are (1 − b) v1 + b v2, and the date
  is interpolated too. A whole slot loads one reference.
- **Difference.** With `diff`, the values are v1 − v2, and the range is made symmetric,
  [−m, m] with m the largest absolute difference.

Both need the two grids to be equal (`Geometry::load` of both, `isEqual`). A point missing in
either file is missing. The missing value of the result is 0, unless some result is exactly 0;
then it is `1.1 × valmax`.

`uv2nd` turns u and v into the norm and the direction (degrees), with `applyNormScale` and
`applyUVangle` of the geometry. A point missing in u or v is missing in both.

## 1.6 Containers and caches

`containerPlain` reads a GRIB file with `codes_handle_new_from_file`. Its index (`buildIndex`)
holds, for each message, its offset and an extension made of the keys `discipline`,
`parameterCategory`, `parameterNumber`, `level`, `indicatorOfParameter`,
`indicatorOfTypeOfLevel`, `table2Version` that are defined, as quoted strings. `containerFA`
opens the file with `lfiouv`, lists the articles with `lficas`, and keeps those whose header says
GRIB (`ITAB[0] == 120`). `getNextExt (ext)` and `getPrevExt (ext)` return the extension that
follows or precedes the first entry equal to `ext`; the review and diff modes walk the file with
them.

There are three caches:

| Cache | Key | Content | Size, lifetime |
|---|---|---|---|
| `Loader::cache` | reference string | `HandlePtr` (whole message) | LRU; `Scene::setup` sets it to the number of fields with a path, × 4 with `scene.interpolation`; 0 by default |
| `contCache` (`Container.cc`) | file name | `Container` with its index | only for `create (file, true)`: review, diff, batch; never emptied |
| `Geometry` cache | MD5 of the grid parameters | `GeometryPtr` | entries dropped when only the cache holds them |

The loader creates its containers with `create (file)`, outside `contCache`, so it never uses the
index: it searches the file from the start.

## 1.7 File type and search path

`Options::parse` calls `Grok` when glgrib gets a single argument that does not start with `--`:
an FA file opens the review mode, a GRIB file or an FA article is shown with a colour bar, grid
and coastlines, and anything else is run as a shell script.

`Resolve (name)` returns the first file that exists among: `name` (relative to the current
directory), `~/.glGribrc/name` (home directory from `getpwuid`), `$GLGRIB_PREFIX/share/glgrib/name`,
`glGribPrefix/share/glgrib/name` (set by the Perl module), and
`<directory of the executable>/../share/glgrib/name`; else `name` itself. Field references are not
resolved: they are relative to the current directory.

# Part 2: problems

`tools/run.sh` runs glgrib off screen and `tools/probe` (built from `tools/probe.cc`). The probe
loads references with a `Loader` and prints their metadata, times the loads, counts the open file
descriptors, walks a file with `getNextExt`, and computes diffs and interpolations.

## L1: slots and number of files are not checked

No code compares `slot` with the number of files. `load` reads `file[mult × (islot + 1) + base]`
as soon as the slot has a fraction, and `Field::create` reads `path[int (slot)]`:

| Command (`--field[0]...`) | Result |
|---|---|
| `path t850.grb --slot 1` | segmentation fault (exit status 139) |
| `path t850.grb --slot 0.5` | segmentation fault |
| `path 01.grb --slot -1` | segmentation fault |
| `path t850.grb --diff.on` | segmentation fault |
| two slots in field 0, one in field 1, `--scene.interpolation.on` | "Cannot load field : Could not open GRIB2OPTIONS_IDX": field 1 reads `path[1]` past its vector and gets a string left in memory (it crashed in another run) |
| two slots, `--slot 1 --mpiview.on` | segmentation fault: the single `mpiview.path` is read at slot 1 |

`Scene::updateInterpolation` runs all fields up to the largest slot count, so any scene with
fields of different lengths reads out of range. The window keys clamp the slot correctly
(`WindowSet`).

## L2: FA errors abort glgrib, error paths leak

- **Missing article.** `containerFA::getHandleByExt` calls `lfinfo`, which returns `ILONG = 0`
  and no error for an article that does not exist. `lfilec` then fails with code −20, and LFI,
  opened with `LLERFA = .TRUE.` (errors are fatal), aborts the process:
  `*** LFILEC, KREP=-20`, exit status 134. The same happens for an FA file given without
  `%ARTICLE` (`--field[0].path PGD.t479.fa`). `fatal.on` and "Cannot load field" never get a
  chance.
- **Leaks.** The error paths throw without closing. A malformed GRIB selector leaves the `FILE *`
  open (and the handle being tested): 20 failed loads leave 20 more descriptors open (6 → 26).
  `containerFA` throws after `lfiouv` without `lfifer`, and its destructor does not close.
  `Container::clear` empties the cache without deleting the containers.
- `this->close (); if (IREP != 0)` tests a variable that `close` does not set (dead check).

## L3: review and diff loop forever on repeated selectors

The index of a GRIB file has no level type, step, date or ensemble member. In
`joachim_surf.grib` (5 parameters × 5 steps), the 6th message has the extension of the 1st; in
`wgust_ens.grib` (4 members) all messages have the same extension. `getNextExt (e)` returns the
entry after the *first* entry equal to `e`, so the walk cycles over the first five messages:

```
getNextExt over joachim_surf.grib :
  0 level="0",indicatorOfParameter="msl",...   ...   5 level="0",indicatorOfParameter="msl",...
```

`--review.on --review.path joachim_surf.grib` in batch mode wrote 300 images in 60 s for a file of
25 messages, and was stopped by `timeout`. The batch diff (`Batch::run`) uses the same walk.
Even without the loop, the selectors cannot reach the 2nd to 5th steps: `path%ext` returns the
first match.

## L4: wrong validity date

The loader computes `term` from `forecastTime` and `indicatorOfUnitOfTimeRange`:

- **GRIB1.** `forecastTime` is not defined in GRIB1, and the macro `CODES_GET` sets 255 when a
  key is not defined. So every GRIB1 field is dated base + 255 h. `t850.grb` (valid 2010-03-05
  12:00) shows 2010-03-15 03:00 (figure 1, left).
- **Statistical processing.** For GRIB2 accumulations, maxima and means, `forecastTime` is the
  *start* of the period. `ATMONEBUL.BASSE.grb` (54–60 h, valid 2019-01-03 12:00) shows 06:00
  (figure 1, right).
- **Units.** The switch is GRIB2 code table 4.4. In GRIB1, code 13 means 15 minutes (not
  seconds), and 254 (second) makes the loader throw "Unexpected indicatorOfUnitOfTimeRange".

ecCodes gives the right answer in `validityDate` and `validityTime` for all these messages
(`tools/run.out`). The wrong `term` also feeds the time interpolation of dates and the time
window of O−B (`GeoPoints.cc` compares observation times with `meta.term`); with a GRIB1 model
field, every observation would fall outside the window (not run).

![Title and date of a GRIB1 field (left: 255/255/255, 2010/03/15 03:00 instead of 2010/03/05 12:00) and of an accumulated GRIB2 field (right: 06:00 instead of 12:00).](fig/date_title.png)

## L5: the missing value of diffs and interpolations

The combined field takes 0 as its missing value, or `1.1 × valmax` when a result is exactly 0.
When `valmax <= 0`, `1.1 × valmax` is itself in the range of the values:

| Probe | Missing value | Points equal to it |
|---|---|---|
| diff of `01.grb` and itself | 0 | 803757 of 803757 (all) |
| diff A − B, B = A + 2 east of 2°E | 0 | 470097 (138078 missing + the 332019 zeros) |
| diff B − A | 2.2 | 138078 (the missing points only) |

The zeros of A − B are drawn as missing: the western half disappears (figure 2). The diff of a
file with itself, a natural check that two files are equal, shows nothing. An interpolation
between two fields whose maximum is negative or zero has the same problem (not run).

![Diff A − B (left): the zero differences west of 2°E are drawn as missing; B − A (right) is right.](fig/diff_zero.png)

## L6: names of GRIB fields

`FieldMetadata::shortName` exists but the loader never sets it. GRIB titles are thus numbers:
`  0/  3/  1` for a GRIB2 mean sea level pressure, `255/255/255` for any GRIB1 field (figure 1).
The O−B legend of geopoints falls back to "model" for the same reason. GRIB1 messages have no
discipline, so `getUserPref` never finds a preference for them, and Ctrl-S cannot save one:
`t850.grb` is drawn in grey where the GRIB2 temperature gets `cold_hot_temp`.

## L7: cost of loading

- **Metadata loads decode the field.** `load (nullptr, ...)` reads `minimum` and `maximum`,
  which makes ecCodes decode all the values. `getUserPref` does it for every field (the default).
  The probe measures 50 to 190 ms for a 4.3-million-point field, against 3 to 50 ms to read the
  message (machine shared with other jobs: orders of magnitude only).
- **Values decoded twice.** `load (&values)` decodes into a `double` array, then copies into
  `float` serially. It takes 1.5 to 7 times the bare `codes_get_double_array`.
- **Cache too small.** The cache holds one handle per field. A vector field needs two: u is
  evicted by v, then read again for the geometry (U opened 4 times, V 2 times; each read is two
  `openat`). A field added by a shell `set` when the scene started without fields gets no cache at
  all: its file is read three times (6 `openat`) instead of once (2).
- **Linear search.** The loader does not use the index of the container. Each selector reads and
  parses the file from its first message. The last message of `joachim_surf.grib` (4839000 bytes)
  costs 4847192 bytes read; the batch diff of two files of n messages reads O(n²) messages.
- **Interpolation.** `scene.interpolation` rebuilds every field at each frame (loading,
  decoding, palette, packing), even when only the weight changes.

## L8: GRIB selectors

- Integers are parsed with `std::stoi`, which stops at the first bad character: `stepRange=24abc`
  is accepted as 24, `level=850.5` as 850.
- Unquoted values are compared with `codes_get_long`, whatever the type of the key:
  `stepRange=24` matches the message whose `stepRange` is `18-24` (the probe selects the 10fg6
  gust of 18–24 h with it).
- The return codes of `codes_get_long` and `grib_get_string` (buffer of 128 characters) are not
  checked; an empty value (`level=`) reads `val0[-1]`.

## L9: options and grids not checked by the callers

- `FieldContour` does not pass `missing` to the loader; vector, stream and particle fields pass
  neither `missing` nor `diff.on`. The options are accepted and ignored.
- Vector fields do not compare the grids of u and v. With u on 803757 points and v on 259920,
  glgrib runs without a message, and `uv2nd` reads v past its buffer.
- A diff or an interpolation of two different grids fails with "Vector components have different
  geometries", a message written for another case.

## L10: diff mode and user preferences

`user_pref.on` is the default, and `getUserPref` uses the first file to choose the options. For a
temperature, `glGrib.db` gives `cold_hot_temp` on 253.15..313.15 K. The difference, between −50
and +50 K, is drawn in the darkest blue (figure 3). The batch diff and `--diff A B` set
`user_pref.on = false` and `cold_hot` for that reason; `--field[i].diff.on` does not.

![Diff of two temperatures: default (left), with user_pref.off (right).](fig/diff_pref.png)

## L11: file type

- `lfi_grok` returns `LFI_NONE` for a file that does not exist, and `Grok` treats it as an FA
  file: `glgrib nonexistent.grb` starts the review mode.
- `Grok` requires `GRIB` in the first 4 bytes. A GRIB file with a WMO header, which ecCodes reads
  fine, is run as a shell script.
- The split at the last `%` applies to the whole path: `50%/t850.grb` is read as file `50`,
  extension `/t850.grb` ("Could not open 50").

## L12: Resolve

`Resolve` takes the home directory from `getpwuid (getuid ())`, not from `$HOME`. With
`HOME=$W/home` and a `glGrib.db` in `$W/home/.glGribrc`, it returns the installed database. If the
user has no passwd entry (some containers), `pw` is null and `pw->pw_dir` crashes (not run).

## L13: code

- **Dead code.** The `if (false)` debug block of `load`, the `nullptr` tests of handles that
  cannot be null, `Geometry::md5string` (unused), the `IREP` test after `close`.
- **API.** `load` has nine positional arguments, three with defaults; `mult` and `base` encode the
  layout of vector paths. The `%` split is written twice (`Loader`, `Grok`).
- **Caches.** None of the three caches checks whether a file changed on disk; a file rewritten
  while glgrib runs is shown from the old handle until it leaves the cache.
- **Small things.** `MD5::asString` is `const` but finishes the digest, so a second call is
  wrong; `FieldMetadata` leaves `valmis`, `valmin`, `valmax` uninitialised; `getName` caches the
  name in a `mutable` member that copies carry along; ecCodes return codes are ignored in `load`.

# Part 3: proposals

## Fixes that need no decision

None of these changes a test image (the dates of the tests `background`, `interpolation` and
`oldarpege` are already right, and no test uses review or batch diff).

**LP1: check slots and files (L1).** In `Loader::load`, throw a `runtime_error` when an index is
out of range: "field[0]: slot 1 needs 2 files, 1 given". Check `slot >= 0`. In
`Scene::updateInterpolation`, clamp the slot of each field to its own `getSlotMax () − 1`. Load
`mpiview.path` as a single reference.

**LP2: FA errors and leaks (L2).** Throw "File F does not contain A" when `lfinfo` gives
`ILONG = 0`; open the LFI unit with `LLERFA = .FALSE.` so that errors come back as codes; reject
an FA reference without article with a clear message. Close the file and free the handle on
every path (a small RAII guard), close in the destructor of `containerFA`, delete the containers
in `Container::clear`.

**LP3: walk files by position (L3, loop).** Keep the rank of the current message in
`WindowReviewSet`, `WindowDiffSet` and `Batch`, and step the rank, not the extension. The walk
ends after the last message. (Reaching the repeated messages needs LP12.)

**LP4: validity from ecCodes (L4).** Read `dataDate`, `dataTime` into `base` and `validityDate`,
`validityTime` into `term`. Drop the switch on time units. GRIB1, statistical processing and all
units are then right.

**LP5: a missing value outside the range (L5).** Compute the range first, then set the missing
value above it, e.g. `valmax + 1 + (valmax − valmin)`. The images of `interpolation` and
`scalar_diff` do not change: the missing points are the same.

**LP6: load faster (L7).**

- Do not read `minimum` and `maximum` for metadata-only loads; compute the range in the loop that
  converts the values, with OpenMP.
- Decode into `float` directly with `codes_get_float_array` (ecCodes 2.30 or later; keep the `double`
  path for older versions).
- Count two handles per vector field, and keep a minimum size (e.g. 4) so that fields added by
  the shell are cached.
- Use the indexed container in `handleFromFile` (`Container::create (file, true)`) and read
  messages by offset.

**LP7: strict selectors (L8).** Compare by the native type of the key
(`codes_get_native_type`): strings as strings, even unquoted; integers parsed with `std::stol`
and a check that the whole value was used; doubles as doubles. Check the return codes, and size
string buffers with `codes_get_length`.

**LP8: checks in the callers (L9).** Pass `missing` to contour, vector, stream and particle
fields. Compare the grids of u and v. Reject `diff.on` for vector fields with a message until
LP14 is decided. Name the case in the geometry error: "slots 0 and 1 have different grids".

**LP9: file type (L11).** In `Grok`, report a file that cannot be opened; look for `GRIB` in the
first kilobytes, as ecCodes does. Split at the last `%` only when the part before it is an
existing file. Write the split once and use it in `Loader` and `Grok`.

**LP10: Resolve (L12).** Use `$HOME`, then `getpwuid` with a null check.

**LP11: code (L13).** Remove the dead code; initialise `FieldMetadata`; make `MD5::asString`
non-const or cache the digest; replace the positional arguments of `load` by a small request
structure (paths, slot, layout, diff, missing).

## Decisions for the maintainer

**LP12: unique selectors in review and diff (L3).**
*Question:* how to name a message when the index keys do not identify it?
*Options:* (a) add `typeOfLevel`, `stepRange`, `number` and `dataDate`/`dataTime` to the index
keys when they are defined; the selectors get longer, but stay readable and stable; (b) add a
pseudo-key `rank=N` (position in the file) understood by the selector parser; short and always
unique, but tied to the order of the file; (c) keep the first match and document it.
*Consequences:* no test image changes (no test uses review or batch diff); the extensions shown
by the review mode change.
*Recommendation:* (a), and append `rank=N` only when two messages still collide.

**LP13: names of GRIB fields and preferences of GRIB1 (L6).**
*Question:* should GRIB fields be named by `shortName`, and should preferences work for GRIB1?
*Options:* (a) read `shortName`; titles show `prmsl`, `t`, `2t`; (b) also key preferences by
`paramId`, which ecCodes defines for GRIB1 and GRIB2: a new table `PARAMID2OPTIONS` in
`glGrib.db`, filled from `GRIB2OPTIONS`, used after the two current lookups and by Ctrl-S;
(c) keep the numbers.
*Consequences:* (a) changes no title in the tests that show one (`title` uses an FA field), but
changes the O−B legends of `obsomb`, `obsomb500` and `obsombmodel` from "model" to the short
name (not run); `GeoPoints.cc` could keep "model". (b) changes the colours of tests that show
GRIB1 fields without a palette (to be listed with a full run).
*Recommendation:* (a) with "model" kept in O−B legends; (b) as a second step.

**LP14: diff mode, preferences and vector fields (L9, L10).**
*Question:* what should `--field[i].diff.on` take from the preferences, and should vector fields
support it?
*Options:* (a) in diff mode, ignore the preferences and use `cold_hot` on the symmetric range,
as the batch diff and `--diff A B` do; (b) apply the preferences but not their palette; (c) keep.
For vectors: implement the difference of u and v (the norm of the vector difference), or reject
`diff.on` (LP8).
*Consequences:* `scalar_diff` gives its palette and keeps its image; `contour_diff`, `mercator`
and `isofill_negative` set `user_pref.off` and do not change.
*Recommendation:* (a); reject `diff.on` for vectors until someone needs it.

## Order

1. LP1, LP2, LP3, LP5 and LP8: crashes, aborts and wrong images; small, no image change; one PR.
2. LP4 (dates), LP7 (selectors), LP9, LP10: small and independent.
3. LP6 (speed): measure on the 4.3-million-point fields before and after.
4. LP12, LP13 and LP14 once decided; LP11 along the way.
