---
title: "glgrib text rendering: plan"
subtitle: "Fixes of STRING.md, Unicode, proportional fonts"
date: 2026-12-04
---

# 1. Goals and constraints

Fix the issues of `STRING.md` (section 7), add Unicode text, and allow
proportional fonts, without losing what works: one draw call per string
object, constant size on screen, every projection, rotation, alignment.

Constraints:

- **Debian package.** No network, no new mandatory run-time dependency if
  possible; data under a free licence (`fonts-dejavu-core` is in Debian main,
  Bitstream Vera licence).
- **Reference images.** About 30 test cases contain text. Each phase says
  whether outputs change; phases that change them are separate PRs with new
  references.
- **Browser (WebGL2).** No client-side index arrays, no compute shader, no
  `textureSize`-free assumptions that WebGL2 lacks; the design below works
  there unchanged.
- **Existing options** (`font.bitmap.path`, `font.bitmap.scale`,
  `font.color.*`) keep working.

# 2. Overview

| Phase | Content | Outputs change | Effort |
|---|---|---|---|
| A | Bug fixes and small points (no new feature) | slightly (only where text overlaps) | 1–2 days |
| B | Glyph table: every font described by per-glyph metrics; per-letter texture rectangle; old atlases converted at load | no (pixel-identical target) | 2–3 days |
| C | Unicode: UTF-8 decoding, code point → glyph, fallback glyph, extended atlases | no for ASCII | 2 days |
| D | Proportional fonts: advances, bearings, kerning, font-wide vertical metrics | yes when selected | 2 days |
| E | SDF atlases (DejaVu Sans, DejaVu Sans Mono) and their generator; outline/halo | yes when selected; default switch later | 3–4 days |
| F | Size units: 2D and 3D in the same unit | yes (decision) | 1 day |
| G | Optional: label collision handling (cities, contour labels, highs/lows) | yes when enabled | 3–5 days |

B is the foundation of C, D and E: once a font is a table of glyphs with
their own rectangle and metrics, Unicode is a larger table, a proportional
font is a table with different advances, and an SDF atlas is the same table
with another fragment shader.

# 3. Phase A: fixes

1. **Discard on alpha** (`FONT.fs`): `if (color.a < 0.004) discard;`
   instead of the test on the four components. Checked by hand (STRING.md,
   7.1). New test case `text_overlap` (two overlapping white strings).
2. **No client-side index arrays.** `String2D::render`, `String3D::render`:
   `glDrawArraysInstanced (GL_TRIANGLE_STRIP, 0, 4, len)`, the vertex shader
   already builds the corners from `gl_VertexID` (reorder to 0, 1, 3, 2 for
   the strip). Same change, as a separate commit, in `Field`, `FieldContour`,
   `FieldStream`, `FieldVertical`, `FieldScalar`, `Ticks` (outputs must stay
   identical).
3. **`update` with a longer string**: truncate to the reserved length
   instead of ignoring the call; warn once in debug mode.
4. **Pole**: in `FONT.vs`, when `|north × P|` is tiny, take East from the
   longitude carried by the label (or `(0, 1, 0)` rotated by `A`), so that
   labels at the pole have a deterministic orientation.
5. **Title margin**: default `scene.title.y` 0.99 (or a small margin in
   `NW`/`N`/`NE`), so that the capitals do not touch the edge.
6. **`scene.text` frame**: document in the option that `x` runs from
   `1 − width / height` to 1 (right side), and add `scene.text.side`
   (`LEFT`/`RIGHT`, default `RIGHT` for compatibility).
7. **Opaque backgrounds**: keep, but see the halo of phase E, which is
   what contour labels need (readable over lines, without hiding neighbours).

Tests: all text test cases; only those where strings overlap may change
(`cities` at small scale, contour labels): check them by eye, update the
references.

# 4. Phase B: glyph table

## 4.1 Data

A font becomes:

