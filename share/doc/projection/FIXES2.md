---
title: "glgrib projections: fixes of F2, F5, F6 and F7"
date: 2026-12-14
---

This report describes the fixes of findings F2, F5, F6 and F7 of the projection study (`PROJECTION.pdf`),
on branch `projection-fixes`, after the fix of F1 (`FIXES.pdf`). "Before" is the head of the branch before
these fixes (`df1ec4c0`), built in a separate tree; pictures come from `tools/run.sh widths polarclip
polarlimit`, timings from `tools/bench.sh` (both take `GLGRIB=path/to/glgrib` to run another binary).

# Summary

| # | Finding | Fix |
|---|---|---|
| F2 | Line widths in `LATLON` depend on the direction | Wide lines are built in the map plane: 6 px both ways at 75°N, instead of 11 and 6 |
| F5 | An unknown projection name silently gives the globe | Unknown names of `view.projection`, `view.transformation` and `landscape.projection` stop glgrib with the list of valid names |
| F6 | Polar maps stop at 60° in the other hemisphere | New option `--view.clip.polar`: the latitude in the other hemisphere where polar maps stop (default 60, so pictures do not change) |
| F7 | Each formula exists 2 to 6 times (C++ and GLSL) | The display formulas live in one file, `shaders/include/formulas.h`, included both by the shaders and by the C++ code |

Over the 136 tests of `scripts/runtest.pl`, run with both binaries, 118 give the same image pixel for pixel.
Of the other 18, six vary from one run to the next with the same binary. The other 12 change as expected
(section "Test suite"). Widening lines in the map plane costs nothing measurable.

# F2: line widths in LATLON

Contours and streamlines (`shaders/include/linevertex.h`) were widened on the sphere, by `width /
scalingFactor` along the normal to the line, and then projected. `LATLON` is not conformal: along the
parallels its scale is 1/cos φ times its scale along the meridians, so a line running north–south was
widened 1/cos φ times more than a line running east–west (twice at 60°, almost four times at 75°).

In plane projections the line is now widened in the map plane, as the arrows already were (V6 of the
vector report): the shader projects the three points of the segment it draws, computes the normals of
the two segments in the map, and offsets the vertex by `width · proj_kc` (`width` is given at the centre of
the view, where the map has `proj_kc` units per radian). The clip distances of the offset vertex are
computed at its own position (`clipAtX` in `projection.h`), so the passes of `LATLON` and `MERCATOR` still
meet exactly. The globe is unchanged.

![Contours of Z500 with width 6 at 75°N (`tools/run.sh widths`); widths across north–south / east–west strokes](fig/f2_widths.png)

Widths measured on the pictures (10th percentile of the runs of dark pixels along rows and along columns,
`tools/widths.py`):

| Projection | Before | After |
|---|---|---|
| `LATLON` | 11 / 6 px | 6 / 5 px |
| `MERCATOR` | 6 / 6 px | 6 / 6 px |
| `POLAR_NORTH` | 6 / 6 px | 6 / 6 px |
| `XYZ` | 5 / 5 px | 5 / 5 px (identical image) |

In `MERCATOR` and `POLAR_NORTH`, which are conformal, the width does not change; 0.45 % and 0.02 % of the
pixels differ, all on the edges of the strokes (rounding).

Each vertex of a wide line now projects three points instead of one. On a dense case (T1798 grid, 9 contour
levels of width 3 over Europe, `tools/bench.sh contour_eu_LATLON`, 2 runs of each binary, alternated), the
frame time is 46.4–47.3 ms before and 46.0–47.1 ms after: no measurable cost.

# F5: unknown projection names

