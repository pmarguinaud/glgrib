from setuptools import setup, Extension
import os
import sys

# Top of the source tree, wherever setup.py is run from
TOP = os.path.abspath (os.path.join (os.path.dirname (os.path.abspath (__file__)), "..", "..", ".."))
prefix = TOP

debian = os.getenv ('DEB_BUILD_ARCH')

if (debian is not None):
  prefix = '/usr'

# glGrib.shell (lib/glGrib/shell.py, on the extension glGrib._shell) and
# glGrib.glfw (lib/glGrib/glfw.py, deprecated alias); glGrib is a namespace package
setup (
    name = "glGrib.shell",
    version = "0.2",
    package_dir = {'glGrib': 'lib/glGrib'},
    py_modules = ['glGrib.shell', 'glGrib.glfw'],
    ext_modules = [Extension ("glGrib._shell", ["shell.cc"], 
    include_dirs=[TOP + '/include'], 
    define_macros=[('GLGRIB_PREFIX', '"' + prefix + '"')],
    libraries=['glGrib'],
    library_dirs=[prefix + "/lib", TOP + "/lib"])],
  );
