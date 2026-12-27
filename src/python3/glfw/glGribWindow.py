#!/usr/bin/python3

import glGrib.shell
import time
import os
import glob

def main():
  glGrib.shell.start ('--grid.on', '--landscape.on');
  print (glGrib.shell.get ('--grid'));
  print (glGrib.shell.window ());
  glGrib.shell.sleep (2);
  glGrib.shell.set ('--grid.off');
  glGrib.shell.sleep (2);
  glGrib.shell.stop ();
  

if __name__ == "__main__":
    main()