`Projection::typeFromString` returned `XYZ` for any name it did not know, `View::typeFromString` returned
`PERSPECTIVE`, and an unknown `landscape.projection` was ignored. Now the three options are checked when
they are parsed (command line, shell, scripts), and glgrib stops with a message:

    $ glgrib --view.projection POLAR ...
    Failed to parse options : Parsing option --view.projection failed : Unknown projection `POLAR' :
    valid projections are XYZ, LATLON, MERCATOR, POLAR_NORTH, POLAR_SOUTH

    $ glgrib --view.transformation ORTHO ...
    Failed to parse options : Parsing option --view.transformation failed : Unknown transformation
    `ORTHO' : valid transformations are PERSPECTIVE, ORTHOGRAPHIC

    $ glgrib --landscape.on --landscape.projection MERC ...
    Failed to parse options : Parsing option --landscape.projection failed : Unknown landscape
    projection `MERC' : valid projections are LONLAT, WEBMERCATOR

Names stay case-insensitive for the view (`polar_north` works), as before. `landscape.projection` has a
type of its own (`OptionLandscapeProjection`), with a popup menu in the Tk interface
(`Tk::glGribLANDSCAPEPROJECTION`).

The check found a real case: the projection menu of the Tk interface offered `LONLAT`, which is not a
display projection. Choosing it silently gave the globe; it would now be refused. The menu now offers
`LATLON`.

The error message of every option parsed from a string now includes the reason of the failure (it was
"Parsing option ... failed" only).

# F6: limit of polar maps

The limit was the constant `polarDmin` in `View.cc` (60° in the other hemisphere). It is now the option
`--view.clip.polar`, next to `--view.clip.dlat` which does the same job for `LATLON` and `MERCATOR`: the
latitude, in the other hemisphere, where `POLAR_NORTH` and `POLAR_SOUTH` maps stop (between −89 and 89;
a negative value stops the map before the equator). The default is 60, and the pictures of the study
(`pl_land`, `pl_eq`) are identical pixel for pixel.

![`POLAR_NORTH` with several values of `--view.clip.polar` (`tools/run.sh polarlimit polarclip`)](fig/f6_polarclip.png)

With `--view.clip.polar 0`, a map of the northern hemisphere ends on the equator, instead of showing the
southern hemisphere in the corners; with −30, the map is a disk stopping at 30°N.

# F7: one source for the formulas

The formulas used by the display are now written once, in `src/glGrib/shaders/include/formulas.h`:

| Function | Was in |
|---|---|
| `mercatorY`, `mercatorLat`, `mercatorLatMax` | `Projection.cc` (2), `View.cc`, `projection.h`, `LANDSCAPE.fs`, `GeometryLatLon.cc` (2), `GeometryGaussian.cc`, `GeometryGaussian.h` |
| `mercatorScale` | `Projection.cc`, `scale.h` |
| `polarMap`, `polarUnmap`, `polarScale` | `Projection.cc` (3), `projection.h`, `scale.h` (2) |
| `latOfPos`, `lonOfPos` | `Projection.cc` (2), `projection.h` |
| `schmidtSinLat` (Schmidt transform, and its inverse) | `schmidt.h`, `View.cc`, `geometry/gaussian.h`, `GeometryGaussian.cc` (4), `GeometryGaussian.h` |

The file is included by the shaders like any other include (`projection.h`, `scale.h`, `schmidt.h`,
`geometry/gaussian.h`, `LANDSCAPE.fs`), and by the C++ code through `src/glGrib/Formulas.h`, which puts it
in namespace `glGrib::formulas`. It is written in the subset of GLSL that is also C++ with glm: `vec2` and
`vec3`, `float` literals with the `f` suffix, no swizzles; a macro `FORMULA` is empty in GLSL and `inline`
in C++, and `Formulas.h` defines the two-argument `atan` of GLSL as `std::atan2`. An include guard lets
several shader includes use it. `pi` keeps its own value on each side (`3.1415926` in GLSL, `M_PI` in
C++), so the results are the same, except in two places where a copy used other arithmetic (`webmercator`
and `stream_t1198c22`, see "Test suite").

Two inline functions of `GeometryGaussian.h` (`jlonlat2merc`, `jlonlat2xyz`) moved to
`GeometryGaussian.cc`, because `Formulas.h` is a private header: the headers of `include/glGrib` are
installed, the shaders are not.

What is left, on purpose:

- The X of `LATLON` and `MERCATOR` is wrapped differently by the C++ code (into [−π, π[) and by the shaders
  (by pass, see F1); this is not the same computation.
- The data grids (Lambert, lat/lon, Gaussian) keep a C++ and a GLSL version. The C++ Lambert code works in
  double precision and computes derivatives, which the shader does not; merging it is best done with P3
  (standard Lambert grids) and P4 (Mercator and other grids), which rewrite this code.

With one source, the copies of these formulas can no longer disagree; the test proposed in P8 (comparing
the C++ code and a shader on the same points) is therefore not needed for them.

# Test suite

All the tests of `scripts/runtest.pl` (136 on this branch), run with the binary before these fixes and with
the binary after, and compared image by image:

- 118 give the same image, pixel for pixel. They include every test on the globe, except one (below).
- 6 vary from one run to the next with the same binary (`mpihalo`, `streammotion`, `palette_values`,
  `palette_values_grad`, `stream_eurat01`, `tempvertical4`), by about as much as between the two binaries.
- 12 change because of the fixes:
  - **Contours and streamlines in plane projections (F2):** `latlonstream` (14 px), `mercator` (11),
    `z500europe` (25), `z500t850` (10), `windgeop` (96), `joachim` (30), `ssmigeopointlatlon` and
    `ssmigeopointspolar` (1 each). These are edges of strokes in conformal projections, or `LATLON` lines that
    are now as thin as they should be.
  - **`webmercator` (204 px, 0.03 %):** `LANDSCAPE.fs` now uses the shared `mercatorY`, with the `pi` of the
    shaders (`3.1415926`) instead of its own `PI` (`3.141592653589793`). As floats they differ by one unit in
    the last place, which moves a few texels of the image.
  - **`stream_t1198c22` (1.16 %):** the streamlines of a stretched Gaussian grid move by a fraction of a
    pixel. `GeometryGaussian::jlonlat2merc` computed its Mercator coordinate in double precision
    (`M_PI / 4.0f + ...`); the shared `mercatorY` computes it in float, as `xyz2conformal` already did for the
    same grid. With the old expression put back, the test gives the old image pixel for pixel. The float
    version is kept, so both functions use the same arithmetic.

![Part of `stream_t1198c22`: before, after, and the differing pixels in red](fig/f7_stream.png)

The reference images of `share/doc/glgrib/samples` are not used here: 108 of the 136 already differ from
the images of the binary before these fixes, because they include changes made on other branches
(pull requests #19 to #25).
