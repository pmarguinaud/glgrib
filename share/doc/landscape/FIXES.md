---
title: "glgrib landscape: fixes"
subtitle: "branch landscape-fixes"
date: 2026-12-26
---

# Summary

This branch fixes the problems of `LANDSCAPE.pdf` that need no decision: G2 to G8 (without the
parts owned by the opengl topic) and G11, with proposals GP2 to GP8. G1 and the BMP reader of G8
are left to the opengl topic, and G9, G10 and the format of the default image (GP9) wait for the
maintainer.
The decisions taken since (G-a, GP11, GP9) are implemented too: see the section
"Decisions G-a, GP11, GP9". The section "Web Mercator precision and image channels"
finishes two items of G11 and G8 that needed no decision. Decisions Q10 (a warning for height
units neither metres nor geopotential) and Q9 (such heights scaled from their minimum) are the
sections "Decision Q10" and "Decision Q9"; decision Q12 (the test orographies in metres) is the last
section.

`tools/check.sh` checks each fix (35 cases in the first pass, 108 now, all passing). `tools/fixfig.sh` makes the
figures below (before: master; after: this branch).

| # | Status | Before | After |
|---|------|---------------------------|---------------------------|
| G1 | left: opengl O6 (BMP rows fixed here too, section "Web Mercator precision and image channels") | rows not a multiple of 4 bytes sheared or crash | unchanged (`GL_UNPACK_ALIGNMENT` is fixed in opengl-fixes) |
| G2 | fixed | `flat.on` and the key P do nothing | `flat.on` removes the relief; default `flat.off`, so `geometry.height.on` alone still draws it |
| G3 | fixed | relief multiplies the map coordinates of plane projections | relief on the globe (`XYZ`) only |
| G4 | fixed | 31 km hole at each pole | own mesh of the whole sphere when there is no `grid.path` |
| G5 | fixed | `GL_REPEAT` everywhere: opposite edge mixed into the borders | clamp in latitude; repeat in longitude only for an image that goes round the Earth |
| G6 | fixed | no mipmaps: speckle (RMS 4.92) | mipmaps, anisotropic filtering, `textureGrad` without the date-line jump (RMS 1.85) |
| G7 | fixed | 214 MB to decode, image read again at each `set --landscape...` | 91 MB; image kept when `path` and `format` do not change. Image format: JPEG (GP9); mesh kept (G-b) |
| G8 | fixed | crashes and aborts | checks, messages; errors leave the landscape off instead of aborting. JPEG: decision GP9. BMP reader of opengl O7, RGB or RGBA from the file: section "Web Mercator precision and image channels" |
| G9 | decided: GP11, done | | |
| G10 | deferred by the maintainer (GP10) | | |
| G11 | fixed | small defects | header renamed, dead code removed, help, paths resolved, height grid loaded once, `fixlandscape` prints the position. Colour marker: decision G-a, done. Web Mercator without float metres: section "Web Mercator precision and image channels" |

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

This list was written after the first pass; it is now up to date (2026-12-25).

- **G1**: `GL_UNPACK_ALIGNMENT` belongs to the opengl topic (O6, done on opengl-fixes). An RGB
  image whose rows are not a multiple of 4 bytes is still sheared on this branch until O6 is
  merged. The BMP reader itself (row padding, 32 bits, header checks: O6/O7) is now on this
  branch too (section "Web Mercator precision and image channels").
- **G10** (data files and licences; GP10): deferred by the maintainer, as the last column of the
  images and the copyright notices. `24000.jpg` (wider than the maximum texture size) is still not
  drawn.
- The shell command `set` does not apply the implication of G-a (`--landscape.color` alone sets
  `uniform.on`); see "Decisions G-a, GP11, GP9".
- The harmonics of the test data (`harmonics/SPEC.*.grb`, `wind+temp/t1198/spectral/*`) have units
  `unknown`: they print the height units warning and are scaled from their minimum (Q9), which is
  the look their tests want. The test orographies (T479, T1798 `Z.grb`) had units `unknown` too;
  they are in metres since decision Q12 (last section).
