---
title: "glgrib vector fields: fixes of V8, V9 and V11"
subtitle: "branch vector-fixes, against master (ed37a516)"
date: 2026-12-10
---

# Summary

The study of `FieldVector` (VECTOR.pdf) found 11 problems. This branch fixes the three small
ones: V8 (an abort on missing values), V9 (the norm hidden by the landscape or by a masked
scalar field) and V11 (dead code). The images are made with both builds by
`tools/run.sh DIR missing shared fixes`, and assembled by `tools/fixes.py`.

| # | Problem | Fix | Evidence |
|---|---------|-----|----------|
| V8 | v missing where u is valid: glgrib aborts | a point is missing when u or v is missing, each compared with its own missing value; no exception | figure 1, test `vector_missing_v` |
| V9 | norm drawn at 0.99 times the scale of the field, under the landscape | drawn at the scale of the field, its depth pushed back by `glPolygonOffset` so that lines at the same scale stay in front | figure 2 |
| V9 | uniforms of `SCALAR` not reset: a masked scalar field hides the norm | every uniform of the shared program is set | figure 3, test `vector_norm_mask` |
| V11 | `(valmax || 1.0f)`, `vector_vs.alpha` | removed | the 23 vector and stream tests |

# V8: missing values

`Loader::uv2nd`, used by vector and stream fields, threw `"Inconsistent domain definition for
U/V"` where u was valid and v missing. The exception was thrown inside an OpenMP loop: it
cannot leave the parallel region and the program aborts (`terminate called...`, signal 6). It
also compared v with the missing value of u.

Now a point is missing when either component is missing, each compared with its own missing
value. The direction of missing points is set again after `applyUVangle`, which turns every
value. With v missing in a box, the image is pixel for pixel the image with u and v missing.

![Left: master. Right: this branch. Top: v missing in a box of the global 1.5° grid. Bottom: v missing in a box of EURAT01.](fig/fix_missing.png)

The 1.5° v field with a box missing is added to the test data
(`glob15/lfpw_0_2_3_pl_850_v_box.grib2`, 35 KB), with the test `vector_missing_v`.

# V9: norm and landscape

The norm was drawn at 0.99 times the scale of the field, so that arrows and streamlines at the
same scale were drawn over it. But the landscape is at scale 1, and the tests put the fields at
1.01: the norm, at 0.9999, was under the landscape, while a scalar field at 1.01 is over it.

The norm is now drawn at the scale of the field, like a scalar field, and its depth is pushed
back with `glPolygonOffset (1, 64)`: lines at the same scale (arrows, streamlines) still pass
the depth test over it, and the landscape at scale 1 is behind it.

![Global 0.25° wind, field scale 1.01, with the landscape. Left: master. Right: this branch.](fig/fix_land.png)

# V9: uniforms shared with scalar fields

The norm is drawn with the `SCALAR` program of the scalar fields, which `scalar_t::render` did
not set entirely: `useVertexMask`, `smoothed`, `lreverse`, `dinteger`, `RGBAM` and `frame` kept
the value of the last scalar field drawn. After a scalar field with `scalar.mask.on`, the norm
of the vector field (which has no mask) was masked out. They are all set now.

![Frame 5 of a scalar field with `mask.on` followed by the norm of a vector field. Top: master and this branch. Bottom: the norm alone, unchanged.](fig/fix_shared.png)

The test `vector_norm_mask` renders this case over 6 frames.

# V11: dead code

- `d.vscale = ... / (meta_n.valmax || 1.0f)`: `||` gives a boolean, so the division was by 1.
  The shader divides by the maximum of the norm itself. The division is removed.
- `vector_vs.alpha` was always 1, and its test in `VECTOR.fs` never discarded. Removed.

# Tests

The 23 tests with a vector or stream field were run with master and with this branch:

- 15 give the same images (`streammotion` is not deterministic: two runs of the same build
  differ).
- In 8 tests with `--landscape.on`, the norm was hidden by the landscape on master. With the
  fix it would cover the landscape and the arrows; `--field[N].vector.norm.off` is added to
  these tests (`stream_eurat01`, `stream_glob025`, `stream_lambert`, `vector_glob25`,
  `vector_t1798`, `wind_arp`, `wind_glob25`, `wind_t1798`), and they give the images of master.
- In 4 tests without a landscape (`arome13`, `height_vector`, `small_aro`, `vector`), the norm
  is now 1 % larger, the size of the globe: textured areas move by about a pixel. Their
  references are updated.
- Two tests are added: `vector_missing_v` (V8) and `vector_norm_mask` (V9).

The other fields do not use `uv2nd`, the `VECTOR` program or the norm of a vector field.
