---
title: "glgrib landscape: technical documentation and proposals"
subtitle: "master (18049ab8)"
date: 2026-12-24
---

# Summary

The landscape is the picture of the Earth drawn under the fields. `glGrib::Landscape`
(`include/glGrib/LandScape.h`, 51 lines; `src/glGrib/LandScape.cc`, 192 lines; shaders
`LANDSCAPE.vs`, `LANDSCAPE.fs` and the interface block `LANDSCAPE_VS.h`) loads one image (PNG or
BMP) into an OpenGL texture. It draws a triangle mesh of the sphere, and the fragment shader looks
up the colour of each pixel from its longitude and latitude. The image can be a lon/lat image
(`LONLAT`, any rectangle of longitudes and latitudes) or a set of Web Mercator tiles
(`WEBMERCATOR`). The mesh is a Gaussian grid of 500 latitudes by default, or the grid of a GRIB
file. Options give a plain colour instead of the image, a relief taken from a field, a scale and a
wireframe mode.

The design is simple and right in the main: the lookup is done per pixel, so the image is placed
correctly in every display projection, across the date line and with the Schmidt zoom. I checked
the placement against the coastlines in the five projections, at the poles, at the date line and
at fields of view down to 0.15°. The weaknesses are around it:

- images whose width is not a multiple of 4 are sheared or crash glgrib;
- the relief option is half broken: `flat.on` does nothing, and plane projections are distorted;
- the mesh leaves a hole of 31 km at each pole;
- several inputs crash glgrib instead of giving a message;
- the default image costs 0.7 s and 190 MB at each start, in 70 of the 207 tests;
- the data directory holds 366 MB, mostly unused, without a correct licence entry.

Part 1 documents the code. Part 2 lists the problems; each one is reproduced by `tools/run.sh`
(output in `tools/run.out`) or by `tools/render.sh` (figures), on master. Part 3 proposes fixes,
in two groups: fixes that need no decision, and decisions for the maintainer.

| # | Problem | Severity | Effort | Decision |
|---|---------------------------------|------|------|------|
| G1 | RGB images whose width is not a multiple of 4 are sheared (2001 px wide) or crash glgrib (7999 px, and the shipped tile `24000-180-090`, 5995 px): `GL_UNPACK_ALIGNMENT` is left at 4 | high | trivial | no |
| G2 | `--landscape.flat.on` and the key P have no effect: the relief is always drawn when `geometry.height.on` is set | medium | small | no |
| G3 | Relief in `LATLON`, `MERCATOR` and the polar projections multiplies the map coordinates: the map is distorted by several degrees | medium | trivial | no |
| G4 | Hole at each pole: the mesh stops at the first Gaussian latitude, 89.72° (radius 31 km, a black hexagon) | medium | medium | no |
| G5 | Texture edges: `GL_REPEAT` in both directions mixes the opposite edge into every border of a partial image | low | small | no |
| G6 | No mipmaps: the image is minified 5 times on an 800-pixel globe, with speckle (RMS 4.9 against a supersampled render, 6.5 with the 16000-pixel image) | low | small | no |
| G7 | Cost of the image: 0.7 s of the 0.86 s start, 190 MB of peak memory (854 MB for the 16000 image); reloaded at each shell `set --landscape.*`; a 318,692-point mesh for a textured sphere | medium | small | no (format: yes) |
| G8 | Missing checks: `height.on` without `height.path` crashes, a path shorter than 4 characters aborts, `.PNG` and `.jpg` are refused, BMP headers are not checked, a WEBMERCATOR file name is not checked; all errors abort glgrib | medium | small | no |
| G9 | Relief heights are normalised: `height.scale 0.2` draws 5,990 m as 1,275 km; units are ignored; the relief is not shaded | low | medium | yes |
| G10 | Data: 366 MB in git and in `glgrib-data`, 4 files used by the tests, one unreadable file, tiles with wrong widths, a dark column at 180°, no licence entry | low | small | yes |
| G11 | Code: small defects and dead code | low | small | no |

# Part 1: how the landscape works

## 1.1 Options

`OptionsLandscape` (`Options.h`) is the block `--landscape.*`:

