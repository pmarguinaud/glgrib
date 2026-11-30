# One library (libdemo.so) with both backends, one executable (demo).
#
# OpenGL comes from GLVND's libOpenGL (pkg-config opengl), not from libGL : libGL
# would also bring GLX in, which only GLFW needs, and GLFW loads it by itself.

PKGS     = glfw3 egl gbm opengl libpng
CXX     ?= g++
CXXFLAGS = -std=c++11 -O2 -g -Wall -fPIC $(shell pkg-config --cflags $(PKGS))
LIBS     = $(shell pkg-config --libs $(PKGS))

OBJS = render.o backend.o backend_glfw.o backend_egl.o

all: demo

libdemo.so: $(OBJS)
	$(CXX) -shared -o $@ $(OBJS) $(LIBS)

demo: main.o libdemo.so
	$(CXX) -o $@ main.o -L. -ldemo -Wl,-rpath,'$$ORIGIN'

%.o: %.cc gl.h demo.h
	$(CXX) $(CXXFLAGS) -c $<

check: demo
	./check.sh

clean:
	rm -f *.o libdemo.so demo *.png

.PHONY: all check clean