- Vertical sections keep their own conversion (unknown units taken as metres above sea level, no
  minimum). A height field in unknown units under a wall would be lifted by Q9 while the foot of
  the wall is not; with the test orographies in metres (Q12), `verticalrelief` no longer has this
  offset (it hid about 6 % of the wall).

Done since the first pass, and so no longer left: the colour marker (`uniform.on`, G-a), heights
in metres (GP11), JPEG and the default image format (GP9), the mesh (G-b: the maintainer keeps the
500-row default mesh), Web Mercator in float and RGB/RGBA detection, the warning for unknown height
units (Q10), the scaling from the minimum (Q9) and the units of the test orographies (Q12; last
four sections). Handled
elsewhere: `landscape.on` off then on lost the options; this is fixed for all layers by the lines
topic (N9, on lines-fixes), not on this branch.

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
field was taken as metres (the T479 and T1798 orographies of the tests had unknown units and are in
metres; their units are set since decision Q12); since decision Q10 with a warning, and since decision Q9 as metres above the minimum of
the field (sections "Decision Q10" and "Decision Q9"). This is the conversion of the vertical sections' `heightFactor`, without its error on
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
| `height_scalar` | temperature (218 to 312 K) | 0.2 | 4,000 (13,640 since Q9) |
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
*Since decision Q9 (section "Decision Q9"), such a field is scaled from its minimum again: the harmonics and
`height_scalar` (factor 13,640) look as before GP11.*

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

# Web Mercator precision and image channels

Two items of the first pass needed no decision and were left without a proposal: Web Mercator in
float (G11) and the channels of the image (G8). One commit each; no test image changes.

| Item | Commit | Change |
|---|---|---|
| G11 | `f626a1c7` | Web Mercator texture coordinates from angles relative to the corner of the tiles, constants in double |
| G8 | `16199a3a` | `landscape.format AUTO` (new default): RGB or RGBA from the file; BMP reader of opengl O6/O7 with alpha |

## G11: Web Mercator without float metres

**Before.** `LANDSCAPE.fs` computed `X = a λ` and `Y = a ln tan (π/4 + φ/2)` in metres, then
`X − X0 − IX0 Z` with `X0 = πa` and `IX0 Z` of the order of 2 × 10^7^ m: a float holds these
within 2 m, and the hardware `log` and `tan` add their own error. On a tile of level 18 (a texel
is 0.3 to 0.5 m), the stripes of a test pattern are off a regular grid by 1 to 31 m and the
tile is 10 to 12 m away from its place. The file name was also read with `%5d`, which refuses the
6-digit columns and rows of levels 17 and more.

**After.** The texture coordinates are computed from the angles between the point and the
north-west corner of the tiles (λ0, φ0), which are small near the tiles:

- `Landscape::render` computes, in double, λ0, φ0, the corner on the sphere and the coordinates
  of the corner after the rotation to its meridian. The rotations are given to the shader as a
  cosine and a sine in float; the part of the angle that this rounding loses (`lon0lo`,
  `lat0lo`) is computed in double and subtracted in the shader. The scale factors are
  `N / (2π × number of tiles)`.
- `LANDSCAPE.vs` passes the offset of the point from the corner (`fragmentOffset`): small near
  the tiles, it is interpolated without the rounding of a coordinate close to 1 (0.4 m).
- `LANDSCAPE.fs` adds only small terms to the constants of the corner: `Δλ = atan (y', x')` after
  the rotation to the meridian of the corner, `Δφ` after the rotation to its latitude (written so
  that `r − x0` is computed from the small terms), and
  `Y (φ) − Y (φ0) = 2 atanh (sin (Δφ/2) / cos (φ0 + Δφ/2))`, with series for `atanh` and `sin`
  of small arguments (the hardware `sin` has an absolute error of 10^−7^ and more).
- `sscanf` reads the numbers of the file name with `%d`.

