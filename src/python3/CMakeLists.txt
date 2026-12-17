# Python extension glGrib.glfw

find_package (Python3 REQUIRED COMPONENTS Interpreter Development.Module)

# Install directory: Python's own directory when installing in /usr,
# <prefix>/<libdir>/pythonX.Y/site-packages otherwise (add it to PYTHONPATH),
# as the Perl modules; a value given with -D is kept.
if ("${CMAKE_INSTALL_PREFIX}" STREQUAL "/usr")
  set (python_dir ${Python3_SITEARCH})
else ()
  set (python_dir ${CMAKE_INSTALL_LIBDIR}/python${Python3_VERSION_MAJOR}.${Python3_VERSION_MINOR}/site-packages)
endif ()

if (NOT GLGRIB_PYTHON_INSTALL_DIR STREQUAL "")
  set (python_dir ${GLGRIB_PYTHON_INSTALL_DIR})
endif ()

Python3_add_library (python_glfw MODULE WITH_SOABI glfw/glfw.cc)

target_compile_definitions (python_glfw PRIVATE GLGRIB_PREFIX="${CMAKE_INSTALL_PREFIX}")
target_link_libraries (python_glfw PRIVATE glGrib)

# Build tree: <build>/python3/glGrib/glfw.<soabi>.so, usable with
# PYTHONPATH=<build>/python3
set_target_properties (python_glfw PROPERTIES
  OUTPUT_NAME glfw
  LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/python3/glGrib
)

install (TARGETS python_glfw
  LIBRARY DESTINATION ${python_dir}/glGrib
)
