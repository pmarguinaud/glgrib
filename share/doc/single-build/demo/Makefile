# One executable (demo), one library (libdemo.so) and one plugin per backend,
# loaded with dlopen at run time. The build directory has the layout of an
# installation :
#
#   build/bin/demo                       links libdemo.so (rpath $ORIGIN/../lib)
#   build/lib/libdemo.so                 OpenGL, libpng, libdl : no GLFW, no EGL, no X11
#   build/lib/demo-backends/glfw.so      libdemo.so + libglfw (libX11)
#   build/lib/demo-backends/egl.so       libdemo.so + libEGL + libgbm
#
#   make                           # everything
#   make BACKENDS=egl              # plugins to build (default "glfw egl"); the
#                                  # executable and libdemo.so are always the same
#   make install PREFIX=/some/dir  # copy bin/ and lib/ into PREFIX
#   make check                     # see check.sh
#
# OpenGL comes from GLVND's libOpenGL (pkg-config opengl), linked by libdemo.so
# only : the plugins call no OpenGL function themselves.

BACKENDS ?= glfw egl
PREFIX   ?= /usr/local

B = build
O = $(B)/obj

CXX     ?= g++
CXXFLAGS = -std=c++11 -O2 -g -Wall -fPIC

CORE_PKGS = opengl libpng
glfw_PKGS = glfw3
egl_PKGS  = egl gbm

PLUGINS = $(addprefix $(B)/lib/demo-backends/,$(addsuffix .so,$(BACKENDS)))

all: $(B)/bin/demo $(PLUGINS)

# libdemo.so : the soname lets the plugins' DT_NEEDED match the library already loaded
$(B)/lib/libdemo.so: $(O)/render.o $(O)/backend.o
	@mkdir -p $(@D)
	$(CXX) -shared -Wl,-soname,libdemo.so -o $@ $^ $(shell pkg-config --libs $(CORE_PKGS)) -ldl

$(B)/bin/demo: $(O)/main.o $(B)/lib/libdemo.so
	@mkdir -p $(@D)
	$(CXX) -o $@ $(O)/main.o -L$(B)/lib -ldemo -Wl,-rpath,'$$ORIGIN/../lib'

# A plugin : exports demo_backend_abi and demo_backend_create only (-fvisibility=hidden)
$(B)/lib/demo-backends/%.so: $(O)/backend_%.o $(B)/lib/libdemo.so
	@mkdir -p $(@D)
	$(CXX) -shared -o $@ $< -L$(B)/lib -ldemo -Wl,-rpath,'$$ORIGIN/..' $(shell pkg-config --libs $($*_PKGS))

$(O)/backend_%.o: backend_%.cc gl.h demo.h
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -fvisibility=hidden $(shell pkg-config --cflags $($*_PKGS)) -c $< -o $@

$(O)/%.o: %.cc gl.h demo.h
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) $(shell pkg-config --cflags $(CORE_PKGS)) -c $< -o $@

install: all
	mkdir -p $(PREFIX)
	cp -a $(B)/bin $(B)/lib $(PREFIX)/

check: all
	./check.sh

clean:
	rm -rf build check *.png

.PHONY: all install check clean