Measured on 256 × 256 tiles of stripes of 16 texels, seen with a field of view of 0.7 tile
(`tools/wmtile.py`): largest distance of the stripe edges from a regular grid, and of the centre
of the tile from the centre of the view.

| Tile | Before: stripes / centre | After: stripes / centre |
|---|---|---|
| level 18, 2.35° E 48.85° N | 1.0 m / not measured | 0.08 m / 1.2 m |
| level 18, 138.6° E 34.9° S | 31.4 m / 12.2 m | 0.12 m / 1.8 m |
| level 18, 120.3° W 70.2° N | 6.7 m / 9.6 m | 0.05 m / 1.0 m |
| level 20, 120.3° W 70.2° N | | 0.01 m / 2.1 m |
| level 15 (3 places) | 0.7 to 2.7 m | 0.3 to 1.1 m (the size of a screen pixel: 1 to 2 m) |

"Before" is the code of `618e71a1` with only `%d` in `sscanf` (the tiles have 6-digit numbers).
The stripes are now right to a fraction of a texel. The centre is still 1 to 2 m away, whatever
the level (2.1 m at level 20): this does not come from the texture coordinates, whose stripes are
regular and of the right width; it is most likely the aim of the camera (`view.lon`, `view.lat`
and the MVP matrix are in float), which all the layers share. It was not studied further.

![Tile of level 18 at 138.6° E 34.9° S, vertical and horizontal stripes: before (top), after (bottom). Field of view 2.6 × 10^−4^ degree.](fig/left_g11_webmercator.png)

`webmercator` differs from the previous render by 2,281 pixels, 0 with fuzz 3 %: sub-texel
shifts at level 6. Whole-Earth tiles (level 0, 1) are drawn as before, the date line included.

## G8: RGB or RGBA from the image file

**Before.** `--landscape.format` (default `RGB`) was the only way to get the alpha channel of a
PNG, and it was ignored for BMP (a 32-bit BMP was even read as 24 bits on this branch; the reader
is fixed by opengl O7).

**After.** `--landscape.format` takes `AUTO` (new default), `RGB` or `RGBA`; help "Channels of the
landscape image : AUTO (from the file) or RGB (no alpha) or RGBA".

- `AUTO` takes the channels from the file. A PNG has alpha when its colour type has an alpha
  channel (grey and alpha, RGBA) or when it has a `tRNS` chunk (palette or transparent colour),
  read from the chunks before the image data (`pngHasAlpha` in `Landscape.cc`). A 32-bit BMP has
  alpha when its alpha mask is `0xff000000` (`BI_BITFIELDS` with a header of 56 bytes or more, as
  ImageMagick writes, or `BI_ALPHABITFIELDS`), or, for `BI_RGB`, when the fourth bytes are not all
  0 (they are reserved, but PIL and others store the alpha there; all 0 is the usual BGRX). A
  24-bit BMP and a JPEG have no alpha.
- An explicit value wins when it can be honoured: `RGB` drops the alpha channel of any image (as
  `RGB` did for PNG; for BMP the alpha is now dropped instead of ignored); `RGBA` keeps the alpha
  of an image that has one. `RGBA` on an image without alpha (24-bit BMP, RGB PNG, JPEG) cannot
  be honoured: the image is drawn opaque, the same picture as `RGB`, without a message.
- The BMP reader (`Bitmap.cc`) is that of opengl-fixes (O6/O7: header checks, row padding,
  32 bits, top-down rows), with an optional format argument: `nullptr` or `GL_RGB` gives RGB (the
  fonts and `--image` are unchanged), `GL_RGBA` gives RGBA, 0 decides from the file and returns
  the format. Merging opengl-fixes and this branch will conflict in `Bitmap.cc`: this branch's
  version is that of opengl-fixes plus the alpha, so it can be taken as is.
- The texture is kept between two `set --landscape...` when `path` and `format` do not change, as
  before.

No test image changes: the tests use RGB PNG, 24-bit BMP and the JPEG, all drawn as before.

