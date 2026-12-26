"""glGrib.glfw : deprecated name of glGrib.shell, with its former behaviour.

Kept for one release so that existing scripts keep working; new scripts use
glGrib.shell. The former functions only: start, set, sleep, stop, get, window,
snapshot, clone, help and json; set returns None (a refused option is printed
on stderr only); get and window return a list of str; help and json return
None, one str, or a list of str (one per result); C++ errors raise
RuntimeError.
"""

from glGrib import _shell


def _none (name):
  def f (*args):
    _shell.execute (name, *args)
  f.__name__ = name
  return f


def _list (name):
  def f (*args):
    return _shell.execute (name, *args)
  f.__name__ = name
  return f


def _scal (name):
  def f (*args):
    r = _shell.execute (name, *args)
    if len (r) == 1:
      return r[0]
    if len (r) > 1:
      return r
    return None
  f.__name__ = name
  return f


for _name in ('start', 'set', 'sleep', 'stop', 'snapshot', 'clone'):
  globals ()[_name] = _none (_name)

for _name in ('get', 'window'):
  globals ()[_name] = _list (_name)

for _name in ('help', 'json'):
  globals ()[_name] = _scal (_name)
