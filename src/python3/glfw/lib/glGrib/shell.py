"""glGrib.shell : the commands of the shell of glgrib.

One function per command of the shell of glgrib (glgrib --help, section SHELL
COMMANDS, or glGrib.shell.help ()), defined when the module is imported from
the table of the commands of glgrib, and start and stop:

  import glGrib.shell as g
  g.start ('--render.offscreen.on', '--grid.on')
  g.set ('--view.fov', 12)
  g.snapshot ('grid_%N.png')
  print (g.get ('--grid'))         # list of str
  view, = g.json ('--view')        # decoded JSON, one per prefix
  print (g.help ('set'))           # str
  try:
    g.set ('--view.fov', 'abc')
  except RuntimeError as e:
    print ('refused:', e)
  g.stop ()

Results: a command with a result returns a list of str; json returns the
decoded JSON (a list, one element per prefix); help returns the text (str);
the other commands return None. set raises RuntimeError with the message of
glgrib when glgrib refuses the options (nothing is changed), and any other
error raises RuntimeError too. Arguments are converted with str () and passed
as UTF-8; results are str.
"""

import json as _json

from glGrib import _shell

_commands = dict (_shell.commands ())
_commands['start'] = False
_commands['stop'] = False


def _method (name, result):
  if result:
    def f (*args):
      return _shell.execute (name, *args)
  else:
    def f (*args):
      _shell.execute (name, *args)
  f.__name__ = name
  f.__doc__ = 'Command ' + name + ' of the shell of glgrib (glGrib.shell.help (\'' + name + '\'))'
  return f


for _name, _result in _commands.items ():
  globals ()[_name] = _method (_name, _result)


def set (*args):
  """Change options; raises RuntimeError with the message of glgrib when it refuses them."""
  error = _shell.execute ('set', *args)
  if error:
    raise RuntimeError (error[0])


def json (*args):
  """Name, type, description and value of the options under each prefix: decoded JSON, one per prefix."""
  return [_json.loads (s) for s in _shell.execute ('json', *args)]


def help (*args):
  """The list of the commands; the syntax of a command; the help of the options under a prefix (str)."""
  return ''.join (_shell.execute ('help', *args))


def commands ():
  """The names of the functions of the commands (the commands of the shell, start and stop)."""
  return sorted (_commands)