## Checks

`tools/check.sh` gains 23 cases (now 77, all passing; same command as above, with the prefix
that holds the JPEG). The images are written in the scratch directory of the checks (`TMPDIR`):

```
## G11 : Web Mercator texture coordinates in double precision
       level 18 at 2.35 48.85 : stripes 0.08 m, centre 1.24 m
ok     level 18 at 2.35 48.85 : stripes within 0.25 m of a regular grid
ok     level 18 at 2.35 48.85 : centre within 3 m of the view
       level 18 at 138.6 -34.9 : stripes 0.12 m, centre 1.76 m
ok     level 18 at 138.6 -34.9 : stripes within 0.25 m of a regular grid
ok     level 18 at 138.6 -34.9 : centre within 3 m of the view
       level 18 at -120.3 70.2 : stripes 0.05 m, centre 1.01 m
ok     level 18 at -120.3 70.2 : stripes within 0.25 m of a regular grid
ok     level 18 at -120.3 70.2 : centre within 3 m of the view
ok     level 20 : stripes within 0.06 m of a regular grid (0.03 m)
ok     level 0, centre lon 0 : yellow, cyan, red, blue
ok     level 0, centre lon 180 : cyan, yellow, blue, red
## G8 : RGB or RGBA from the image file
ok     AUTO : RGB PNG opaque
ok     AUTO : 24-bit BMP opaque, same picture
ok     AUTO : 32-bit BMP, fourth byte 0, opaque
ok     AUTO : RGBA PNG transparent
ok     AUTO : 32-bit BMP with alpha (BI_RGB), same
ok     AUTO : 32-bit BMP with alpha mask (V5), same
ok     AUTO : palette PNG with tRNS, same
ok     AUTO : grey and alpha PNG transparent
ok     RGB : alpha of a PNG dropped
ok     RGB : alpha of a BMP dropped (was ignored)
ok     RGBA : PNG without alpha opaque
ok     RGBA : BMP without alpha opaque
ok     RGBA : PNG with alpha, as AUTO
ok     default format AUTO
```

The G8 images are 256 × 128: the left half red and opaque, the right half blue and transparent
(alpha 0), so that the right half of the globe is black with alpha and blue without.

## Render comparison

All 207 tests rendered with the branch in `merge-render/landscape-left`, compared with
`merge-render/landscape-decisions`. No test failed, no warning. 20 tests differ by at least one
pixel, 10 with fuzz 3 %, all known noise: `mpihalo`, `streammotion` and `ptypefixed` (43 pixels),
and `citylight`, `glob025verticaltke`, `joachim`, `palette_values`, `palette_values_grad`,
`particle_stream`, `precipfixed` by 1 to 8 pixels. Without fuzz only: `webmercator` (2,281 pixels,
above) and 9 tests by 1 to 16 pixels, as from run to run (`isofill_level`, `obstrackaircraft`,
`precipeurope`, `ssmigeopointlatlon`, `ssmigeopoints`, `ssmigeopointspolar`, `stream_eurat01`,
`stream_glob025`, `stream_lambert`).

## Reference images updated

None.

# Decision Q10: warning for unknown height units

The maintainer answered Q10 "warn" (`share/doc/decisions/ANSWERS.md`): with GP11, a height field
whose units are neither metres nor geopotential was taken as metres without a message.

**Change** (`2434bae1`). `warnHeightUnits` (in `FieldMetadata.h`, next to `heightToMetre`) prints,
in the usual form of glgrib's warnings (a line on the standard error starting with `Warning:`):

```
Warning: height field S105TEMPERATURE in units 'K', taken as metres
```

(Since decision Q9, next section: "..., scaled from its minimum".)

