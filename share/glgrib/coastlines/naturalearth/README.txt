Natural Earth 10m land
======================

ne_10m_land.{shp,shx,dbf,prj,cpg}: land polygons at 1:10 million scale, from Natural Earth
version 5.1.1 (see ne_10m_land.VERSION.txt), https://www.naturalearthdata.com/
Format: ESRI shapefile, polygons, WGS84 longitude/latitude in degrees, 11 records
(6 838 rings).

Licence: public domain. Natural Earth data may be used for any purpose without
permission; crediting "Made with Natural Earth" is appreciated.
See https://www.naturalearthdata.com/about/terms-of-use/

Changes from the original (2026-11-26, src/gshhsClean/gshhs_clean)
-------------------------------------------------------------------
Only the Antarctica ring (record 0) changed:
  - the points next to the South Pole make two reversed loops of 362 points and about
    0.1 m2 once converted to single precision, as glgrib does: filled;
  - a fold of 3.4e4 m2 at the 180 degree cut (180W 84.4S): dropped.
After cleaning, the file passes "gshhs_clean ne_10m_land.shp" (check only) with no
crossing left. Without these repairs EarCut, which glgrib used before 2026-11-26, aborts
on this file; CDT draws both versions.

Use
---
  glgrib --land.on --land.layers[0].path coastlines/naturalearth/ne_10m_land.shp \
         --land.layers[1].off --land.layers[2].off --land.layers[3].off

Natural Earth 10m borders
=========================

ne_10m_admin_0_boundary_lines_land: borders between countries, 515 lines
ne_10m_admin_1_states_provinces_lines: borders inside countries (states, provinces,
regions, departements ...), 10 179 lines

From Natural Earth version 5.1.0 (see the VERSION.txt files), same licence as above, taken on
2026-12-31 from https://naciscdn.org/naturalearth/10m/cultural/
Format: ESRI shapefile, lines, WGS84 longitude/latitude in degrees, attributes in UTF-8.

Changes from the original: the .shp and .shx files are the original ones; the .dbf files keep
only the attributes below (30 MB less), copied by ogr2ogr.
  admin_0: FEATURECLA, NAME, ADM0_A3_L, ADM0_A3_R (countries on each side), SCALERANK
  admin_1: FEATURECLA, ADM0_A3 (country), ADM0_NAME, NAME_L, NAME_R (regions on each side), 
           SCALERANK

The classes of borders (FEATURECLA: international, disputed, line of control ...) are those of
Natural Earth, which shows the situation on the ground; they are not a position on the status
of any territory.

Use: see "Borders inside countries, disputed borders" in share/doc/manual/user/04-maps.md
