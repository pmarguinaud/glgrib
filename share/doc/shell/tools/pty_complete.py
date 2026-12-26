# Drive the glgrib shell through a pseudo-terminal, to test readline completion
# Usage: python3 pty_complete.py glgrib OPTIONS... --shell.on
import os, pty, sys, time, select

argv = sys.argv[1:]
pid, fd = pty.fork ()
if pid == 0:
  os.execvp (argv[0], argv)

def read (t):
  out = b''
  end = time.time () + t
  while time.time () < end:
    r, _, _ = select.select ([fd], [], [], 0.2)
    if r:
      try:
        out += os.read (fd, 65536)
      except OSError:
        break
  return out.decode (errors = 'replace')

def clean (s):
  # Drop the bracketed paste escapes of readline and the prompts
  for e in ['\x1b[?2004h', '\x1b[?2004l', '\r', '\x07']:
    s = s.replace (e, '')
  return ' | '.join (l.strip () for l in s.split ('\n') if l.strip () not in ('', 'glGrib>'))

read (8)
for line in ['set --grid.colo\t\n', 'help --grid.colo\t\t\n', 'json --grid.colo\t\t\n',
             ' get --grid.colo\t\t\n', 'sna\t\n']:
  os.write (fd, line.encode ())
  print ('typed %-28s -> %s' % (repr (line), clean (read (3))))
os.write (fd, b'\x04')
read (3)
os.waitpid (pid, 0)
