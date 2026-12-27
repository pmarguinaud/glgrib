
ifeq ($(DEB_BUILD_ARCH), )
RPATH=-Wl,-rpath,$(ROOT)/lib
endif

LIBS_GLGRIB=-lpng -ljpeg -lreadline -lncurses -ltinfo -lssl -lcrypto -lpthread \
    -lsqlite3 -lcurl -lshp -leccodes -lnetcdf_c++4 -lnetcdf -lLFI
LIBS_LFI=-lsqlite3 -lcurl

ifneq ($(DEB_CFLAGS), )
CFLAGS_USER=$(DEB_CFLAGS)
endif

ifneq ($(DEB_CXXFLAGS), )
CXXFLAGS_USER=$(DEB_CXXFLAGS)
endif

ifneq ($(DEB_LDFLAGS), )
LDFLAGS_USER=$(DEB_LDFLAGS)
endif

CFLAGS=-fPIC -O2 -I$(TOP)/include $(CFLAGS_USER)

CXXFLAGS_BASE=-fPIC -fopenmp -std=c++11 -Wall $(CXXFLAGS_USER)

CXXFLAGS=$(CXXFLAGS_BASE) -O0 -g -DGLGRIB_CHECK_BOUND
CXXFLAGS=$(CXXFLAGS_BASE) -O2 

# libglGrib.so links OpenGL (GLVND's libOpenGL, no GLEW) but no backend library; the
# backends are plugins (src/glGrib/makefile), each with its own libraries
LIBS_GLGRIB+=-lOpenGL -ldl
LIBS_BACKEND_glfw=-lglfw -lX11
LIBS_BACKEND_egl=-lEGL -lgbm

LDFLAGS=-fopenmp -lglGrib -L$(TOP)/lib $(RPATH) -lLFI $(LDFLAGS_USER)

