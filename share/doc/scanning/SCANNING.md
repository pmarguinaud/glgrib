# Scanning modes and regular Gaussian grids

Three defects, found when the examples of Magics were drawn with glgrib.

| Input | Before | Now |
|:--|:--|:--|
| Regular Gaussian grid (GRIB 1 and 2) | segmentation fault | drawn |
| Lat/lon grid stored from south to north (`jScansPositively=1`) | scalar field not drawn (on the globe, the far side was seen through the near one), no message | drawn |
| Other scanning modes (`jPointsAreConsecutive=1`, `iScansNegatively=1`, ...) | values at wrong places, no message | drawn |

![Same field with two scanning modes, and a regular Gaussian grid, before and after](fig/before-after.png)

## Causes

- `GeometryGaussian` read the array `pl` of the message without checking that it exists. A regular
  grid has none: the loops on the rows read outside of an empty array.
- `GeometryLatLon` followed the latitudes of the message. From south to north, its triangles were
  clockwise, and back-face culling removed them.
- No scanning flag was read.

## What is done

- **One order of the points.** The new class `Scanning` reads the flags. `Loader::load` puts the values
  in the order of the geometries (from north to south, from west to east) and `GeometryLatLon` exchanges
  its first and last latitudes or longitudes. Triangles, contours, winds, stream lines and the search of
  a point do not change. Nothing is copied when the message has the usual order.
- On lat/lon grids, the first and last latitudes decide the direction of the rows, not the flag.
- **Regular Gaussian grids** get `pl = Ni` on each row. They must cover the globe from longitude 0;
  others are refused: "Regular Gaussian grids are read only when they cover the globe, from longitude 0".

## Checks

`share/doc/scanning/tools/check.sh` (about 20 s) writes the same field in the 8 scanning modes of GRIB 1
and the 16 of GRIB 2, with `gribscan.cc`, which has its own code for the order of the points, and compares
the images: 0 pixels must differ. It covers a global grid, a grid with missing values, a limited area across
the Greenwich meridian, regular Gaussian grids (compared with a reduced grid whose rows all have Ni points),
and scalar, contour, isofill, vector and stream fields. 118 checks pass; 115 of them fail with the former code.

## Limits

- The scanning mode of Lambert grids is still not read.
- Reduced Gaussian grids cut to an area are not handled: they still end in a segmentation fault.
