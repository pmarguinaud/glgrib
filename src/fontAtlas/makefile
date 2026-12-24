# fontatlas : offline generation of the font atlases of share/glgrib/fonts (DejaVu).
# Not part of the default build ; run "make" in this directory, then "make fonts"
# (and "make wx WXFONT=path/to/wx_symbols.ttf" for the weather symbols).
# Needs FreeType and libpng.

TOP=../..
FONTS=/usr/share/fonts/truetype/dejavu
# Weather symbols : MetPy's wx_symbols.ttf (CC BY 4.0, from the OGC World Weather Symbols),
# https://github.com/Unidata/MetPy/tree/main/src/metpy/plots/fonts
WXFONT=wx_symbols.ttf

all: fontatlas

fontatlas: fontatlas.cc
	$(CXX) -O2 -Wall -std=c++17 $$(pkg-config --cflags freetype2) -o $@ $< $$(pkg-config --libs freetype2) -lpng

fonts: fontatlas
	./fontatlas $(FONTS)/DejaVuSans.ttf $(TOP)/share/glgrib/fonts/dejavu-sans
	./fontatlas $(FONTS)/DejaVuSansMono.ttf $(TOP)/share/glgrib/fonts/dejavu-sans-mono
	./fontatlas --sdf 8 $(FONTS)/DejaVuSans.ttf $(TOP)/share/glgrib/fonts/dejavu-sans.sdf
	./fontatlas --sdf 8 $(FONTS)/DejaVuSansMono.ttf $(TOP)/share/glgrib/fonts/dejavu-sans-mono.sdf

wx: fontatlas
	./fontatlas --all $(WXFONT) $(TOP)/share/glgrib/fonts/wx-symbols
	./fontatlas --sdf 8 --all $(WXFONT) $(TOP)/share/glgrib/fonts/wx-symbols.sdf

clean:
	rm -f fontatlas
