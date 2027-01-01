# libglGrib: everything but the backends (no GLFW, EGL or X11)

set (GLGRIB_SOURCES
  ArrowKey.cc Backend.cc Bitmap.cc Border.cc Cities.cc Coast.cc Colorbar.cc
  ConstrainedDelaunay.cc Container.cc ContainerNetCDF.cc DBase.cc Departements.cc Field.cc
  FieldContour.cc FieldIsoFill.cc FieldParticle.cc FieldScalar.cc FieldStream.cc
  FieldVector.cc
  FieldVertical.cc FillClasses.cc Levels.cc Json.cc Styles.cc FitPolynomial.cc Font.cc GSHHG.cc GeoPoints.cc Geometry.cc GridPoints.cc GridSymbols.cc GridValues.cc
  GeometryGaussian.cc GeometryLambert.cc GeometryLatLon.cc GeometryProjected.cc Grid.cc Grok.cc
  Image.cc KdTree.cc Land.cc Landscape.cc LineStrips.cc Lines.cc Loader.cc MD5.cc Mapscale.cc
  Jpeg.cc OpenGL.cc Options.cc Outline.cc Palette.cc Png.cc Points.cc Program.cc
  Projection.cc Render.cc Resolve.cc Rivers.cc SQLite.cc Scanning.cc Scene.cc Section.cc Shader.cc Symbols.cc HiLo.cc LabelCollision.cc TextData.cc Units.cc UserLines.cc VectorStyle.cc
  ShapeLib.cc Shell.cc ShellInterpreter.cc ShellRegular.cc String.cc
  Subdivide.cc Test.cc Ticks.cc View.cc WindowDiffSet.cc
  WindowReviewSet.cc WindowSet.cc
)

add_library (glGrib SHARED ${GLGRIB_SOURCES})
set_target_properties (glGrib PROPERTIES VERSION 0 SOVERSION 0)

if (GLGRIB_CHECK_BOUND)
  target_compile_definitions (glGrib PUBLIC GLGRIB_CHECK_BOUND)
endif ()

target_compile_options (glGrib PRIVATE -Wall)

target_include_directories (glGrib
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

# OpenGL is public: the headers call OpenGL functions inline
# ecCodes, OpenSSL and SQLite3 are public: the headers include eccodes.h
# (Handle.h, Loader.h, ...), openssl/evp.h (MD5.h) and sqlite3.h (SQLite.h)
target_link_libraries (glGrib
  PUBLIC
    OpenMP::OpenMP_CXX
    OpenGL::OpenGL
    glgrib::eccodes
    OpenSSL::SSL OpenSSL::Crypto
    ${GLGRIB_SQLITE3}
  PRIVATE
    LFI
    ${CMAKE_DL_LIBS}
    PNG::PNG
    JPEG::JPEG
    PkgConfig::READLINE
    Threads::Threads
    CURL::libcurl
    PkgConfig::SHAPELIB
    PkgConfig::NETCDF_CXX4
)

install (TARGETS glGrib
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
          NAMELINK_COMPONENT dev
)

# Backend plugins

if (GLGRIB_WITH_GLFW)
  glgrib_add_plugin (glfw
    SOURCES BackendGLFW.cc Window.cc WindowOffscreen.cc
    LIBS    glfw X11::X11
  )
endif ()

if (GLGRIB_WITH_EGL)
  glgrib_add_plugin (egl
    SOURCES BackendEGL.cc Batch.cc
    LIBS    OpenGL::EGL PkgConfig::GBM
  )
endif ()

# glgrib; glgrib-glfw and glgrib-egl are links to it, which choose their
# backend by default (glGrib.cc), each with its own man page

add_executable (glgrib glGrib.cc)
target_compile_options (glgrib PRIVATE -Wall)
target_link_libraries (glgrib PRIVATE glGrib)
install (TARGETS glgrib RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
glgrib_add_manpage (glgrib glgrib)

foreach (name glfw egl)
  add_custom_command (
    TARGET glgrib POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E create_symlink glgrib glgrib-${name}
    WORKING_DIRECTORY ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}
    VERBATIM
  )
  # CMake < 3.21 does not install symbolic links with install (FILES)
  install (CODE "
    file (CREATE_LINK glgrib \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}/glgrib-${name}\" SYMBOLIC)
    message (STATUS \"Installing: \$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}/glgrib-${name} -> glgrib\")
  ")
  glgrib_add_manpage (glgrib-${name} glgrib glgrib-${name})
endforeach ()

# Shaders: expand.pl inlines the #include directives of shaders/src/*.{vs,fs,gs}
# into <build>/share/glgrib/shaders

file (GLOB shader_sources CONFIGURE_DEPENDS
  ${CMAKE_CURRENT_SOURCE_DIR}/shaders/src/*.vs
  ${CMAKE_CURRENT_SOURCE_DIR}/shaders/src/*.fs
  ${CMAKE_CURRENT_SOURCE_DIR}/shaders/src/*.gs
  ${CMAKE_CURRENT_SOURCE_DIR}/shaders/src/*.cs
)
file (GLOB_RECURSE shader_includes CONFIGURE_DEPENDS
  ${CMAKE_CURRENT_SOURCE_DIR}/shaders/include/*
  ${CMAKE_CURRENT_SOURCE_DIR}/shaders/src/*.h
)

set (shader_dir ${CMAKE_BINARY_DIR}/share/glgrib/shaders)
set (shader_outputs)
foreach (src ${shader_sources})
  get_filename_component (name ${src} NAME)
  list (APPEND shader_outputs ${shader_dir}/${name})
endforeach ()

add_custom_command (
  OUTPUT  ${shader_outputs}
  COMMAND ${CMAKE_COMMAND} -E make_directory ${shader_dir}
  COMMAND ${PERL_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/shaders/expand.pl ${CMAKE_BINARY_DIR}
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/shaders/expand.pl ${shader_sources} ${shader_includes}
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
  COMMENT "Expanding shaders"
  VERBATIM
)

add_custom_target (shaders ALL DEPENDS ${shader_outputs})

install (DIRECTORY ${shader_dir} DESTINATION ${CMAKE_INSTALL_DATADIR}/glgrib)
