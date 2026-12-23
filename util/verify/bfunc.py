"""Replace a whole block of a source file without touching its encoding or line endings.
usage: bfunc.py FILE START_MARKER END_MARKER NEWTEXT_FILE
Replaces everything from the (single) line containing START_MARKER up to, but not including,
the (single) line containing END_MARKER with the contents of NEWTEXT_FILE (UTF-8).
"""
import sys
path, start, end, newf = sys.argv[1:5]
raw = open(path, 'rb').read()
nl = b'\r\n' if b'\r\n' in raw else b'\n'
try:
    raw.decode('utf-8')
    enc = 'utf-8'
except UnicodeDecodeError:
    enc = 'cp1252'
lines = raw.split(nl)
s = [i for i, l in enumerate(lines) if start.encode(enc) in l]
e = [i for i, l in enumerate(lines) if end.encode(enc) in l]
if len(s) != 1 or len(e) != 1 or e[0] <= s[0]:
    sys.exit('markers must each match exactly one line, start before end (start %d, end %d matches)' % (len(s), len(e)))
new = open(newf, encoding='utf-8').read().replace('\r\n', '\n').rstrip('\n').split('\n')
out = lines[:s[0]] + [l.encode(enc) for l in new] + [b''] + lines[e[0]:]
open(path, 'wb').write(nl.join(out))
print('%s: replaced lines %d..%d (%d lines) with %d lines [%s]' % (path, s[0] + 1, e[0], e[0] - s[0], len(new) + 1, enc))
