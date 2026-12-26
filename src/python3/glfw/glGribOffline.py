#!/usr/bin/python3

import glGrib.shell
import time
import os
import glob

def main():
  for f in glob.glob ("snapshot*.png"):
     os.remove (f)
  glGrib.shell.start ('--grid.on', '--landscape.on', '--render.offscreen.on');
  glGrib.shell.snapshot ();
  glGrib.shell.set ('--grid.off')
  glGrib.shell.snapshot ();
  glGrib.shell.stop ();
  

if __name__ == "__main__":
    main()
