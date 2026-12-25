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
