---
title: "glgrib landscape: fixes"
subtitle: "branch landscape-fixes"
date: 2026-12-25
---

# Summary

This branch fixes the problems of `LANDSCAPE.pdf` that need no decision: G2 to G8 (without the
parts owned by the opengl topic) and G11, with proposals GP2 to GP8. G1 and the BMP reader of G8
are left to the opengl topic, and G9, G10 and the format of the default image (GP9) wait for the
maintainer.
The decisions taken since (G-a, GP11, GP9) are implemented too: see the last section,
"Decisions G-a, GP11, GP9".

`tools/check.sh` checks each fix (35 cases, all passing). `tools/fixfig.sh` makes the
figures below (before: master; after: this branch).

| # | Status | Before | After |
|---|------|---------------------------|---------------------------|
| G1 | left: opengl O6 | rows not a multiple of 4 bytes sheared or crash | unchanged (`GL_UNPACK_ALIGNMENT` is fixed in opengl-fixes) |
| G2 | fixed | `flat.on` and the key P do nothing | `flat.on` removes the relief; default `flat.off`, so `geometry.height.on` alone still draws it |
| G3 | fixed | relief multiplies the map coordinates of plane projections | relief on the globe (`XYZ`) only |
| G4 | fixed | 31 km hole at each pole | own mesh of the whole sphere when there is no `grid.path` |
| G5 | fixed | `GL_REPEAT` everywhere: opposite edge mixed into the borders | clamp in latitude; repeat in longitude only for an image that goes round the Earth |
| G6 | fixed | no mipmaps: speckle (RMS 4.92) | mipmaps, anisotropic filtering, `textureGrad` without the date-line jump (RMS 1.85) |
| G7 | fixed in part | 214 MB to decode, image read again at each `set --landscape...` | 91 MB; image kept when `path` and `format` do not change. Mesh size and image format: left (see below) |
| G8 | fixed in part | crashes and aborts | checks, messages; errors leave the landscape off instead of aborting. BMP reader: opengl O7; JPEG: decision GP9 |
| G9 | left: decision GP11 | | |
| G10 | left: decision GP10 | | |
| G11 | fixed in part | small defects | header renamed, dead code removed, help, paths resolved, height grid loaded once, `fixlandscape` prints the position. Colour marker and float Web Mercator left (see below) |

# Changes

## Relief: `flat.on` and plane projections (G2, G3; GP2)

`LANDSCAPE.vs` multiplies the position by `1 + height` only when `proj == XYZ` and `! isflat`,
as `SCALAR.vs` does for the projection. The default of `--landscape.flat.on` becomes off, so that
`--landscape.geometry.height.on` alone draws the relief as before, and `flat.on` (or the key P)
removes it. Its help says "Make Earth flat (no relief)". The test `land_orography` keeps its
`--landscape.flat.off`, now redundant.

![LATLON over the Himalaya with the relief of land_orography and the coastlines: master (left), this branch (right). The relief no longer moves the map.](fig/fix_g3.png)

## Poles (G4; GP3)

With no `grid.path` (and no relief), `Landscape::setupMesh` builds a mesh of its own instead of
the Gaussian grid of `Geometry`: `grid.number_of_latitudes` rows (500) at regular latitudes, with
`2 N cos (lat)` points each but at least one per degree, and a row at ±(90° − 10⁻⁴°) on each
side with as many points as its neighbour, so that the longitude stays defined in `LATLON` and
`MERCATOR`. Two rows are joined by walking along both and advancing on the one whose next point
has the smaller longitude. The mesh has 340,008 points, about as many as the Gaussian grid
(318,692): I did not take the 1° mesh of GP3, because the per-pixel lookup is exact only along
the edges of the triangles in `MERCATOR` and in the polar projections (the map coordinates are
not linear in latitude). With 1° triangles, the image would move by up to 670 m against the
coastlines at 70°N in `MERCATOR` (Δφ²/8 · tan φ), 87 m with 500 rows. With `grid.path`, the grid
of the file is kept: there the hole is the edge of the domain.

