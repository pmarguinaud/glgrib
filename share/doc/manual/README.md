# glgrib manual

glgrib displays meteorological fields (GRIB 1 and 2, FA) and observations (netCDF, converted
from BUFR by `glgrib-bufr2nc`) with OpenGL: on the globe or on plane projections, in a window or off screen, from the command line,
an interactive shell, Perl or Python scripts, or a Tk interface.

This manual has three parts. The user manual tells how to use glgrib; the algorithms part explains
how the pictures are computed; the technical part describes the code, for those who maintain or
extend it. The [option reference](reference/options.md) and the [key reference](reference/keys.md)
are generated from the program (`tools/options.pl`, `tools/keys.pl`); the pictures of `fig/` are
made by `tools/figures.sh` (or come from the studies and the test references).

## User manual

1. [Getting started](user/01-getting-started.md): build, first pictures, windows and off-screen output
2. [Fields](user/02-fields.md): data files, field types (scalar, contour, isofill, vector, stream lines, particles, vertical sections), time and differences
3. [Palettes and colour bar](user/03-palettes.md)
4. [Maps: coasts, borders, land, landscape, grid](user/04-maps.md)
5. [Views and projections](user/05-views.md): globe and plane projections, camera, animation
6. [Texts and annotations](user/06-texts.md): titles, labels, cities, map scale, ticks
7. [Observations](user/07-observations.md): geo-points, BUFR, station plots, tracks
8. [Interactive use](user/08-interactive.md): windows, keys, shell, Perl and Python, glgrib-tk
9. [Configuration](user/09-configuration.md): `glGrib.db`, preferences, data files

## Algorithms

1. [Grids and geometries](algorithms/01-grids.md): lat/lon, Lambert, Mercator, stereographic, Gaussian grids, triangulation of the grid
2. [Contours](algorithms/02-contours.md)
3. [Isofill](algorithms/03-isofill.md)
4. [Vectors, stream lines and particles](algorithms/04-vectors.md)
5. [Vertical sections](algorithms/05-vertical.md)
6. [Lines and land](algorithms/06-lines.md): GSHHG and shapefiles, domains, resolutions, land triangulation
7. [Palettes](algorithms/07-palettes.md): from values to colours
8. [Projections and coordinates](algorithms/08-projections.md)
9. [Text rendering](algorithms/09-text.md)
10. [Landscape and relief](algorithms/10-landscape.md)

## Technical aspects

1. [Architecture](technical/01-architecture.md): source tree, objects, frame loop, threads
2. [Options](technical/02-options.md): declaration, parsing, preferences
3. [Loading data](technical/03-loading.md): containers, caches, packing
4. [Rendering](technical/04-rendering.md): OpenGL, buffers, shaders, off-screen output
5. [Shell and bindings](technical/05-bindings.md): commands, Perl and Python, glgrib-tk, review and diff
6. [Build, packaging and tests](technical/06-build-tests.md)

The studies of December 2026 (`share/doc/<topic>/`) hold the details, measures and history behind
these chapters; each chapter points to them.
