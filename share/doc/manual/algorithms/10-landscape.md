# 10. Landscape and relief

## The mesh

The landscape (`Landscape.cc`, `LANDSCAPE.vs`, `LANDSCAPE.fs`) drapes an image over a mesh of the
sphere. Without `landscape.grid.path`, the mesh is its own: `grid.number_of_latitudes` rows (500) at
regular latitudes, with 2N cos φ points each but at least one per degree, and a row at
±(90° − 10⁻⁴°) on each side, so that the poles are covered and the longitude stays defined in
`LATLON` and `MERCATOR`. Two rows are joined as the rows of a Gaussian grid (chapter 1): walk along
both, advancing on the row whose next point has the smaller longitude. About 340 000 points.
With `grid.path`, the grid of that GRIB file is used (a limited domain, or a grid that carries
relief).

## Texture coordinates per fragment

The image is one texture. The fragment shader computes the longitude and latitude of each pixel
from the interpolated position on the sphere, then the texture coordinates:

- `LONLAT`: an equirectangular image covering [lon1, lon2] × [lat1, lat2]
  (`landscape.lonlat.position.*`);
- `WEBMERCATOR`: tiles of the Web Mercator projection (EPSG:3857), whose level, rows and columns are
  read from the name of the file; the position is computed in tile units, without large metre
  values that a float would round.

Computing the coordinates per fragment, not per vertex, avoids the distortion of linear
interpolation near the poles and across the date line. The texture repeats in longitude only for
an image that goes round the Earth, and is clamped elsewhere (no colour of the opposite edge in the
borders).

**Filtering.** The texture has mipmaps and anisotropic filtering (up to 16), so the limb of the
globe, seen at a grazing angle, is neither speckled nor blurred. The lookup uses `textureGrad`
with the derivative in longitude taken as the smaller of those of s and fract (s + 0.5), so that the
jump of s from 1 to 0 at the date line does not select the coarsest level along a line of pixels.

**Images.** JPEG (the default world image, 8000 × 4000), PNG and BMP; RGB or RGBA from the file
(`landscape.format`). The image is decoded straight into the final buffer and kept when a `set`
does not change its path or format. Its size is checked against `GL_MAX_TEXTURE_SIZE`; errors
leave the landscape off with a message.

## Relief

A point at height h (metres) is drawn at radius 1 + scale × h / a, with a = 6 371 229 m. The height
field is converted to metres: geopotential is divided by g = 9.80665; a field with metres as units
is taken as is; other units are taken as metres above the minimum of the field, with a warning.
The same formula is used by the landscape (`landscape.geometry.height.*`), scalar and vector
fields (`--field[N].geometry.height.*`, where the height is packed between its minimum and maximum
and unpacked by the shader with an offset and a scale), contours, and the relief under vertical
sections: two layers with relief agree whatever their extremes. The default factor, 50, makes the
Himalaya stand about 0.047 Earth radius high. Relief is drawn on the globe only (`XYZ`);
`landscape.flat.on` (key P) removes it.

## The grid of meridians and parallels

The grid (`Grid.cc`, `GRID.vs`) has no vertex buffer: `glDrawArrays` is called with the number of
vertices, and the vertex shader derives the line and the point along it from `gl_VertexID`.
Parallels and meridians are two draw calls; lines whose index is not a multiple of `interval` are
dashed. Every line is a smooth curve in every projection, at no memory cost.

## See also

- User manual, [chapter 4](../user/04-maps.md#landscape)
- Study: `share/doc/landscape` (`LANDSCAPE.pdf`, `FIXES.pdf`)