The field is named as elsewhere (`getName`: FA name, short name or GRIB2 numbers). Nothing is said
for `m`, `gpm` (geopotential metres) and geopotential (units `m**2 s**-2`, or an FA name containing
`GEOPOTENTIEL`). The height is still taken as metres, so no image changes (until Q9, next section). The warning is printed
once per height field, where it is loaded: the landscape relief (`Landscape.cc`), the height of a
scalar or vector field, its own or from `geometry.height.path` (`FieldPacked::setHeightScale`), and
the height of contours (`FieldContour.cc`, once before the contouring, not per point). A field of
several time steps warns once per step (`tharmonic4`: one per harmonic). The vertical sections keep
their own conversion, which raises an error on unknown units.

## Checks

`tools/check.sh` gains 15 cases (now 92, all passing; same command as above). They use the T479
orography with the units of a temperature (`paramId=130`), a height (`3008`) and a geopotential
(`129`), set with `grib_set`:

```
## Q10 : height fields neither in metres nor geopotential : warning, taken as metres
ok     landscape, units K : one warning
ok     warning names the field and its units
ok     landscape, units unknown : one warning
ok     landscape, units m : no warning
ok     landscape, geopotential : no warning
ok     units K still taken as metres (same image as m)
ok     field as its own height, units K : one warning
ok     field as its own height, units m : no warning
ok     field as its own height, geopotential : none
ok     field, height.path in K : one warning
ok     field in K, height.path in m : no warning
ok     contour, units K : one warning
ok     contour, units m : no warning
ok     contour, geopotential : no warning
ok     contour, units K taken as metres (same as m)
```

With Q9 the two "taken as metres" cases are replaced by the Q9 cases of the next section, and the
warning text checked is the new one.

## Tests that print the warning

All 207 tests rendered in `merge-render/landscape-q10` (prefix with the default JPEG). No test
failed. 11 tests print the warning, all the tests with a height:

| Test | Height field | Units | Warnings |
|---|---|---|---|
| `land_orography`, `orography_height`, `reliefshading`, `verticalrelief` | orography `SFX.ZS` | `unknown` | 1 |
| `contour_height` | orography `SFX.ZS` (contour and raster) | `unknown` | 2 (one per field) |
| `harmonic`, `harmonic_stretch`, `tharmonic2` | harmonic `SPEC.+0008.+0004` | `unknown` | 1 |
| `tharmonic4` | 41 harmonics `SPEC.+0020.-0020` to `+0020` | `unknown` | 41 (one per step) |
| `height_scalar` | temperature `S105TEMPERATURE` | `K` | 1 |
| `height_vector` | wind speed (`S105WIND.U.PHYS`) | `m s**-1` | 1 |

## Render comparison

Compared with `merge-render/landscape-left`: no image changes. 15 tests differ by at least one
pixel, 8 with fuzz 3 %, all known noise: `mpihalo`, `streammotion` and `ptypefixed` (44 pixels), and
`joachim`, `palette_values`, `palette_values_grad`, `precipeurope`, `precipfixed` (1 to 8 pixels
with fuzz 3 %); without fuzz only, `isofill_level`, `obstrackaircraft`, `ssmigeopointlatlon`,
`ssmigeopointspolar`, `stream_eurat01`, `stream_glob025`, `stream_lambert` (1 to 23 pixels).

## Reference images updated

None.

# Decision Q9: heights in other units scaled from their minimum

The maintainer answered Q9 "scale from the minimum for non-heights" (`share/doc/decisions/ANSWERS.md`):
since GP11 a height field is taken in metres with sea level at radius 1, which lifts or sinks a
field that is not a height (a temperature around 300 K, a harmonic between −3.4 and 3.4) as a whole.

**Change** (`a84fb435`). For the fields that get the Q10 warning, whose units are neither metres
(`m`, `gpm`) nor geopotential, glgrib draws

```
radius = 1 + factor × (value − min) / a
```

so their lowest point sits on the sphere and the factor scales only their amplitude. Heights in
metres and geopotential keep `1 + factor × h / a` (sea level at radius 1). `FieldMetadata.h` gains
`isHeightAboveSeaLevel` (the test of the warning) and `heightBase` (0 for a real height, the
minimum otherwise), used everywhere the warning is: the landscape relief (`Landscape.cc`), the
height of scalar and vector fields, their own or from `geometry.height.path`
(`FieldPacked::setHeightScale`: `height_offset` becomes 0 for these fields), and the height of
contours (`FieldContour.cc`). Missing values of these fields are drawn at radius 1. The warning reads