```
struct Glyph { float u0, v0, u1, v1;      // rectangle in the atlas (texture units)
               float bx, by, w, h;        // box relative to the pen on the baseline (em units)
               float advance; };          // pen advance (em units)
class Font { std::vector<Glyph> glyphs;  std::unordered_map<char32_t,int> index;
             float ascender, descender, capHeight, lineGap;   // em units
             std::map<std::pair<int,int>,float> kerning;      // optional
             enum { BITMAP, SDF } kind;  float spread; ... };
```

For the existing BMP atlases, `Font::setup` builds this table from the red
grid as today: one glyph per cell, `advance = aspect`, box = cell,
`descender = posb`, `capHeight = 1 − posb − posu`. Nothing else changes, so
the outputs must stay pixel-identical (the test of the phase).

## 4.2 Layout and GPU data

`String::setup` places each glyph at `pen + (bx, by)` with size `(w, h)`
(scaled by the font scale) and moves the pen by `advance`; the string width
is the final pen position (used by the alignment, instead of `len × dx`).
Per letter, the instanced attributes become:

| Attribute | Content | Floats |
|---|---|---|
| `letterPos` | lower-left corner and size of the quad (font units) | 4 (unchanged) |
| `letterUV` | atlas rectangle `u0, v0, u1, v1` | 4 (replaces the rank, 1) |
| `letterXYZA` | anchor and angle | 4 (unchanged) |

48 bytes per letter instead of 36. The vertex shader passes the
interpolated texture coordinate to the fragment shader, which no longer
needs `xoff`, `yoff`, `nx`, `ny`, `aspect` and `scale` (the arrays limited to
30 entries disappear). `update` rewrites `letterPos` and `letterUV` (a few
hundred letters at most: negligible).

# 5. Phase C: Unicode

## 5.1 Proposal

- **Encoding** (decided 2026-12-05). Strings stay `std::string`,
  interpreted as **UTF-8** everywhere (options, GRIB/FA names, the cities
  database, titles, Perl/Tk). A small decoder in `String::setup` gives code
  points; a byte that does not start a valid UTF-8 sequence is taken as
  **Latin-1** (so ISO-8859-1 input, and Perl strings without the UTF-8 flag,
  work too). The layout works on code points: `len`, the space reserved for
  `update` (`Mapscale`, date, message) and its truncation count characters,
  never splitting a sequence. ASCII text is unchanged byte for byte.
- **Look-up** (decided 2026-12-05). `Font::index` maps a code point to a
  glyph; missing code points map to a **box** glyph, in every atlas
  (including the old bitmap atlases, where the box is added at load time),
  never to a blank, so that missing characters are visible.
- **Character set of the shipped atlases** (decided 2026-12-05, set "S2").
  545 characters:

  | Block | Code points | Use |
  |---|---|---|
  | ASCII | U+0020–007E | today's text |
  | Latin-1 | U+00A0–00FF | western European languages; `° ± µ ² ³ · ½` |
  | Latin Extended-A | U+0100–017F | Polish, Czech, Hungarian, Turkish, Baltic, Croatian… |
  | Romanian comma below | U+0218–021B | `Ș ș Ț ț` |
  | Greek | U+0384–03CE | letters with tonos (`ά έ ή`), `Δ θ σ ω µ` |
  | Cyrillic | U+0400–045F, U+0490–0491 | Russian, Ukrainian (`Ґ ґ`), Belarusian, Serbian, Bulgarian… |
  | Superscripts, subscripts | U+2070–207F, U+2080–208E | units (`m s⁻¹`), `CO₂` |
  | Symbols | ‰ ′ ″ − ≈ ≠ ≤ ≥ ∞ ℃ • … and 8 arrows | meteorology |

  DejaVu Sans has all of them (3 code points of the Greek range are
  unassigned in Unicode); DejaVu Sans Mono lacks only ℃ (write `°C`). The
  prototype (`tools/sdf_demo.py`), at 48 pixels per em with a 6-pixel
  distance spread, packs them into a **1088 × 1088** single-channel atlas
  (**1.2 MB**). The set is a plain list given to the generator: adding a
  block later means regenerating the atlases. Larger sets considered: with
  extended Cyrillic and Latin Extended Additional (Vietnamese), 959
  characters, 1536 × 1536 (2.4 MB), but DejaVu Sans Mono lacks extended
  Cyrillic.
