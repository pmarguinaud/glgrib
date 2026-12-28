# 9. Text

All text (titles, colour bar, labels on the map, station plots) is drawn by `String`
(`String.cc`, `FONT.vs`, `FONT.fs`) from a *font atlas*: an image holding the glyphs, and a text
file of metrics.

## Font atlases

`src/fontAtlas/fontatlas` makes an atlas from a TrueType or OpenType font with FreeType:

```sh
fontatlas --sdf 8 DejaVuSans.ttf dejavu-sans.sdf 48
```

- **NAME.png**: the glyphs packed in a grayscale image, the em 48 pixels high. With `--sdf SPREAD`,
  the image is a *signed distance field*: 128 on the outline, brighter inside, 128/SPREAD per pixel
  of the atlas, 0 beyond SPREAD pixels outside;
- **NAME.txt**: for each glyph its code point, its rectangle in the atlas, its box relative to the
  pen on the baseline, its advance; then the kerning pairs; lengths in em units.

The character set (542 characters: Latin, Greek, Cyrillic, punctuation, symbols such as `°`, `≥`,
`−`, arrows, superscripts) is fixed in the tool; `--all` takes every character of the font (the
weather symbols). The shipped atlases are `fonts/dejavu-sans.sdf` (default), `dejavu-sans-mono.sdf`
and `wx-symbols.sdf` (WMO weather symbols, from MetPy, CC BY 4.0); plain atlases without SDF and
the former monospaced bitmaps `fonts/01.bmp` to `16.bmp` (ASCII only) are still read.

## Laying out a string

A string is decoded from UTF-8 into code points (`Utf8.h`). Each code point is mapped to its glyph
(a box for a character outside the atlas, nothing for control characters); the pen advances by the
advance of the glyph plus the kerning of the pair. The size of a line of text is
`font.bitmap.scale` times the window height. Each glyph becomes a quad, with its texture rectangle
and its offset from the anchor of the string; the anchor is a point of the window (2D text) or a
point of the globe projected like the rest (labels).

## Drawing with a distance field

In `FONT.fs`, the value read in the atlas gives the distance to the outline, in pixels once
scaled by the size on screen. The fragment is inked when the distance is positive, with an
antialiased edge over one pixel (`fwidth` of the distance): the letters stay sharp at any size,
where a magnified bitmap blurs and a reduced one drops strokes. A *halo* is the same test moved
outwards by `font.halo.width`: the background colour is drawn where the distance is above
−halo, the ink above 0. Without a halo, a box of the background colour is drawn behind the string.

## Labels on the map and collisions

Labels are drawn in front of the map. With `labels.collision.on`, `String` computes the screen box
of every label when the view changes, and draws a label only if its box (with a margin of one
pixel) meets no box drawn before; the boxes are kept in a grid of 64-pixel cells so that the test
looks at a few cells only. The order of the labels is: their priority (for cities, the
population), then the labels already shown (so that labels do not flicker at a threshold while
zooming), then their rank.

## See also

- User manual, [chapter 6](../user/06-texts.md)
- Study: `share/doc/string` (`STRING.pdf`, `PLAN.pdf`, `RESULTS.pdf`)