```
Warning: height field S105TEMPERATURE in units 'K', scaled from its minimum
```

and the help of `geometry.height.scale` adds "other units : h = value − minimum". Vertical sections
are unchanged.

**Minimum.** It is the minimum of the field as loaded (`FieldMetadata::valmin`, without missing
values), so it is taken per field and per time step. Between two time steps glgrib loads the
interpolated field and takes its minimum; the minimum of `(1 − b) f₁ + b f₂` is continuous in b,
so an animation with interpolation stays continuous. Without interpolation, each step has its own
minimum: two steps with different minima are drawn each on the sphere (`tharmonic4`, one harmonic
per step, as before GP11).

**Test factors.** The GP11 factors were chosen for an amplitude of 0.2 radius
(`0.2 × a / (max − min)`), so with the minimum on the sphere the tests look as before GP11. Only
`height_scalar` changes: 13,640 (`0.2 × a / (311.9 − 218.5 K)`) instead of 4,000, which was chosen
to keep a 300 K globe in view. The harmonic tests keep 186,000 and 140,000, `height_vector` keeps
42,600 (its minimum, 0.006 m/s, is near 0). `scripts/runtest.pl` and `share/doc/glgrib/HEIGHT.md` follow.

![Before (GP11 and Q10, left) and after Q9 (right): `harmonic` (top) and `height_scalar` (bottom).](fig/q9_heights.png){width=60%}

The test orographies (`Z.grb` of T479 and T1798) had units `unknown`, so they were scaled from
their minimum too (until decision Q12, last section). They were lifted by `factor × (−min) / a`:

| Test | Orography (min) | Factor | Lift (radius) |
|---|---|---|---|
| `land_orography` | T479 (−109.5 m) | 200 | 0.0034 |
| `contour_height` | T479 (−109.5 m) | 50 | 0.0009 |
| `orography_height` | T1798 (−399.5 m) | 50 | 0.0031 |
| `reliefshading`, `verticalrelief` | T1798 (−399.5 m) | 28 | 0.0018 |

The relief itself (its amplitude) does not change.

## Checks

`tools/check.sh` gains 13 Q9 cases and adapts others (now 103, all passing; run with
`PREFIX=<prefix with the JPEG> TMPDIR=<scratch> share/doc/landscape/tools/check.sh`). They use the
T479 orography with the units of a temperature (`ZK.grb`), of a height (`Zm.grb`), and `Zs.grb`,
the orography minus its minimum in metres (written with `grib_get_data` and `grib_filter`, missing
values kept), whose lowest point is at sea level: a field in K must draw as `Zs.grb`.

```
## Q9 : heights neither in metres nor geopotential scaled from their minimum
ok     Z - min in m : minimum 0
ok     landscape, units K : lowest point at radius 1 (as Z - min in m, <= 5 pixels)
ok     landscape, units unknown : same
ok     landscape, constant 300 K : on the sphere (as no relief)
ok     landscape, constant 300 m : above the sphere
ok     landscape, units m : sea level at radius 1 (Z and Z - min differ)
ok     landscape, geopotential : sea level at radius 1 (Z / g and Z - min differ)
ok     field, height.path in K : same as Z - min in m
ok     field, height.path in m : sea level kept (differs)
ok     field as its own height in K : same as Z - min in m (<= 5 pixels)
ok     vector field as its own height (m s**-1) : one warning
ok     contour, height.path in K : same as Z - min in m
ok     contour, height.path in m : sea level kept (differs)
```