![North Pole: XYZ at 89.9°N, and POLAR_NORTH in wireframe with a plain colour; master (two left), this branch (two right).](fig/fix_g4.png)

## Texture edges (G5; GP4)

`OpenGLTexture::setWrap` sets the wrap modes. `Landscape::setWrap` uses `GL_CLAMP_TO_EDGE` in
latitude, and in longitude `GL_REPEAT` only for a `LONLAT` image that spans 360° (or Web Mercator
tiles that span all the columns of their level), else `GL_CLAMP_TO_EDGE`. It is called again when
`fixlandscape` moves the image. The world image is unchanged.

![A 4 × 2 image on 0–40°E, 0–20°N: master (left), this branch (right): no purple bands, no light band at the top.](fig/fix_g5.png)

## Mipmaps (G6; GP5)

`OpenGLTexture::generateMipmap` builds the mipmaps, filters with `GL_LINEAR_MIPMAP_LINEAR`, and
turns on anisotropic filtering (up to 16) when the driver has `GL_EXT_texture_filter_anisotropic`
or `GL_ARB_texture_filter_anisotropic`. Without it, the image was blurred along the limb of the
globe, where the texture is seen at a grazing angle. `LANDSCAPE.fs` looks up the texture with
`textureGrad`: the derivative in `s` is the smaller of those of `s` and `fract (s + 0.5)`, so that
the jump of `s` from 1 to 0 at the date line (and at the edge of whole-world tiles) does not select
the coarsest level along a line of pixels. The derivatives are taken before the `discard` of the
pixels outside the image. GPU memory grows by a third (122 to 163 MB for the default image).
On this driver the jump gives no visible line even without the `fract` term (the world image
rolled by 180° and placed on 0–360°E, so that its edge crosses Africa, differs by 1 level on 88
pixels without it); the term is kept as a guard for other drivers. `check.sh` compares that rolled
image with the normal one.

Against a 4 × 4 supersampled render of the default globe, the RMS difference goes from 4.92 to
1.85, and the pixels off by more than 16 levels from 2.4 % to 0.3 %.

![Sahara on an 800-pixel globe, enlarged 3 times: master (left), this branch (middle), supersampled 4 × 4 (right).](fig/fix_g6.png)

## Loading (G7; GP6, first two items)

- `ReadPng` lets libpng produce RGB (`png_set_strip_alpha`) or RGBA (filler) directly, and decodes
  the rows bottom-up into the final buffer: no RGBA copy. Decoding the default image peaks at
  91 MB instead of 214 MB, in the same time (that of zlib); the start of glgrib with the default image peaks at 165 MB
  instead of 291 MB. Fonts use the same reader and are unchanged.
- `Scene::setLandscapeOptions` hands the current image (`Landscape::image_t`: resolved path,
  format, texture) to the new setup, which keeps the texture when `path` and `format` have not
  changed. A batch file with four `set --landscape...` (scale, wireframe, position) reads the
  image once (`check.sh`, with `strace`); one with three of them runs in 0.70 s instead of 2.40 s.

## Checks and errors (G8; GP7)

- `geometry.height.on` without `geometry.height.path`: message instead of a crash.
- `grid.path` defaults to `geometry.height.path`, so the relief no longer needs both options.
- `endsWith` handles paths shorter than the extension, and compares without case: `WHITE.PNG` is
  read.
- The Web Mercator file name is parsed once, in `setup`; a name that does not give the 5 numbers
  (or gives inconsistent ones) is an error, instead of uninitialised tile numbers.
- `lon1 == lon2` or `lat1 == lat2` is an error; a constant height field gives no relief instead of
  a division by zero.
- `Scene::setLandscapeOptions` catches the errors: glgrib prints `Cannot load landscape : ...`
  and goes on without landscape, as for the fields. Missing files, unknown formats (JPEG among
  them), images too large for a texture, bad names all end this way, with exit status 0.

