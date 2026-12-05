# fontatlas : offline generation of the font atlases of share/glgrib/fonts (DejaVu).
# Not part of the default build ; run "make" in this directory, then "make fonts".
# Needs FreeType and libpng.

TOP=../..
FONTS=/usr/share/fonts/truetype/dejavu

all: fontatlas

fontatlas: fontatlas.cc
	$(CXX) -O2 -Wall -std=c++17 $$(pkg-config --cflags freetype2) -o $@ $< $$(pkg-config --libs freetype2) -lpng

fonts: fontatlas
	./fontatlas $(FONTS)/DejaVuSans.ttf $(TOP)/share/glgrib/fonts/dejavu-sans
	./fontatlas $(FONTS)/DejaVuSansMono.ttf $(TOP)/share/glgrib/fonts/dejavu-sans-mono
	./fontatlas --sdf 8 $(FONTS)/DejaVuSans.ttf $(TOP)/share/glgrib/fonts/dejavu-sans.sdf
	./fontatlas --sdf 8 $(FONTS)/DejaVuSansMono.ttf $(TOP)/share/glgrib/fonts/dejavu-sans-mono.sdf

clean:
	rm -f fontatlas
