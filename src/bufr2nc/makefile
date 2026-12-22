# glgrib-bufr2nc : BUFR observations into CF netCDF files for glgrib --geopoints

TOP=../..

include $(TOP)/makefile.inc

all: $(TOP)/bin/glgrib-bufr2nc $(TOP)/bin/glgrib-bufrdc2eccodes

$(TOP)/bin/glgrib-bufr2nc: bufr2nc.cc
	$(CXX) $(CXXFLAGS) -o $@ $< -leccodes -lnetcdf -fopenmp $(LDFLAGS_USER)

$(TOP)/bin/glgrib-bufrdc2eccodes: glgrib-bufrdc2eccodes
	cp $< $@

clean:
	\rm -f $(TOP)/bin/glgrib-bufr2nc $(TOP)/bin/glgrib-bufrdc2eccodes