## Code (G11; GP8)

- `LandScape.h` and `LandScape.cc` are renamed `Landscape.h` and `Landscape.cc` (makefile, CMake).
- `LANDSCAPE.fs`: unused `IX`, `IY` removed; `PI` replaced by `pi` of `formulas.h`; defaults of
  `lonA`... in radians; `getColorLATLON` renamed `getColorLONLAT`; the "obscure" comment removed.
- Help of `path`: "Path to landscape image (PNG or BMP)".
- The height grid is not loaded a second time when it is the grid of the landscape.
- `grid.path` and `geometry.height.path` are resolved like `path` (`Resolve`).
- `fixlandscape` prints the position after each move, as options:
  `Landscape position : --landscape.lonlat.position-{ --lon1 ... }-`.

# Checks

`tools/check.sh` (run from the top of the tree after the build) prints one line per case:

```
## G2 : flat.on
ok     flat.on draws no relief
ok     flat.off draws the relief
ok     default (flat.off) draws the relief
## G3 : no relief in plane projections
ok     LATLON : relief changes nothing
ok     MERCATOR : relief changes nothing
ok     POLAR_NORTH : relief changes nothing
## G4 : poles covered
ok     LATLON : landscape up to the clip (89.9 N)
ok     pole, --view.lat 90 : no black pixel
ok     pole, --view.lat -90 : no black pixel
ok     pole, --view.lat 90 --view.projection POLAR_NORTH : no black pixel
ok     pole, --view.lat -90 --view.projection POLAR_SOUTH : no black pixel
## G5 : texture edges
ok     left edge red, right edge blue
## G6 : mipmaps
ok     RMS against a 4x4 supersampled render < 2.5 (master 4.92)
ok     image edge across Africa : same picture (max difference <= 4)
## G7 : cost of the image
ok     decoding of the default image : peak RSS < 120 MB (master 214)
ok     shell : 4 set --landscape..., image read once
## G8 : checks
ok     height.on without height.path : exit 0
ok     height.on without height.path : message
ok     height.path without grid.path : relief
ok     path shorter than .png : exit 0
ok     path shorter than .png : message
ok     WHITE.PNG read like white.png
ok     JPEG : exit 0
ok     JPEG : message
ok     WEBMERCATOR, bad file name : exit 0
ok     WEBMERCATOR, bad file name : message
ok     lon1 = lon2 : message
ok     lat1 = lat2 : message
ok     constant height field : no relief, no NaN
ok     missing grid file : exit 0
ok     missing grid file : message
## G11 : code
ok     header Landscape.h
ok     LANDSCAPE.fs : no IX, IY, PI, getColorLATLON
ok     help of path
ok     grid.path and height.path resolved like path

0 failure(s)
```

# Render comparison

All 207 tests rendered with the branch (`renderall.sh`), compared with the master render
(`options-fixes`): no test failed, no warning. 85 tests differ by at least one pixel, 72 with
`-fuzz 3%`. All of them show the landscape, except `mpihalo` (known noise).

| Tests | Pixels (AE / with fuzz 3 %) | Cause |
|---|---|---|
| 57 tests that show the world image or the Web Mercator tiles (list below) | 218 to 413,181 / 11 to 95,435 | mipmaps (G6): the texture is filtered; differences spread over the land, at the scale of the texels |
| 13 more tests with the world image, seen enlarged or small: `cities`, `cities_proportional`, `cities_sdf`, `contour_missing`, `guyane`, `isofilllambert`, `isofill_level`, `obspick`, `obspickheight`, `obsstation`, `text_overlap`, `stream_eurat01`, `stream_lambert` | 20 to 18,554 / 0 | mipmaps, below 3 % (last two: known noise) |
| `contour1`, `contour2`, `contour3` (`black.bmp`), `contour_diff`, `joachim`, `precipeurope`, `precipfixed` (`--landscape.color`) | 1 to 6 / 1 to 4 | new mesh (G4): single pixels along the limb of the globe |
| `particle_glob025`, `particle_t1198c22`, `stream_t1198c22`, `stream_glob025`, `particle_stream` (`white.bmp`/`.png`) | 1 to 30 | new mesh: `particle_glob025` gains the North Pole at the top of the globe (was the polar hole); the others are known noise |
| `ptypefixed`, `streammotion`, `mpihalo` | | known noise |