`Zs.grb` holds the values rounded to 0.1 mm and packed again, hence a tolerance of 5 pixels (1 and
2 pixels differ). The Q10 cases check the new text ("scaled from its minimum"); their two "taken as
metres" image cases are replaced by the cases above. The GP11 radius cases now use constant fields
in metres (`paramId=3008`): a constant field in unknown units would now lie on the sphere.

## Render comparison

All 207 tests rendered in `merge-render/landscape-q9` (prefix with the default JPEG), compared with
`merge-render/landscape-q10`. No test failed; the same tests print the warning, with the new text.
With fuzz 3 %, 11 tests change, all the tests with a height in units neither metres nor
geopotential:

- `harmonic`, `harmonic_stretch`, `tharmonic2` (300,000 to 328,000 pixels) and `tharmonic4`
  (41 frames, 251,000 to 390,000): the negative part is above the sphere again;
- `height_scalar` (161,200): factor 13,640, the globe at radius 1 to 1.2;
- `land_orography` (82,900), `orography_height` (79,300), `reliefshading` (107,300),
  `verticalrelief` (45,000), `contour_height` (27,800): the lift of the table above;
- `height_vector` (1,009): its minimum wind speed is 0.006 m/s, a lift of 4 × 10⁻⁸ radius; the
  pixels that change are edges of arrows, a rounding effect (the test is stable from run to run).

Compared with the reference images of before GP11 (`b8dd8e7f^`), the harmonic tests differ by 409
to 1,027 pixels with fuzz 3 %, `height_scalar` by 14, `height_vector` by 1,070, `verticalrelief`
by 687 and `reliefshading` by 3,096: they look as before GP11. The orography tests with the
default image differ more (`land_orography` 34,300, `orography_height` 26,200), because the image
is now the JPEG (GP9).

The other differences are known noise: `mpihalo`, `streammotion`, `ptypefixed`,
`palette_values*`, `joachim`, `precipeurope`, `particle_stream` and 1 to 21 pixels without fuzz
(`isofill_level`, `obstrackaircraft`, `precipfixed`, `ssmigeopoint*`, `stream_*`). `particle_latlon`
differs in its 20 frames: it changes from run to run (two runs of the test alone: one identical to
the Q10 render, the other differing from both by 243,000 pixels in the last frame).

## Reference images updated

The 11 tests above (`18f69e47`): `contour_height`, `harmonic`, `harmonic_stretch`,
`height_scalar`, `height_vector`, `land_orography`, `orography_height`, `reliefshading`,
`tharmonic2`, `tharmonic4` (41 frames, `TEST.gif` rebuilt), `verticalrelief`.

# Decision Q12: the test orographies in metres

The maintainer answered Q12 "set the units in the test data (orographies in metres, paramId of
orography)" (`share/doc/decisions/ANSWERS.md`): the orographies of the tests had paramId 0 and
units `unknown`, so since Q10 and Q9 they printed the height units warning and were lifted by
their minimum, and in `verticalrelief` about 6 % of the section wall was under the orography.

