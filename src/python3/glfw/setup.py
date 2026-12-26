from setuptools import setup, Extension
import os
import sys

# Top of the source tree, wherever setup.py is run from
TOP = os.path.abspath (os.path.join (os.path.dirname (os.path.abspath (__file__)), "..", "..", ".."))
prefix = TOP

debian = os.getenv ('DEB_BUILD_ARCH')

if (debian is not None):
  prefix = '/usr'

setup (
    name = "glGrib.glfw",
    version = "0.1",
    ext_modules = [Extension ("glGrib.glfw", ["glfw.cc"], 
    include_dirs=[TOP + '/include'], 
    define_macros=[('GLGRIB_PREFIX', '"' + prefix + '"')],
    libraries=['glGrib'],
    library_dirs=[prefix + "/lib", TOP + "/lib"])],
  );