- **Old atlases.** They keep ASCII; other code points get the box (adding
  accented glyphs would need the font they were drawn from, which is
  unknown).
- **Out of scope, on purpose.** Scripts that need shaping (Arabic, Hebrew
  right-to-left, Indic) and CJK (thousands of glyphs). They would need
  run-time FreeType with a glyph cache and HarfBuzz (both available in
  Debian); the glyph table of phase B is the right interface for it, so it
  can be added later without touching the layout or the shaders.

## 5.2 Data that would benefit

The cities database holds 11,286 names, all transliterated to ASCII
(`Lodz`, `Krakow`); with Unicode, native names (`Łódź`, `Kraków`,
`Москва`) can be loaded from a new column. Units (`°C`, `m s⁻¹`), Greek
letters in field names, and user titles are the other uses.

![Fixed width (top, DejaVu Sans Mono, the current model) and proportional width with kerning (bottom, DejaVu Sans), with characters out of ASCII. Proportional text is 8 % narrower on this sample.](fig/proportional.png)

# 6. Phase D: proportional fonts

What changes with respect to the fixed grid:

1. **Advances** per glyph (from the font: `hmtx`), instead of one `dx`.
2. **Bearings**: each glyph box is placed relative to the pen
   (`bx`, `by`), so that descenders hang below the baseline and narrow
   glyphs (`i`, `l`) are not centred in a wide cell. (The first version of
   the prototype ignored them: the `g` stood on the baseline.)
3. **Kerning** pairs (`AV`, `Wy`, `To`: from the font `kern`/`GPOS` tables
   via FreeType `FT_Get_Kerning`, stored in the font file), applied between
   consecutive glyphs.
4. **Vertical metrics** from the font (ascender, descender, cap height)
   instead of measuring `i` and `F`: alignments `N`/`C`/`S` keep their
   meaning (cap top, middle of the capitals, baseline).
5. **Width** of a string = final pen position: used by the alignment
   (`C`, `E`), by `Colorbar`/`Ticks` (label boxes), and by the collision
   handling of phase G.
6. **Tabular digits.** Numbers in tick labels and colour bars should keep
   their columns aligned: DejaVu Sans has tabular digits by default (all
   digits have the same advance), so no special case is needed; check it
   for other fonts.

Option: `font.path` (an atlas: `fonts/08.bmp`, or a new
`fonts/dejavu-sans.sdf` with its metrics file); the default stays
`fonts/08.bmp` until phase E is accepted.

# 7. Phase E: SDF atlases

## 7.1 Why

A signed-distance-field atlas stores, for each texel, the distance to the
glyph outline. Sampled with bilinear filtering and thresholded in the
fragment shader (`smoothstep` over about one screen pixel, from `fwidth`),
it gives sharp edges at every size from a single atlas: it removes the
aliasing and blur of STRING.md 7.2, and gives outlines and halos for free
(a second threshold), which is the readable alternative to the opaque
background boxes.

![Left: current atlas `fonts/08.bmp`, bilinear, drawn at 10, 16, 28 and 64 pixels per em; right: SDF atlas of DejaVu Sans (48 pixels per em, spread 6), rendered as the proposed shader would (prototype, magnified 2 times). The fonts differ (the bitmap is a serif monospaced font): compare the edges, not the shapes.](fig/sdf.png)

At small sizes (≤ 10 pixels) SDF text is slightly softer than a hinted
bitmap; the halo and a minimum size per label type compensate. Multi-channel
SDF (MSDF) keeps sharp corners at large sizes; plain SDF is enough for
labels and needs only one channel.

## 7.2 Generator

`tools/fontatlas` (C++, FreeType ≥ 2.11, which has `FT_RENDER_MODE_SDF` and
`FT_Get_Kerning`; FreeType 2.13 is installed): input a TTF and a character
set, output `NAME.sdf.png` (R8) and `NAME.sdf.txt` (header: em size,
spread, ascender, descender, cap height, line gap; one line per glyph:
code point, `u0 v0 u1 v1`, `bx by w h`, advance; one line per kerning
pair). It runs at development time, the generated files are committed in
`share/glgrib/fonts`, so the package does not depend on FreeType at build
or run time. (`tools/sdf_demo.py` does the same in Python for the
feasibility study.)

