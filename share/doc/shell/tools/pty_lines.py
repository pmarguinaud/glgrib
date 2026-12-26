# Type lines in the glgrib shell through a pseudo-terminal (readline completion, history)
# Usage: python3 pty_lines.py LINE... -- glgrib OPTIONS... --shell.on
# Prints, for each line, what readline echoed (completed line and output)
import os, pty, sys, time, select

k = sys.argv.index ('--')
lines, argv = sys.argv[1:k], sys.argv[k+1:]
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
  for e in ['\x1b[?2004h', '\x1b[?2004l', '\r', '\x07']:
    s = s.replace (e, '')
  return ' | '.join (l.strip () for l in s.split ('\n') if l.strip () not in ('', 'glGrib>'))

read (6)
for line in lines:
  line = line.replace ('\\t', '\t') + '\n'
  os.write (fd, line.encode ())
  print ('%s -> %s' % (repr (line), clean (read (2))))
os.write (fd, b'\x04')
read (2)
_, st = os.waitpid (pid, 0)
print ('status', os.waitstatus_to_exitcode (st))
