# 3. Loading data

Every field reaches glgrib as an ecCodes handle, whatever the file: an FA article holds a GRIB
message after a header of 3 words, which the LFI library extracts and gives to
`codes_handle_new_from_message_copy`. A slice of a netCDF
variable is turned into a GRIB 2 message in memory. Above that point the code does not depend on the
format.

## Field references

A reference is an `OptionFieldRef`, `FILE%SELECTOR` (`%` is split only where it makes sense, and
`Grok` recognises the file: the LFI variants, netCDF by its first bytes (`CDF` or HDF5), else `GRIB`
in the first bytes, after a header if there is one):

- GRIB: a comma-separated list of `key=value`; each value is compared with the key in its
  native type (integer, real, string; a quoted value is a string), and the whole value must
  match; the pseudo-key `rank=N` takes the N-th message (from 1);
- FA: the name of the article (`CLNOMA`);
- netCDF: the name of the variable and `key=value` for the other dimensions; the slice must be the only one
  that matches;
- no selector: the first message (netCDF: the only field).

## Containers (`Container.cc`)

`Container::create (file)` returns a shared container:

| Class | Files | Lookup |
|:--|:--|:--|
| `containerPlain` | GRIB 1 and 2 | one pass builds an index: the offset of each message and the values of a few keys (`discipline`, `parameterCategory`, `parameterNumber`, `level`, `indicatorOfParameter`, `indicatorOfTypeOfLevel`, `table2Version`, `typeOfLevel`, `stepRange`, `number`, `dataDate`, `dataTime`); a selector is evaluated on the indexed keys, else on the messages read at their offset |
| `containerFA` | LFI files: plain, multi-file, network (HTTP/FTP through curl) | the list of article names; an article is read with `lfinfo` and `lfilec` |

| `containerNetCDF` (`ContainerNetCDF.cc`) | netCDF, regular lat/lon grids | the header is read once: role of each dimension (latitude, longitude, level, time, other), then one entry per slice |

`containerNetCDF` checks that the coordinates are regular (1% of the step), puts the values from north to
south and from west to east, and encodes them as 32-bit IEEE floats (`grid_ieee`), so that they are not
rounded; the missing value is chosen above the range. The corners of the grid are rounded to the
precision of GRIB 2 (10⁻⁶ degree). What GRIB cannot hold (name of an unknown variable, its units,
levels which are not pressures, no date) goes with the handle (`Handle::extra_t`), and `Loader::load`
puts it in `FieldMetadata`.

`Container::diffExt` gives the field of a file to compare with a field of another one (diff mode); netCDF
files have their own version, on the levels and dates, since the selectors only hold positions in time.

Containers walk their entries by position: the review and diff modes use this to go through a file,
and stop at its end. Each entry is named by a selector unique in the file (the keys of the index,
with `,rank=N` added when two messages would share them). LFI errors come back as codes
(`LLERFA = .FALSE.`), not as aborts.

## Loader (`Loader.cc`)

`Loader::handleFromFile` keeps the most recently used handles: two per vector field, four times
more with interpolation, at least four. Each lookup checks the size, modification time and inode
of the file, and drops what the caches hold for a file changed on disk (containers and handles).

`Loader::load` decodes `values` into floats and fills `FieldMetadata`:

- the range, computed while converting, and the missing value: the one of the message, or of
  `--field[N].missing.*`; a value is then chosen above the range for the GPU;
- the order: north to south and west to east, whatever the scanning mode of the message
  (`Scanning`, algorithms chapter 1);
- the name: `CLNOMA` for FA, else `shortName`; the GRIB 2 parameter and the `paramId` (for the
  preferences);
- the dates: `dataDate`/`dataTime`, and `validityDate`/`validityTime`;
- `uvRelativeToGrid`, the hybrid coefficients `pv` (vertical sections).

The variant that takes a list of paths and a slot (a float) does the **time interpolation** and the
**difference**:

- slot s between files i = ⌊s⌋ and i + 1: v = (1 − b) vᵢ + b vᵢ₊₁ with b = s − i; the date is
  interpolated in the same way;
- difference: v = v₁ − v₂, with the symmetric range [−m, m], m = max (|min|, |max|);
- a point missing in either input is missing in the result;
- the slot and the number of files are checked first ("Slot 0.5 needs 2 files, 1 given").

Vector fields interleave u and v in the list: slot k reads `path[2k]` and `path[2k + 1]`, and the
grids of u and v must be the same. `Loader::uv2nd` turns them into speed and direction, then lets
the geometry correct both (`applyNormScale`, `applyUVangle`, algorithms chapter 1); a point is
missing when u or v is.

Errors are exceptions: `Field::create` prints "Cannot load field : ..." and skips the field, or
stops with `fatal.on`, and the exit status becomes 1.

## Geometries

`Geometry::load` creates the class of the grid (algorithms, chapter 1) and hashes the description of
the grid with MD5: an equal geometry already loaded is shared, so ten fields on one grid are
triangulated once. Geometries owned by the cache only are dropped after each load.

## Packing on the GPU

Scalar values are uploaded as integers of N bits (`scalar.pack.bits`: 8, 16 by default, or 32):

b = 0 for a missing value, b = 1 + round ((2ᴺ − 2)(v − min)/(max − min)) otherwise.

The buffer is a normalised integer attribute, so the shader reads b / (2ᴺ − 1); `unpack.h` gives
back the value, and 0 flags missing points. A field of 6.5 million points takes 13 MB at 16 bits
instead of 26 MB as floats. Heights, vector speeds and directions are packed the same way.

## Observations

`GeoPoints` reads netCDF files with netCDF-C++: the coordinate variables are found by their
`standard_name` (or the names given), times are converted from CF units ("seconds since ..."),
vertical coordinates in Pa or hPa become standard-atmosphere heights, and the selections (time,
level, quality) are applied before anything is sent to the GPU. Winds and station plots are thinned
on the screen when the view changes: one per cell of `thin` pixels, the first in the file.

Text files (geopoints, CSV, JSON, GeoJSON) are recognised by their first characters and turned into a netCDF
dataset in memory (`TextData::Observations`, `NC_DISKLESS`, nothing is written to disk), with a variable for each
column and the CF attributes that `GeoPoints` looks for. The rest of the code sees no difference.

## See also

- User manual, [chapter 2](../user/02-fields.md) and [chapter 7](../user/07-observations.md)
- Study: `share/doc/loading` (`LOADING.pdf`, `FIXES.pdf`)
