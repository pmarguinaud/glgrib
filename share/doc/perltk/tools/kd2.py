# Checks of KD2 for the Python modules glGrib.shell and glGrib.glfw (deprecated alias),
# offscreen; one line per check: "ok     WHAT" or "FAILED WHAT : details".
#   python3 -I kd2.py BUILDDIR   (BUILDDIR : the directory holding glGrib/shell.py and glGrib/_shell*.so)

import sys

sys.path.insert (0, sys.argv[1])

import glGrib.shell as g
import glGrib.glfw as o


def check (what, ok, details = ''):
  if ok:
    print ('ok     ' + what)
  else:
    print ('FAILED ' + what + ' : ' + str (details))


g.start ('--render.offscreen.on')

h = g.help ()
cmd = [l.split ()[0] for l in h.split ('\n')[1:] if l.startswith ('  ')]
missing = [c for c in cmd + ['start', 'stop'] if not callable (getattr (g, c, None))]
check ('KD2 Python: every shell command is a function of glGrib.shell (%d commands)' % len (cmd), 
       len (cmd) >= 14 and not missing, missing)
check ('KD2 Python: help returns the text', isinstance (h, str) and h.startswith ('Commands'), h)

j = g.json ('--view.fov', '--grid')
check ('KD2 Python: json returns decoded data, one per prefix', 
       len (j) == 2 and isinstance (j[0], list) and j[0][0][0] == '--view.fov', j)

g.set ('--view.fov', 12)
check ('KD2 Python: set of a good value works', g.get ('--view.fov') == ['--view.fov', '12'], g.get ('--view.fov'))

try:
  g.set ('--view.fov', 'abc')
  check ('KD2 Python: set of a bad value raises RuntimeError', False, 'no exception')
except RuntimeError as e:
  check ('KD2 Python: set of a bad value raises RuntimeError', 
         str (e) == "Option --view.fov : `abc' is not a valid ANGLE (not a number, or out of the range of floats)", e)

title = 'Température à 850 hPa, 3°C'
g.set ('--scene.title.on', '--scene.title.text', title)
check ('KD2 Python: UTF-8 round trip of a title with set/get', 
       g.get ('--scene.title.text') == ['--scene.title.text', title], g.get ('--scene.title.text'))

check ('KD2 Python alias: glGrib.glfw set returns None when refused', o.set ('--view.fov', 'abc') is None)
r = o.json ('--view.fov')
check ('KD2 Python alias: glGrib.glfw json returns a string', isinstance (r, str) and r.startswith ('[["--view.fov"'), r)
m = [c for c in ('start', 'stop', 'set', 'get', 'json', 'snapshot', 'window', 'clone', 'help', 'sleep', 
                 'list', 'resolve', 'close', 'clear', 'goto', 'pick') if hasattr (o, c)]
check ('KD2 Python alias: glGrib.glfw keeps the former functions only', 
       m == ['start', 'stop', 'set', 'get', 'json', 'snapshot', 'window', 'clone', 'help', 'sleep'], m)

g.stop ()