Shipped: DejaVu Sans and DejaVu Sans Mono (and optionally Bold), about
1.2 MB each.

## 7.3 Shader

`FONT.fs` gets a `kind` uniform: `BITMAP` (today's look-up, alpha `1 − a`)
or `SDF`:

```glsl
float d = texture (tex, uv).r;                      // 0.5 on the outline
float w = fwidth (d);
float ink  = smoothstep (0.5 - w, 0.5 + w, d);
float halo = smoothstep (0.5 - halo_width - w, 0.5 - halo_width + w, d);
color = mix (color1 * halo, color0, ink);           // color1 : halo colour (alpha 0 : none)
if (color.a < 0.004) discard;
```

Options: `font.halo.width` (0: none), the halo colour being
`font.color.background` (today it fills the box).

# 8. Phase F: size units (decision)

Today 2D text is `scale` × window height and 3D labels are 500 × `scale`
pixels. Two choices:

- **(a) Fraction of the window height for both**: 3D labels become
  `scale` × window height (×1.6 at 800 pixels for the same `scale`): text and
  labels grow together with the window, like the rest of the 2D
  decorations. Defaults of the 3D label options divided by 1.6 to keep
  today's look at 800 pixels.
- **(b) Pixels for both** (`font.size` in pixels, `font.bitmap.scale` kept
  as a deprecated alias): predictable on screen, independent of the window.

Recommendation: (a), less surprising for offscreen images of various sizes.
All references with 3D labels change if the defaults are not adjusted.

# 9. Phase G (optional): collision handling

For `String3D` objects with many labels (cities, contour labels, highs and
lows): each frame where the view changed, project the anchors, sort by
priority (city size, contour level, extremum depth), and keep a label only
if its screen box (known from the string width of phase D) does not
overlap a kept one (screen grid of occupied cells, greedy); hidden labels
get a per-label visibility attribute. CPU cost: a few thousand labels per
view change, negligible. A label already shown gets a small priority bonus,
so that labels do not flicker at the threshold while zooming.

Decided 2026-12-05: done after C–F (it needs the exact widths of
proportional strings), as an option per kind of label (for instance
`cities.labels.collision.on`), **off by default**: outputs change only when
it is enabled.

# 10. Tests

| Phase | New test cases | References |
|---|---|---|
| A | `text_overlap` | text cases with overlaps (by eye) |
| B | — | all identical (pixel comparison of the ~30 text cases) |
| C | `text_unicode` (accents, Greek, Cyrillic, symbols, a missing glyph) | identical for ASCII |
| D | `text_proportional` (alignment of proportional strings, kerning) | identical when not selected |
| E | `text_sdf` (sizes 8 to 100 pixels, halo), `cities_sdf` | identical when not selected |
| F | — | all cases with 3D labels, unless defaults adjusted |
| G | `cities_collision` (zoom out) | identical when off |

# 11. Decisions to confirm

1. ~~UTF-8 everywhere for strings (options, GRIB/FA names, database).~~
   **Decided 2026-12-05**: UTF-8, Latin-1 fallback for invalid bytes, box
   for missing characters (5.1).
2. ~~The character set of 5.1 (and Cyrillic in it).~~ **Decided
   2026-12-05**: set S2, 545 characters (5.1).
3. ~~DejaVu Sans / Sans Mono as the shipped SDF fonts; generated atlases
   committed, generator not built by default.~~ **Decided 2026-12-05.**
4. ~~Default font: keep `fonts/08.bmp` until E is in, then switch to DejaVu
   Sans SDF (all text references change once).~~ **Decided 2026-12-05.**
5. ~~Size units: (a) or (b) of section 8.~~ **Decided 2026-12-05**: (a),
   fraction of the window height for 2D and 3D, defaults adjusted.
6. ~~Phase G now or later.~~ **Decided 2026-12-05**: later, after C–F;
   optional (an option per kind of label, off by default).

Proposed order of PRs: A, B, C + D, E, F, G.
