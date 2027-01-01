
TOP=../..

include $(TOP)/makefile.inc

# One library, libglGrib.so, and one plugin per backend, loaded at run time
# (include/glGrib/Backend.h) :
#
#   lib/libglGrib.so.0               no GLFW, EGL or X11
#   lib/glgrib/backends/glfw.so      Window, WindowOffscreen; libglfw
#   lib/glgrib/backends/egl.so       Batch; libEGL, libgbm
#   bin/glgrib                       glgrib-glfw, glgrib-egl : links to glgrib
#
# BACKENDS : plugins to build (default : glfw egl)

BACKENDS ?= glfw egl

O=obj

OBJECTS=$(O)/Grok.o $(O)/DBase.o $(O)/ShellInterpreter.o $(O)/Scanning.o $(O)/ShellRegular.o $(O)/Container.o $(O)/ContainerNetCDF.o $(O)/WindowDiffSet.o \
	$(O)/WindowSet.o $(O)/Ticks.o $(O)/FitPolynomial.o $(O)/FieldIsoFill.o $(O)/FillClasses.o $(O)/Levels.o $(O)/Json.o $(O)/Styles.o $(O)/Subdivide.o $(O)/ConstrainedDelaunay.o $(O)/Land.o \
	$(O)/SQLite.o $(O)/Test.o $(O)/Cities.o $(O)/Points.o $(O)/GridPoints.o $(O)/GridSymbols.o $(O)/GridValues.o $(O)/Symbols.o $(O)/HiLo.o $(O)/LabelCollision.o $(O)/TextData.o $(O)/Units.o $(O)/UserLines.o $(O)/VectorStyle.o $(O)/ShapeLib.o $(O)/Departements.o $(O)/Mapscale.o $(O)/ArrowKey.o $(O)/Section.o $(O)/Outline.o \
	$(O)/Rivers.o $(O)/Border.o $(O)/Lines.o $(O)/GSHHG.o $(O)/Image.o $(O)/Resolve.o $(O)/FieldContour.o \
	$(O)/FieldVector.o $(O)/FieldScalar.o $(O)/GeometryLambert.o $(O)/Projection.o $(O)/Colorbar.o $(O)/Font.o \
	$(O)/String.o $(O)/GeometryLatLon.o $(O)/Geometry.o $(O)/GeometryGaussian.o $(O)/GeometryProjected.o \
	$(O)/Options.o $(O)/Shell.o $(O)/Bitmap.o $(O)/Landscape.o $(O)/Palette.o $(O)/Field.o $(O)/Loader.o \
	$(O)/LineStrips.o $(O)/Program.o $(O)/View.o $(O)/OpenGL.o $(O)/Png.o $(O)/Jpeg.o $(O)/Scene.o $(O)/Coast.o $(O)/Grid.o \
	$(O)/Shader.o $(O)/FieldStream.o $(O)/FieldParticle.o $(O)/WindowReviewSet.o $(O)/GeoPoints.o $(O)/Render.o $(O)/MD5.o \
	$(O)/KdTree.o $(O)/FieldVertical.o $(O)/Backend.o

OBJECTS_glfw=$(O)/BackendGLFW.o $(O)/Window.o $(O)/WindowOffscreen.o
OBJECTS_egl=$(O)/BackendEGL.o $(O)/Batch.o

PLUGINS=$(addprefix $(TOP)/lib/glgrib/backends/,$(addsuffix .so,$(BACKENDS)))

all: make_binaries make_shaders

make_binaries: $(TOP)/bin/glgrib $(TOP)/lib/libglGrib.so.0 $(PLUGINS)
	@\ln -sf glgrib $(TOP)/bin/glgrib-glfw
	@\ln -sf glgrib $(TOP)/bin/glgrib-egl

make_shaders: 
	@./shaders/expand.pl $(TOP)

$(TOP)/lib/libglGrib.so.0: $(OBJECTS)
	g++ -shared  $(RPATH) -Wl,-soname,libglGrib.so.0 -o $(TOP)/lib/libglGrib.so.0 $(OBJECTS) -L$(TOP)/lib -lLFI $(LIBS_GLGRIB) $(LDFLAGS_USER)
	@\ln -sf libglGrib.so.0 $(TOP)/lib/libglGrib.so

# A plugin links libglGrib.so, which is already loaded when the plugin is;
# --no-undefined : every library a plugin needs must be on its link line
PLUGIN_LIBS=-L$(TOP)/lib -lglGrib $(LIBS_BACKEND_$(basename $(@F))) -lOpenGL -Wl,--no-undefined $(LDFLAGS_USER)

$(TOP)/lib/glgrib/backends/glfw.so: $(OBJECTS_glfw) $(TOP)/lib/libglGrib.so.0
	@mkdir -p $(@D)
	g++ -shared $(RPATH) -o $@ $(OBJECTS_glfw) $(PLUGIN_LIBS)

$(TOP)/lib/glgrib/backends/egl.so: $(OBJECTS_egl) $(TOP)/lib/libglGrib.so.0
	@mkdir -p $(@D)
	g++ -shared $(RPATH) -o $@ $(OBJECTS_egl) $(PLUGIN_LIBS)

$(TOP)/bin/glgrib: glGrib.cc $(TOP)/lib/libglGrib.so.0
	g++ $(CXXFLAGS) -o $(TOP)/bin/glgrib glGrib.cc $(LDFLAGS) -I$(TOP)/include

$(O)/%.o: %.cc
	@mkdir -p $(O)
	g++ $(CXXFLAGS) -o $@ -c $< -I$(TOP)/include

clean: 
	\rm -rf $(O) $(TOP)/lib/libglGrib.so* $(TOP)/lib/glgrib $(TOP)/bin/glgrib $(TOP)/bin/glgrib-glfw $(TOP)/bin/glgrib-egl

.PHONY: all make_binaries make_shaders clean
