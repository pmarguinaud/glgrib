# glgrib-bufr2nc : BUFR observations into CF netCDF files for glgrib --geopoints

TOP=../..

include $(TOP)/makefile.inc

all: $(TOP)/bin/glgrib-bufr2nc

$(TOP)/bin/glgrib-bufr2nc: bufr2nc.cc
	$(CXX) $(CXXFLAGS) -o $@ $< -leccodes -lnetcdf -fopenmp $(LDFLAGS_USER)

clean:
	\rm -f $(TOP)/bin/glgrib-bufr2nc