`webmercator` changes by mipmaps only (the tiles span 8 of the 64 columns of level 6: clamped
wrap, no visible change at the edges). `land_orography` changes by mipmaps only: the relief is the
same, since the test passes `flat.off`, now the default.

# Reference images updated

The frames of the 57 tests of the first row above were copied from the branch render over
`share/doc/glgrib/samples/<test>/TEST_*.png`; `TEST.gif` was rebuilt for `citylight`, `offscreen`
and `travelling` (`citylight` and `travelling` have only the GIF). `obsheightwind`, `ptypenearest`
and `vector_missing_v` (11 to 45 pixels with fuzz) are included: their change is that of the
mipmaps. Tests:

`background`, `bw`, `cities_collision`, `citylight`, `colorbar`, `contourlabels`, `contourlabels2`, `debug`, `eurat01`, `glob025verticaltke`, `grid_labels`, `image`, `isofilllatlon`, `land_orography`, `landscape_eurat01`, `mapscale`, `mercator`, `novalue`, `obsheightwind`, `obsomb`, `obsomb500`, `obsstationthin`, `obstrackaircraft`, `obstrackbuoy`, `obstrackgnssro`, `obstracksonde`, `offscreen`, `optionsfile`, `orography_height`, `palette_values`, `palette_values_grad`, `points_scalar_rot`, `ptypenearest`, `select_grib`, `shell`, `small`, `ssmigeopointlatlon`, `ssmigeopoints`, `ssmigeopointspolar`, `t1198_3l`, `t1798_3l`, `tempvertical1`, `tempvertical2`, `tempvertical4`, `text`, `text_sdf`, `tickslabels`, `title`, `travelling`, `vector_glob25`, `vector_missing_v`, `vector_t1798`, `verticaltkelevel`, `webmercator`, `wind_arp`, `wind_glob25`, `wind_t1798`.

# What is left

- **G1, G8 (BMP reader)**: opengl topic (O6, O7). The 7999-pixel image and the quarter
  `24000-180-090` no longer crash here, but only because the decoded buffer is now allocated
  differently: the rows are still read with the wrong alignment until O6 is merged.
- **G7**: the default image format and size (GP9) are a decision. The mesh is not made coarser
  (GP6, third item) for the reason given in G4; a coarser mesh would cost accuracy in `MERCATOR`
  and the polar projections, which is a trade-off for the maintainer.
- **G8**: `format RGBA` is still ignored for BMP, and a PNG with alpha still needs `format RGBA`
  (no proposal in the report). The colour `#00000000` is still the "no colour" marker (G11 below).
- **G9** (relief in metres, shading; GP11) and **G10** (data files and licences; GP10): decisions.
- **G11**: the separate boolean for "use the colour" needs a new option (its name and the
  meaning of `--landscape.color` alone are an interface choice), so it is left with the
  decisions. Web Mercator still computes metres in float (about 1 m; levels above 15 would need
  double precision); the report makes no proposal for it.
- The landscape still returns early when `on` is off, before keeping the options (`off` then `on`
  loses them): fixed for all layers by the lines topic (N9).

# Decisions G-a, GP11, GP9

The maintainer decided G-a, GP11 and GP9 (b) on 2026-12-25 (`share/doc/decisions/ANSWERS.md`).
One commit each, followed by its reference images:

| Decision | Commit | Change |
|---|---|---|
| G-a | `f4d626b9` | `--landscape.uniform.on`: draw the landscape in `--landscape.color` instead of the image |
| GP11 | `a0a785f5`, references `b8dd8e7f` | `geometry.height.scale` is an exaggeration factor of heights in metres, for the landscape and every field; shading of the landscape relief |
| GP9 | `8bc1d9d3`, references `31c945a3` | JPEG reading (libjpeg-turbo); the default image is `Whole_world_-_land_and_oceans_08000.jpg` |

## G-a: `--landscape.uniform.on`

New boolean `--landscape.uniform.on` (default off; help "Draw the landscape in landscape.color
instead of the image (implied by landscape.color)"). `Landscape.cc` tests this option, in the
three places where it tested `color == #00000000`: the Web Mercator file name check, the image
loading and the drawing. `#00000000` is now an ordinary colour (transparent black).

For compatibility, `--landscape.color` given alone still draws the colour: `Options::parse` sets
`landscape.uniform.on` when `--landscape.color` is on the command line and
`--landscape.uniform.on`/`.off` is not. `--landscape.color red --landscape.uniform.off` draws the
image. The implication is made only for the command line (and option files read by it), not for
the shell command `set`: there, `set --landscape.color ...` alone changes the colour, and
`--landscape.uniform.on` must be given too. No test image changes: the 12 tests that use
`--landscape.color` (`contour_diff`, `joachim`, `precipeurope`, `windaustralia`, ...) draw the
same pictures.

## GP11: heights in metres, relief shading

**Formula.** A point at height h is drawn at radius `1 + scale × h / a`, with a = 6,371,229 m
and h in metres. `heightToMetre` (in `FieldMetadata.h`) converts the height field: geopotential
(units `m**2 s**-2`, or an FA name containing `GEOPOTENTIEL`) is divided by g = 9.80665; any other
field is taken as metres (the T479 and T1798 orographies of the tests have unknown units and are in
metres). This is the conversion of the vertical sections' `heightFactor`, without its error on
unknown units, since a height field of any units must still draw. Sea level (h = 0) is radius 1,
missing values are drawn at sea level, and two layers with relief agree whatever their extremes.

**Where.**

- Landscape: `Landscape.cc` stores `scale × h / a` per vertex (the former code divided by the
  range of the field and set a constant field flat).
- Scalar and vector fields: the height is still packed on 8 or 16 bits between its minimum and its
  maximum; `FieldPacked::setHeightScale` gives the shaders `height_offset = scale × hmin / a` and
  `height_scale = scale × (hmax − hmin) / a`, and `SCALAR.vs`, `SCALAR_POINTS.vs` and `VECTOR.vs`
  draw `1 + height_offset + height_scale × packed`. A field used as its own height
  (`geometry.height.on` without `path`) is converted in the same way.
- Contours: `FieldContour.cc` stores the height of each contour point in metres and gives
  `linevertex.h` `height_scale = scale / a`.
- Vertical sections: the relief under a wall uses the same formula (`exaggeration = scale`, no
  more `hmin` base), so the bottom of a wall stays on a field drawn with the same factor.

**Default factor: 50.** The former default 0.05 lifted the highest point of the field 0.05 Earth
radius above its lowest point. On the T479 orography of the tests (−109.5 m to 5,990 m, range
6,100 m), keeping that look needs `0.05 × a / 6,100 = 52`; on the T1798 orography (−399 m to
6,374 m), `0.05 × a / 6,773 = 47`. 50 is in between: the summit of the Himalaya in T479 is at
`50 × 5,990 / a = 0.047` (was 0.05), a 1,000 m plateau at 0.0078.

**Tests.** The tests that give a factor were converted with `new = old × a / (hmax − hmin)` of
their height field, so that the relief keeps its amplitude:

| Test | Height field (range) | Old | New |
|---|---|---|---|
| `land_orography` | T479 orography (6,100 m) | 0.2 | 200 |
| `harmonic`, `harmonic_stretch`, `tharmonic2` | spherical harmonic (−3.42 to 3.42) | 0.2 | 186,000 |
| `tharmonic4` | 41 harmonics (ranges 6.8 to 9) | 0.2 | 140,000 |
| `height_vector` | wind speed (0 to 29.9 m/s) | 0.2 | 42,600 |
| `height_scalar` | temperature (218 to 312 K) | 0.2 | 4,000 |
| `reliefshading`, `verticalrelief` | T1798 orography (6,773 m) | 0.03 | 28 |

`contour_height` and `orography_height` use the default. The documentation pages generated by
`runtest.pl` (`README.md`, `GLGRIB.md`, `HEIGHT.md`, `LANDSCAPE.md`, `SPECTRAL.md`,
`VERTICAL.md`) and `scripts/graphics/spectral.sh` follow.

A height that is not a height above sea level now keeps its offset. A harmonic goes below the
sphere where it is negative: the shape is the same, but the globe looks smaller (`harmonic`). A
temperature of 300 K with the factor of the old amplitude (13,640) would lift the whole globe to
radius 1.5 to 1.7, out of the view of `height_scalar`. So that test uses 4,000 (radius 1.137 to
1.196, about the old outer size, with relief 0.059 instead of 0.2). With metres, `height.on` on a
field that is not a height is mostly a curiosity.

**Shading.** With `--scene.light.on`, `LANDSCAPE.fs` lights the relief with the normal of the
displaced surface (`reliefNormal`, from the screen derivatives of the position). This is the
function the fields use for `reliefLight`; it moves from `enlight.h` to a new `relief.h` that
both include. It is on when the light, `geometry.height.on` and the relief (not `flat.on`) are.

![T479 relief, factor 100, over Asia: no light (left), `--scene.light.on` with the relief shading (right).](fig/gp11_shading.png)

## GP9: JPEG images

**Reader.** `src/glGrib/Jpeg.cc` (`include/glGrib/Jpeg.h`): `ReadJpeg` decodes with libjpeg(-turbo)
into RGB rows, bottom-up as `ReadPng` does. A libjpeg error longjmps back and becomes an exception
("Failed decoding JPEG image ..."); a truncated file draws with a warning ("Premature end of JPEG
file"), no crash. `IsJpeg` tests the magic number `FF D8 FF`. `Landscape.cc` reads a JPEG when the
path ends in `.jpg` or `.jpeg` (or `.JPG`) or the file starts with the magic number; `format RGBA`
is ignored for JPEG (no alpha), as for BMP. An image wider or taller than `GL_MAX_TEXTURE_SIZE` is
refused from its header, before decoding. `Whole_world_-_land_and_oceans_24000.jpg` (24000 ×
12000; the maximum here is 16384) gives "Cannot load landscape : Image is too large to be used as
a texture (24000x12000, maximum 16384)" in 0.1 s, and the landscape stays off. Drawing it would
need a smaller copy or several textures: not done (see GP10 for these files).

**Build.** `makefile.inc` (`-ljpeg`), `CMakeLists.txt` (`find_package (JPEG REQUIRED)`),
`src/glGrib/CMakeLists.txt` (`Jpeg.cc`, `JPEG::JPEG`), `src/glGrib/makefile` (`Jpeg.o`),
`packaging/debian/control` (`libjpeg-dev`; Debian's `libjpeg-dev` is libjpeg-turbo) and the list
of packages in `BUILD.md`. The help of `landscape.path` says "JPEG, PNG or BMP".

**Default image.** `Whole_world_-_land_and_oceans_08000.png` converted by ImageMagick:
`convert ... -strip -quality 92 -sampling-factor 4:2:0`. It is 4.8 MB instead of 22 MB, with a
PSNR of 40.3 dB against the PNG. The default `landscape.path` becomes
`landscape/Whole_world_-_land_and_oceans_08000.jpg`; the PNG stays in the tree, and
`--landscape.path landscape/Whole_world_-_land_and_oceans_08000.png` still reads it.

| Default landscape, 1 frame offscreen | Run | Peak RSS |
|---|---|---|
| no landscape | 0.10 s | 87 MB |
| PNG (before) | 0.70 s | 170 MB |
| JPEG (after) | 0.46 s | 170 MB |

So the image costs 0.36 s instead of 0.60 s (median of 3 runs). The memory is the same, since the
decoded buffer (96 MB) is the peak in both cases. This is slower than the "about 0.2 s" of the
report: the rest is the copy to the texture and the mipmaps.

![`obspickheight` (field of view 3°), crop: PNG (left), JPEG (right).](fig/gp9_jpeg.png)

**The data file and the work tree.** In the work tree of this branch, `share/glgrib/landscape` is
a symbolic link to the data directory of another work tree, which must not be modified. The JPEG
was therefore written in a scratch directory. It was added to the branch with
`git update-index --add --cacheinfo 100644,$(git hash-object -w FILE),share/glgrib/landscape/Whole_world_-_land_and_oceans_08000.jpg`,
so the commit holds the file, and a checkout of the branch elsewhere has it at its place. For the
checks and the renders, glgrib found it through `GLGRIB_PREFIX`: `Resolve` looks for
`$GLGRIB_PREFIX/share/glgrib/<file>` before the installation directory. That prefix was a scratch
directory whose `share/glgrib` has a symbolic link to every entry of the tree's `share/glgrib`
except `landscape`. Its `landscape` holds a link to each file of the real directory, plus the JPEG.
`tools/common.sh` takes such a prefix from `PREFIX` (default: the tree itself), so in a normal
checkout `tools/check.sh` needs nothing.

## Checks

`tools/check.sh` gains 19 cases (now 54, all passing; run with
`PREFIX=<prefix with the JPEG> share/doc/landscape/tools/check.sh` in this work tree):

```
## G-a : landscape.uniform.on
ok     color alone implies uniform.on
ok     uniform.on draws in the colour
ok     color with uniform.off draws the image
ok     uniform.on with #00000000 is uniform
## GP11 : height.scale is an exaggeration factor of heights in metres
ok     sea level (h = 0) at radius 1
ok     radius 1.1 for h = a / 1000, factor 100
ok     a field and the landscape agree
ok     relief shading visible (roughness x 5)
ok     default factor 50
## GP9 : JPEG images
ok     default path is the JPEG
ok     help of path mentions JPEG
ok     JPEG file : 8000x4000
ok     PNG and JPEG images close (mean < 3, 99th percentile < 20)
ok     JPEG recognized by its magic number
ok     small JPEG drawn
ok     24000.jpg : clear error message
ok     24000.jpg : refused before decoding (< 2 s)
ok     corrupted JPEG : error, no crash
       run time : PNG 0.69 s, JPEG 0.46 s
ok     JPEG loads faster than PNG
```

The radius checks use constant height fields (0 m and a / 1000 m, made with `grib_set`) on a white
uniform landscape. Sea level matches the flat sphere pixel for pixel. With factor 100 the disc is
1.1033 times wider, as the perspective from distance 6 gives
(`tan (asin (1.1 / 6)) / tan (asin (1 / 6))`). A scalar field with the same height and factor has
the same disc within one pixel. Six earlier checks were adapted:

- the three relief options use factor 200, not 0.2;
- the constant height field check uses `height.scale 0`, since a constant 100 m is now a small
  lift;
- the 24000.jpg message is now "too large";
- the date-line check and the "image read once" check name the PNG and the JPEG explicitly.

## Render comparison

All 207 tests rendered with the branch (default JPEG through the prefix above) in
`merge-render/landscape-decisions`, compared with `merge-render/landscape-fixes`. No test failed,
no warning. A render after GP11 alone (`merge-render/landscape-gp11`) separates the two decisions.

- **G-a**: no change. `precipeurope`, `precipfixed` and `joachim` (`--landscape.color`) differ by
  1 to 3 pixels, as they do from run to run.
- **GP11**: the 11 tests with height change. `land_orography` (103,315 pixels with fuzz 3 %):
  factor 200 instead of 0.2 of the range, and sea level at radius 1 instead of the lowest point.
  `orography_height` (72,668), `contour_height` (33,984), `reliefshading` (108,875) and
  `verticalrelief` (45,891): same reasons. `harmonic`, `harmonic_stretch`, `tharmonic2` and
  `tharmonic4` (300,000 to 353,000): the negative part goes below the sphere. `height_scalar`
  (161,220): the new factor. `height_vector` (448): almost unchanged, since the wind speed starts
  at 0. The others (`mpihalo`, `streammotion`, `ptypefixed`, `palette_values*`, `citylight`,
  `particle_stream` and 1-pixel cases) are known noise.
- **GP9**: 80 tests differ from the GP11 render, 73 with fuzz 3 %. All of them show the default
  world image, except `mpihalo`, `streammotion`, `ptypefixed` and `particle_stream` (noise) and
  `joachim`, `precipeurope` and `precipfixed` (uniform colour, 2 pixels). With fuzz, the changes
  range from 1 pixel (globe seen from afar, e.g. `t1798_3l`) to 69,692 (`obspickheight`, field of
  view 3°, where JPEG noise spreads over the enlarged land). The pictures look the same (figure
  above).

## Reference images updated

- GP11 (`b8dd8e7f`): `land_orography`, `harmonic`, `harmonic_stretch`, `tharmonic2`, `tharmonic4`
  (41 frames and `TEST.gif`), `contour_height`, `orography_height`, `height_vector`,
  `height_scalar`, `reliefshading`, `verticalrelief`.
- GP9 (`31c945a3`): the 67 tests with the default image that differ with fuzz 3 % (the
  `citylight`, `offscreen` and `travelling` GIFs rebuilt). The noisy tests that show the image
  (`palette_values`, `palette_values_grad`, `citylight`, `ssmigeopoint*`, `stream_*`) are included:
  their change is the JPEG. The tests: `background`, `bw`, `cities`, `cities_collision`, `cities_proportional`, `cities_sdf`, `citylight`, `colorbar`, `contourlabels`, `contourlabels2`, `contour_missing`, `dashed1`, `dashed2`, `dashed3`, `debug`, `eurat01`, `glob025verticaltke`, `grid_labels`, `guyane`, `image`, `isofilllambert`, `isofilllatlon`, `land_orography`, `landscape_eurat01`, `mapscale`, `mercator`, `novalue`, `obsheightwind`, `obsomb`, `obsomb500`, `obspick`, `obspickheight`, `obsstation`, `obsstationthin`, `obstrackaircraft`, `obstrackbuoy`, `obstrackgnssro`, `obstracksonde`, `offscreen`, `optionsfile`, `orography_height`, `palette_values`, `palette_values_grad`, `points_scalar_rot`, `ptypenearest`, `select_grib`, `shell`, `ssmigeopoints`, `ssmigeopointspolar`, `t1198_3l`, `t1798_3l`, `tempvertical1`, `tempvertical2`, `tempvertical4`, `text`, `text_overlap`, `text_sdf`, `tickslabels`, `title`, `travelling`, `vector_glob25`, `vector_missing_v`, `vector_t1798`, `verticaltkelevel`, `wind_arp`, `wind_glob25`, `wind_t1798`.

## Left

- The CMake build was checked (configure and build in a scratch directory: libjpeg found,
  `Jpeg.cc` built, exit 0); no Debian package was built.
- `24000.jpg` is still not drawn (wider than the maximum texture size); it is part of GP10.
- G-a's implication is not made for the shell `set` command (see above).
