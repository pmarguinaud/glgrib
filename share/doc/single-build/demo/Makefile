# One library (libdemo.so) and one executable (demo), with the backends of
# BACKENDS : "glfw egl" (default), "glfw" or "egl". Each configuration is built in
# its own directory : build/egl-glfw, build/glfw, build/egl.
#
#   make                  # both backends
#   make BACKENDS=egl     # EGL alone : no GLFW, hence no X11 library
#   make BACKENDS=glfw    # GLFW alone : no EGL, no GBM
#   make all3             # the three configurations
#
# OpenGL comes from GLVND's libOpenGL (pkg-config opengl) in every configuration,
# not from libGL : libGL would also bring GLX in, which only GLFW needs, and GLFW
# loads it by itself.

BACKENDS ?= glfw egl

empty :=
space := $(empty) $(empty)
B      = build/$(subst $(space),-,$(strip $(sort $(BACKENDS))))

PKGS = opengl libpng
OBJS = render.o backend.o
DEFS =

ifneq ($(filter glfw,$(BACKENDS)),)
PKGS += glfw3
OBJS += backend_glfw.o
DEFS += -DDEMO_WITH_GLFW
endif

ifneq ($(filter egl,$(BACKENDS)),)
PKGS += egl gbm
OBJS += backend_egl.o
DEFS += -DDEMO_WITH_EGL
endif

CXX     ?= g++
CXXFLAGS = -std=c++11 -O2 -g -Wall -fPIC $(DEFS) $(shell pkg-config --cflags $(PKGS))
LIBS     = $(shell pkg-config --libs $(PKGS))

all: $(B)/demo

$(B)/libdemo.so: $(addprefix $(B)/,$(OBJS))
	$(CXX) -shared -o $@ $^ $(LIBS)

$(B)/demo: $(B)/main.o $(B)/libdemo.so
	$(CXX) -o $@ $(B)/main.o -L$(B) -ldemo -Wl,-rpath,'$$ORIGIN'

$(B)/%.o: %.cc gl.h demo.h
	@mkdir -p $(B)
	$(CXX) $(CXXFLAGS) -c $< -o $@

all3:
	$(MAKE) BACKENDS="glfw egl"
	$(MAKE) BACKENDS=glfw
	$(MAKE) BACKENDS=egl

check: all3
	./check.sh build/egl-glfw
	./check.sh build/glfw
	./check.sh build/egl

clean:
	rm -rf build *.png

.PHONY: all all3 check clean
