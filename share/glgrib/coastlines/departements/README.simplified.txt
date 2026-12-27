Simplified départements (departements-20180101_h, departements-20180101_i)
=========================================================================

© les contributeurs d'OpenStreetMap sous licence ODbL (see LICENCE.txt). These files are
adapted versions of departements-20180101 and are offered under the same licence, ODbL 1.0.

What
----
  departements-20180101.shp      original file, 1 863 167 points : the full resolution (f)
  departements-20180101_h.shp    tolerance 0.2 km, 60 235 points
  departements-20180101_i.shp    tolerance 1 km, 17 424 points

With --departements.lines.resolution auto, glgrib reads the _i file down to about 1 km per
pixel, then the _h file, then the original below about 0.2 km per pixel. The default
(--departements.lines.resolution path) still reads the original file.

How
---
src/departementsSimplify/simplify.sh, made on 2026-12-27. The rings are cut into arcs where
the neighbours change, as TopoJSON does: a border shared by two départements is one arc,
simplified once (Douglas-Peucker), so no gap or overlap appears between neighbours. Islands
smaller than the tolerance squared are dropped (1347 at 0.2 km, 1549 at 1 km); rings that
would collapse keep their points. The attributes (.dbf) are unchanged.