**Files changed** (`5f9a232a`). The test files used as a height whose units were neither metres
nor geopotential are the two orographies `SFX.ZS` and the harmonics (table of "Tests that print
the warning", decision Q10). Only the orographies are heights above sea level:

| File | Used as a height by | Before | After |
|---|---|---|---|
| `t479/Z.grb` | `land_orography`, `contour_height` | paramId 0, `unknown`, discipline, category, number 255, hybrid level 0 | paramId 228002 (`orog`, Orography), `m`, discipline 0, category 3, number 5, surface |
| `t1798/Z.grb` | `orography_height`, `reliefshading`, `verticalrelief` | same | same |

The headers were rewritten with `grib_set -s paramId=228002` (ecCodes): the keys of the paramId,
`discipline=0`, `parameterCategory=3`, `parameterNumber=5`, `typeOfFirstFixedSurface=1`, give
`units = m`, which `isHeightAboveSeaLevel` (`FieldMetadata.h`) takes as a height above sea level.
The FA section is kept (`CLNOMA = SFX.ZS`), so glgrib names the field and chooses its palette
(`CLNOMA2OPTIONS` of `glGrib.db`, `topo`) as before. `t1798_3l` and `novalue` use `t1798/Z.grb`
as their grid only. The harmonics (`harmonics/SPEC.*.grb`, `wind+temp/t1198/spectral/*`) are not
heights (values between −3.4 and 3.4): they keep units `unknown`, the warning, and the scaling from
their minimum of Q9, which gives the look of their tests. The other height fields of the tests
have real units (`S105TEMPERATURE` in K, the wind in m s⁻¹) and are not changed.

**Values unchanged.** In each file exactly 4 bytes differ (`cmp -l`): the discipline (octet 7),
the category and number (section 4) and the type of the first fixed surface (105 to 1). Sections
5, 6 and 7 are identical (`md5Section5`, `md5Section6`, `md5Section7`): same packing
(`grid_simple`, 24 bits per value, reference value and scale factors) and same bitmap. The values
decoded by `grib_get_data` (`%.10g`) are identical:

| File | Points | Values (bitmap) | Minimum | Maximum |
|---|---|---|---|---|
| `t479/Z.grb` | 317,732 | 97,555 | −109.5 m | 5,990.33 m |
| `t1798/Z.grb` | 4,299,136 | 1,286,423 | −399.46 m | 6,373.65 m |

`grib_compare` finds no other difference than the keys of the parameter and of the level.

## Tests and reference images

The 7 tests that read these files were rendered with the new data (`renderall.sh`, prefix with
the default JPEG) and compared with the reference images. No test failed and none prints the
warning any more (6 warnings before: one each for `land_orography`, `orography_height`,
`reliefshading`, `verticalrelief`, two for `contour_height`). The old data give the reference
images exactly. With the new data, with fuzz 3 %:

| Test | Pixels changed | Lift removed (radius) |
|---|---|---|
| `land_orography` | 82,939 | 0.0034 |
| `contour_height` | 27,797 | 0.0009 |
| `orography_height` | 79,331 | 0.0031 |
| `reliefshading` | 107,317 | 0.0018 |
| `verticalrelief` | 44,959 | 0.0018 |
| `t1798_3l`, `novalue` | 0 | (grid only) |

The new images are identical to the reference images of before Q9 (`18f69e47^`): the orographies
are drawn as heights above sea level again, `1 + factor × h / a`.

**`verticalrelief`.** The foot of the section wall follows the relief computed by the vertical
section's own conversion (unknown units taken as metres, without minimum), while the orography
field was lifted by 28 × 399.5 m / a = 0.0018 radius: 0.0018 / 0.03 = 6 % of the wall height was hidden.
Measured on the images (pixels that the wall changes, test render against the same render without
`field[1]`, threshold 8 levels): the wall covers 1,545 pixels before and 1,631 after; the 86 pixels
gained (5.3 %) are the foot of the wall, all along the section, and no pixel is lost.

![`verticalrelief`, crop around the wall: before Q12 (top), after (middle), after with the wall pixels hidden before in magenta (bottom).](fig/q12_verticalrelief.png){width=50%}

## Reference images updated

The 5 tests above (`108ae57c`): `contour_height`, `land_orography`, `orography_height`,
`reliefshading`, `verticalrelief`.

## Checks

`tools/check.sh` now has 108 cases, all passing (same command as for Q9). The Q10 and Q9 cases
that used the orography as a field in unknown units now take `Zu.grb`, made at check time in
`TMPDIR` from `t479/Z.grb` with
`grib_set -s discipline=255,parameterCategory=255,parameterNumber=255,typeOfFirstFixedSurface=105`
(the file of before Q12, byte for byte); no file is added to the test data. New cases:

```
ok     landscape, test orography (m since Q12) : none
## Q12 : units of the test orographies
ok     t479/Z.grb : orography in m
ok     t1798/Z.grb : orography in m
ok     t479/Z.grb with units unknown : the file before Q12 (4 bytes differ)
ok     landscape, test orography in m : sea level at radius 1 (as units m)
```