| Option | Default | Meaning |
|---|---|---|
| `on` | off | enable the landscape |
| `visible.on` | on | draw it (keeps it loaded when off) |
| `path` | `landscape/Whole_world_-_land_and_oceans_08000.png` | image, resolved by `Resolve` (current directory, `~/.glGribrc`, `GLGRIB_PREFIX/share/glgrib`, install directory) |
| `format` | `RGB` | `RGB` or `RGBA`; PNG only |
| `projection` | `LONLAT` | `LONLAT` or `WEBMERCATOR` (checked since PR #26) |
| `lonlat.position.lon1`, `lon2`, `lat1`, `lat2` | −180, 180, −90, 90 | rectangle covered by a `LONLAT` image (degrees) |
| `grid.path` | none | take the mesh from the grid of this GRIB file |
| `grid.number_of_latitudes` | 500 | latitudes of the default mesh |
| `color` | `#00000000` | plain colour instead of the image; the default value means "use the image" |
| `scale` | 1 | radius of the sphere (globe); depth of the layer (plane projections) |
| `wireframe.on` | off | draw the triangles as lines (key Y toggles it when no field is selected) |
| `flat.on` | on | "Make Earth flat" (key P toggles it) |
| `geometry.*` | | the `OptionsGeometry` of the fields; `geometry.height.on`, `.path`, `.scale` (0.05) give the relief |

The window has a hidden option, `--window.fixlandscape.on`. With it, Ctrl and Alt with the arrow
keys move and stretch `lonlat.position` by 0.01°, to fit an image by hand.

## 1.2 Data flow

`Scene::setLandscapeOptions` clears the landscape and calls `Landscape::setup`. The shell calls
it for any `set --landscape...`.

1. **Mesh.** `Geometry::load (ld, grid.path, geometry, number_of_latitudes)`. With no file, it is
   a reduced Gaussian grid of 500 latitudes with `2 N cos(lat)` points per row: 318,692 points.
   With a file, it is the grid of the file (Gaussian, lat/lon or Lambert), so the landscape covers
   only the domain of that grid (test `landscape_eurat01`).
2. **Image**, unless `color` is set. The extension chooses the reader. `ReadPng` (`Png.cc`) uses
   libpng; it expands every PNG to 8-bit RGBA, then copies it to RGB (or RGBA if
   `format RGBA`), with the rows reversed. `Bitmap` (`Bitmap.cc`) reads a BMP: it takes the
   offset, width and height from the header, reads `3 × w × h` bytes and swaps BGR to RGB.
   Width and height are checked against `GL_MAX_TEXTURE_SIZE` (16,384 here), and the image goes
   into an `OpenGLTexture`: internal format `GL_RGB` or `GL_RGBA`, `GL_LINEAR` filtering, wrap
   `GL_REPEAT` in both directions, no mipmaps. The CPU copy is then freed.
3. **Relief**, if `geometry.height.on`. The height field must be on the same grid as the mesh.
   Each point gets `scale × (h − hmin) / (hmax − hmin)` (missing values: 0) in a vertex buffer.

`Landscape::render` sets the uniforms and draws the triangles. The landscape is the first object
of the scene; objects are sorted by depth before drawing.

## 1.3 Shaders

`LANDSCAPE.vs` turns each vertex (lon, lat) into a unit vector, projects it with `compProjedPos`
and `scalePosition` (`projection.h`, `scale.h`), multiplies the result by `1 + height`, and
passes the unit vector `fragmentPos` to the fragment shader.

`LANDSCAPE.fs` computes, for each pixel, the longitude `atan (y, x)` and the latitude
`latOfPos` of the interpolated `fragmentPos`, then:

| Projection | Texture coordinates | Outside the image |
|---|---|---|
| `LONLAT` | `s = (λ − lon1) / (lon2 − lon1)`, also tried with λ ± 2π (an image may cross the date line); `t = (φ − lat1) / (lat2 − lat1)` | `discard` |
| `WEBMERCATOR` | `X = a λ`, `Y = a ln tan (π/4 + φ/2)` (`a` = 6,378,137 m); tile size `Z = 2πa / 2^L`; `s = (X + πa − IX0 Z) / (Z (IX1 − IX0 + 1))`, `t = 1 − (πa − Y − IY0 Z) / (Z (IY1 − IY0 + 1))`, also tried with s ± 2^L / number of tiles | `discard` |
| `color` set | the colour | |

The tile numbers come from the file name, parsed by `sscanf` at each frame:
`WebMercator_L_IY0_IX0_IY1_IX1.*`. For instance `WebMercator_00006_00021_00028_00037_00035` is
zoom level 6, tile rows 21 to 37 and columns 28 to 35: 8 × 17 tiles of 256 pixels, 2048 × 4352.

The light (`--scene.light.on`) multiplies the colour by `frac + (1 − frac) max (0, n · l)`, with
`n` the position on the sphere. The relief does not change the normal.

Because the lookup is per pixel, the image does not depend on the mesh: the mesh only gives the
outline and the relief. It also follows the Schmidt zoom and the rotations of the view, since
`fragmentPos` is taken before them.

![The default image in XYZ, LATLON and POLAR_NORTH; the ORTHOIMAGERY Web Mercator tiles with the coastlines (red).](fig/overview.png)

## 1.4 Images shipped

`share/glgrib/landscape` (366 MB, all in git, installed by `glgrib-data`). The world images are
`Whole_world_-_land_and_oceans_*`, the tiles `WebMercator_00006_*`:

| Files | Size | Projection | Used by the tests |
|---|---|---|---|
| `..._08000.png`, 8000 × 4000 | 22 MB | `LONLAT` | 70 tests (default) |
| `..._12000.png`, `..._16000.png` | 49 MB, 83 MB | `LONLAT` | none |
| `..._24000.jpg`, 24000 × 12000 | 28 MB | | none: JPEG is not read, and it exceeds 16,384 |
| four quarters of the 24000 image, PNG, about 6000 × 12000 | 153 MB | `LONLAT` with `lonlat.position` | none; widths 6000, 6000, 6016 and 5995 |
| three `GEOGRAPHICALGRIDSYSTEMS` tiles (`MAPS`, `SCAN-EXPRESS`, `PLANIGN`), 2048 × 1536, PNG and BMP | 38 MB | `WEBMERCATOR` | none |
| `ORTHOIMAGERY.ORTHOPHOTOS` tiles, 2048 × 4352, PNG | 7 MB | `WEBMERCATOR` | 1 (`webmercator`) |
| `black`, `white` (640 × 480), PNG and BMP | 2 MB | `LONLAT` | 19 |
| `..._LICENSE.txt` | 74 bytes | | the URL of the Wikimedia page |

11 tests use `--landscape.color` instead of an image.

# Part 2: problems

`tools/run.sh` runs glgrib off screen on a few cases, and builds `tools/probe.cc`. The probe
reads an image with `ReadPng` or `Bitmap`, uploads it, and prints the times and the memory used.
`tools/render.sh` makes the figures. Timings come from a quiet machine (Mesa, Intel MTL,
14 cores).

## G1: images whose rows are not a multiple of 4 bytes

OpenGL reads texture rows aligned on `GL_UNPACK_ALIGNMENT` bytes, 4 by default. glgrib never
changes it, while `ReadPng` and `Bitmap` pack RGB rows of `3w` bytes. When `3w` is not a multiple
of 4 (w not a multiple of 4), each row starts 1 to 3 bytes too late, and OpenGL reads past the end
of the buffer.

| Image | Result |
|---|---|
| world image resized to 2000 × 1000 | correct |
| same, 2001 × 1000 | sheared, colours shifted: 461,573 of 640,000 pixels differ |
| the 8000 image cropped to 7999 × 4000 | **segmentation fault** |
| shipped quarter `24000-180-090.png` (5995 × 12000) | **segmentation fault** |

![Same image 2000 pixels wide (left) and 2001 pixels wide (right).](fig/g1_align.png)

All the other shipped images have widths that are multiples of 4, which is why the tests never
showed it. `OpenGLTexture` is shared with other classes, so the fix helps them too.

## G2: `flat.on` has no effect

`Landscape::render` sets the uniform `isflat` from `flat.on`. In `projection.h`, `isflat` only
chooses between `vertexPos` and `normedPos` in `compProjedPos`, which are equal for the landscape
(both unit vectors). Then `LANDSCAPE.vs` multiplies by `1 + vertexHeight` without looking at
`isflat`. The relief test with `--landscape.flat.on` and with `--landscape.flat.off` gives the
same image (0 pixels differ). The key P ("Make earth flat/show orography") does nothing either.
The test `land_orography` passes `--landscape.flat.off`, which is useless.

## G3: relief in plane projections

In plane projections, `compProjedPos` returns `(0, X, Y)` in map units. `LANDSCAPE.vs`
multiplies that by `1 + h`: each point moves away from the origin of the map by `h` times its
distance. With the `land_orography` settings, the Himalaya at 30°N moves north by about 4°. Almost
every pixel changes: 583,071 of 640,000 in `LATLON` and 594,353 in `POLAR_NORTH`. The scalar
fields apply their relief in `XYZ` only (`SCALAR.vs`, since S12); relief on plane projections was
dropped there by the maintainer.

![LATLON over the Himalaya, with coastlines: without relief (left) and with the relief of land_orography (right).](fig/g3_relief.png)

## G4: hole at the poles

The default mesh is a Gaussian grid. Its first row is at 89.72°N (500 latitudes), and nothing
covers the cap above it. The pole shows a black hexagon (6 points on the first row), 0.275° in
radius, 31 km. A `grid.path` with a Gaussian grid has the same hole (T479: 89.71°N, measured in
`run.out`). The hole shows in `XYZ` and the polar projections as soon as the view is narrower
than about 5°. In `LATLON` and `MERCATOR`, the default `view.clip.dlat` (5°) hides it; with
`--view.clip.dlat 0.1` the band 89.72°–89.9° is black.

![Zoom on the North Pole: XYZ (left); POLAR_NORTH, plain colour and wireframe (right).](fig/g4_pole.png)

The image itself covers the pole. For the landscape the hole is a defect of the mesh only.

## G5: texture edges

The texture wraps with `GL_REPEAT` in both directions. Linear filtering then mixes, along every
edge, the texel of the opposite edge into a band of half a texel. A whole-world image needs this
in longitude (it makes the date line seamless), but not in latitude, and a partial image needs it
in neither. With a 4 × 2 image placed on 0–40°E, 0–20°N, the left edge, red, comes out
`(129, 0, 125)`, and the right edge, blue, `(125, 0, 129)`. The top row is also mixed with the
bottom row.

![A 4 × 2 image (red, yellow, green, blue; darker top row) on 0–40°E, 0–20°N: purple bands on the left and right, and a lighter band at the top.](fig/g5_edges.png)

The effect is half a texel wide: 2.4 km for the Web Mercator tiles of level 6, 0.02° for the
world image, where it falls inside the polar hole. It matters for small or coarse images, and
for the quarters of the 24000 image.

## G6: no mipmaps

The texture has `GL_LINEAR` filtering and no mipmaps. On an 800-pixel globe, one pixel covers
about 5 × 5 texels of the 8000 image, and the shader samples 2 × 2 of them. Small features
flicker when the globe turns, and still images show speckle. Against a 4 × 4 supersampled render
of the same view:

| Image | RMS difference | Pixels off by more than 16 levels |
|---|---|---|
| 8000 × 4000 | 4.92 | 2.4 % |
| 16000 × 8000 | 6.53 | 4.3 % |
| 2000 × 1000, filtered beforehand | 3.12 | 0.9 % |

A larger image gives a worse picture of the whole globe. The effect grows in smaller windows and
when zoomed out.

![Sahara on an 800-pixel globe, enlarged 3 times: as drawn (left) and supersampled 4 × 4 (right).](fig/g6_alias.png)

## G7: cost of the image

The probe (best of three runs, quiet machine):

| Image | Decode | Upload | Peak RSS of decoding | Texture |
|---|---|---|---|---|
| 8000 × 4000 PNG (default) | 0.48 s | 0.09 s | 214 MB | 122 MB |
| 12000 × 6000 PNG | 1.23 s | 0.34 s | 481 MB | 274 MB |
| 16000 × 8000 PNG | 2.18 s | 0.66 s | 854 MB | 488 MB |
| ORTHOPHOTOS 2048 × 4352 PNG | 0.15 s | 0.03 s | 60 MB | 34 MB |
| 8000 PNG, prototype reader (rows read in place) | 0.47 s | | 92 MB | |
| 8000 as JPEG quality 92 (`djpeg`, 4.8 MB file) | 0.11 s | | | |

Start of glgrib with one frame: 0.15 s without landscape, 0.17 s with `--landscape.color`,
0.86 s with the default image. Peak memory: 101 MB with a colour, 291 MB with the image.

- **Decoding.** `ReadPng` makes libpng add an alpha channel (`png_set_filler`), stores the RGBA
  image, then copies it to RGB with the rows reversed. The peak is 7 bytes per pixel. Reading the
  RGB rows directly into the final buffer, bottom-up, halves the memory (214 → 92 MB). The time
  is that of zlib, so it does not change. JPEG decodes 4 times faster.
- **Reloading.** The shell reloads the image for any `set --landscape...`, even a change of
  `scale` or `wireframe.on` *(code)*.
- **Tests.** 70 of the 207 tests read the default image: about 50 s of a full run.
- **Mesh.** The default mesh has 318,692 points (636,000 triangles), for a textured sphere whose
  colours do not depend on it. 250 latitudes give 79,758 points, 100 give 12,810. In `LATLON`
  the default mesh costs 3.8 ms more per frame than 100 latitudes (§ 2.1).

## G8: missing checks

| Input | Result |
|---|---|
| `geometry.height.on` without `geometry.height.path` | **segmentation fault** |
| `geometry.height.path` without `grid.path` | abort: "Landscape and height have different geometries" (the default mesh never matches) |
| `--landscape.path x` (shorter than ".png") | abort, `std::out_of_range` from `endsWith` (the length is computed in unsigned arithmetic) |
| `WHITE.PNG` | abort, "Unknown image format" (the extension is case-sensitive) |
| the shipped `24000.jpg` | abort, "Unknown image format" |
| a 32-bit BMP | runs; grey stripes: the header is not checked, 24 bits per pixel are assumed |
| `--landscape.projection WEBMERCATOR` with the default image | runs; the return of `sscanf` is not checked and the tile numbers are uninitialised: the globe was uniform grey in one run, black in another |

![A 32-bit BMP, read as 24 bits (left); WEBMERCATOR with a file name without tile numbers (right).](fig/g8_checks.png)

Also by code reading:

- `Bitmap` builds the error for a short header but does not throw it (`std::runtime_error (...)`
  without `throw`). It ignores the signature `BM`, the compression, the bit depth, top-down images
  (negative height) and the padding of rows to 4 bytes.
- `lon1 == lon2`, `lat1 == lat2` and a constant height field (`valmax == valmin`) divide by zero.
- `format RGBA` is ignored for BMP; a PNG with alpha needs `format RGBA` by hand.
- The colour `#00000000` is the "no colour" marker, so a transparent black cannot be asked for.
- Every error of the landscape leaves `Landscape::setup` uncaught, and glgrib aborts with
  "terminate called after throwing". Fields catch errors and print "Cannot load field". (The
  coastlines abort too.)

## G9: relief heights

The relief is `scale × (h − hmin) / (hmax − hmin)` Earth radii, the convention of the fields.
In `land_orography` (T479 `Z.grb`, metres, −109.5 to 5,990.3), `scale 0.2` draws 5,990 m as
1,275 km, an exaggeration of 213. The exaggeration depends on the highest point of the field.
Sea level is not at 0 when `hmin` is negative. Units are ignored: a geopotential would give the
same picture as a height. The vertical sections already convert to metres (`heightFactor` in
`FieldVertical.cc`). The relief keeps the normal of the sphere, so mountains are not shaded:
`SCALAR.vs` has `reliefLight` for that, the landscape has nothing.

![The test land_orography (left), and the Alps with the same settings and the coastlines (right).](fig/g9_orography.png)

## G10: data files

- **Size.** 366 MB in git and in the package `glgrib-data`. The tests use 4 files (30 MB).
- **Unusable files.** `24000.jpg` cannot be read (format, and 24,000 > 16,384). The four quarters
  of the 24000 image can only be used one at a time, with `lonlat.position`. One crashes (G1).
  Two have wrong widths (6016 and 5995 instead of 6000), so they are misplaced by up to
  0.075° even after G1 is fixed.
- **Duplicates.** The three `GEOGRAPHICALGRIDSYSTEMS` images exist in PNG and BMP (28 MB of BMP).
  `black` and `white` exist in PNG and BMP; `--landscape.color` does the same job.
- **Dark column.** The last column of the world images is darker (mean blue 47.7 against 58.1 in
  the 8000 image; same in 12000 and 16000). A faint dark line runs along the 180° meridian.

![Fiji at 179.5°E, MERCATOR: the dark line at 180°.](fig/g10_dateline.png)

- **Licences.** `packaging/debian/copyright` covers these images with `Files: *`, GPL-3,
  Philippe Marguinaud. The world image comes from Wikimedia Commons (the LICENSE file is only the
  URL); the Web Mercator tiles come from the IGN Géoportail (layer names `ORTHOIMAGERY`,
  `GEOGRAPHICALGRIDSYSTEMS`), with no licence stated. I could not check the licences (no network).

## G11: code

- The header is `LandScape.h` and the class `Landscape`.
- The Web Mercator file name is parsed by `sscanf` at each frame, in `render`.
- `LANDSCAPE.fs`: `IX` and `IY` are computed and unused; the defaults of `lonA`, `latA`... are in
  degrees but used as radians; `PI` duplicates `pi`; the `LONLAT` lookup is called
  `getColorLATLON`; the comment "the texture selection process is a bit obscure" in `render`.
- Web Mercator computes metres in float (`a λ`): the error is about 1 m, so levels above 15
  (5 m per pixel) would be imprecise. Today's tiles are level 6.
- The help of `path` says "in BMP format"; the default is a PNG.
- The height grid is loaded twice (`Geometry::load`, then `Loader::load`).
- `fixlandscape` moves the image but never prints the position found.
- `grid.path` and `geometry.height.path` are not resolved like `path`: they are relative to the
  current directory only.

## 2.1 Frame time of the mesh

`tools/bench.sh` (100 × 100 pixels, (61 frames − 1 frame) / 60, best of 3):

| Scene | 500 latitudes (default) | 250 | 100 |
|---|---|---|---|
| globe (`XYZ`) | 7.5 ms | 7.3 ms | 7.1 ms |
| world map (`LATLON`, 3 passes) | 11.3 ms | 8.4 ms | 7.5 ms |

For comparison: 7.5 ms with `--landscape.color` (default mesh) and 6.1 ms without landscape. On
the globe the mesh costs little; in `LATLON` the default mesh costs 3.8 ms per frame more than a
100-latitude mesh, which draws the same image.

# Part 3: proposals

## Fixes that need no decision

### GP1: unpack alignment (G1)

Call `glPixelStorei (GL_UNPACK_ALIGNMENT, 1)` in `OpenGLTexture::init` before `glTexImage2D`.
No test image changes (all the images used have aligned rows). The 2001-pixel image and the
quarter `24000-180-090` then load.

### GP2: relief only on the globe, and `flat.on` honoured (G2, G3)

In `LANDSCAPE.vs`, apply the height only when `proj == XYZ` and `! isflat`, as `SCALAR.vs` does
for the projection. To keep today's behaviour of `--landscape.geometry.height.on` alone, change
the default of `flat.on` to off. The key P then works. No test image changes:
`land_orography` already passes `flat.off`, and no test combines relief with a plane projection.

### GP3: close the poles (G4)

When `grid.path` is empty, draw the landscape on a mesh of its own that covers the whole sphere:
a regular lat/lon mesh, for instance 1° (65,000 points), whose last rows sit at ±(90° − 10⁻⁴°),
one point per longitude, so that the longitude stays defined in `LATLON` and `MERCATOR`. This
also divides the vertex work by 5 (G7). With `grid.path`, keep the grid of the file: there the
hole is the domain of the data. Images change only near the poles, and possibly by a few pixels at
the limb of the globe; I expect no or very few test images to change.

### GP4: wrap modes (G5)

Give `OpenGLTexture` the wrap modes: `GL_CLAMP_TO_EDGE` in latitude always; in longitude
`GL_REPEAT` only for a `LONLAT` image that spans 360°, else `GL_CLAMP_TO_EDGE`. Same for Web
Mercator tiles, unless they span all the columns. The world image is unchanged.

### GP5: mipmaps (G6)

Call `glGenerateMipmap` and use `GL_LINEAR_MIPMAP_LINEAR`. The texture coordinate jumps from 1
to 0 at the date line (and at the edge of the tiles), and the derivatives taken there would pick
the coarsest level along a one-pixel line. To avoid it, compute the level from a coordinate
without the jump: take the derivatives of both `s` and `fract (s + 0.5)` and keep the smaller,
then call `textureGrad`. GPU memory grows by a third (122 → 163 MB for the default image). All
the images of the tests that show the world image change slightly; their references must be made
again.

### GP6: lighter loading (G7)

- In `ReadPng`, let libpng produce RGB or RGBA directly (`png_set_strip_alpha`, no filler) and
  read the rows into the final buffer, bottom-up: 92 MB instead of 214 MB for the default image
  (prototype in `tools/probe.cc`, `probe direct`).
- In `Landscape::setup`, keep the texture when `path` and `format` have not changed, so that a
  shell `set --landscape.scale` does not reload the image.
- Lower the default `grid.number_of_latitudes`, or use the mesh of GP3.

### GP7: checks and errors (G8)

- Require `geometry.height.path` when `geometry.height.on`, and default `grid.path` to it.
- Fix `endsWith`, and compare extensions without case.
- `Bitmap`: throw on a short header; accept only `BM`, 24 bits, no compression; handle top-down
  images and padded rows.
- Parse the Web Mercator file name once, in `setup`, and throw unless `sscanf` returns 5.
- Check `lon1 != lon2`, `lat1 != lat2`, and `hmax > hmin`.
- Catch errors in `Scene::setLandscapeOptions`: print "Cannot load landscape: ..." and leave the
  landscape off, as for the fields.

### GP8: code (G11)

Rename the header `Landscape.h`; remove the dead lines of `LANDSCAPE.fs`; use `pi`; fix the
help of `path`; load the height grid once; resolve `grid.path` and `height.path` like `path`;
print the position in `fixlandscape`; use a separate boolean for "use the colour", so that any
colour can be asked for.

## Decisions for the maintainer

### GP9: format and size of the default image (G7)

**Question.** Should the default image load faster than 0.7 s?

| Option | Load | Consequences |
|---|---|---|
| a. keep the 8000 PNG, with GP6 | 0.57 s, 92 MB | nothing else |
| b. add JPEG (libjpeg-turbo, already in Debian) and make the 8000 image a JPEG | about 0.2 s; file 4.8 MB instead of 22 MB | new dependency; lossy (quality 92); the references of 70 tests change slightly |
| c. cache the decoded texture (raw file in `~/.cache`) | about 0.1 s after the first run | a cache to manage; no image change |
| d. a 4000 × 2000 default, the 8000 image on request | about 0.15 s | blurrier when zoomed in; the references change |

**Recommendation:** a now, then b. JPEG support also makes the shipped `24000.jpg` format
readable, and lets users bring other images.

### GP10: data files and licences (G10)

**Question.** What should `share/glgrib/landscape` hold, and under which licence?

- Remove from the tree and from `glgrib-data`: the 24000 JPEG and its four quarters (181 MB), the
  BMP copies of the Web Mercator images (28 MB), maybe `black` and `white` (the 19 tests could use
  `--landscape.color`, same images). Or move the large images to a separate package
  (`glgrib-data-hires`).
- Repair the last column of the three world images (copy of the average of the neighbouring
  columns). Each rewrite adds the file again to the git history (22 to 83 MB), and the references
  of the tests that show the 180° meridian change slightly.
- Add `Files:` entries in `packaging/debian/copyright` for the world image (Wikimedia Commons;
  to be checked: it is usually given as NASA Blue Marble, public domain) and for the IGN tiles
  (licence to be checked; Etalab Open Licence 2.0 for most IGN data since 2021). Without a known
  licence, the IGN tiles should leave the package. The Debian maintainer (`pgrt`) should review
  this.

**Recommendation:** remove the unusable 24000 files and the BMP copies now (no test uses them),
fix the copyright file, and decide on the IGN tiles once their licence is known.

### GP11: relief in metres (G9)

**Question.** Should `geometry.height.scale` stay a fraction of the Earth radius for the highest
point, or become an exaggeration factor of physical heights?

- **Keep.** Document it. Nothing changes.
- **Metres.** `radius = 1 + factor × h / a`, with h converted to metres like the vertical sections
  (`heightFactor`: metres, or geopotential divided by g). Sea level stays at 0, and two fields
  with relief agree. This changes the meaning of the option for the fields too (scalar, contour),
  and the image of `land_orography`; the fields would need the same change at the same time.

Shading of the relief (normals from the height field, as `reliefLight` of `SCALAR.vs`) can be
added in either case.

**Recommendation:** metres, together for the landscape and the fields, with shading; the default
factor chosen to give today's look on a typical orography.

## Order

1. GP1, GP2, GP4, GP7 and GP8 in one PR: small, independent, no test image changes.
2. GP3 and GP6: the new mesh and the lighter loading; few image changes, to check.
3. GP5 (mipmaps), with new references for the landscape tests.
4. GP9, GP10 and GP11 after the decisions. GP10 can start at once with the files no test uses.
