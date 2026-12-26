#!/usr/bin/python3

import glGrib.shell
import time
import os
import glob

def main():
  glGrib.shell.start ('--render.width', 1200);
  print (glGrib.shell.json ('--render'))
  # Test data of the source tree (src/python3/glfw/../../..)
  top = os.path.join (os.path.dirname (os.path.abspath (__file__)), '..', '..', '..')
  glGrib.shell.set ('--field[0].path', os.path.join (top, 'share', 'glgrib', 'testdata', 't1798', 'Z.grb'))
  glGrib.shell.set ('--colorbar.on');
  glGrib.shell.sleep (10);
  glGrib.shell.stop ();
  

if __name__ == "__main__":
    main()
