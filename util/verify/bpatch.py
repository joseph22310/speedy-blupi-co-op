"""Byte-preserving source patcher (the repo mixes Windows-1252 and UTF-8 and uses CRLF).
usage: bpatch.py FILE PATCHFILE
PATCHFILE is UTF-8 text made of blocks:
<<<<
old text (must occur exactly once)
====
new text
>>>>
Text is matched after encoding to the target file's encoding (tries utf-8, falls back to cp1252)
and with newlines converted to the file's own style.
"""
import sys, re
path, patch = sys.argv[1], sys.argv[2]
raw = open(path, 'rb').read()
nl = b'\r\n' if b'\r\n' in raw else b'\n'
try:
    raw.decode('utf-8')
    enc = 'utf-8'
except UnicodeDecodeError:
    enc = 'cp1252'
ptxt = open(patch, encoding='utf-8').read().replace('\r\n', '\n')
blocks = re.findall(r'<<<<\n(.*?)\n====\n(.*?)\n?>>>>', ptxt, flags=re.S)
if not blocks:
    sys.exit('no patch blocks found')
for old, new in blocks:
    ob = old.encode(enc).replace(b'\n', nl)
    nb = new.encode(enc).replace(b'\n', nl)
    c = raw.count(ob)
    if c != 1:
        sys.exit('block matches %d times (need 1):\n%s' % (c, old[:200]))
    raw = raw.replace(ob, nb)
open(path, 'wb').write(raw)
print('%s: applied %d block(s) [%s, %s]' % (path, len(blocks), enc, 'CRLF' if nl == b'\r\n' else 'LF'))
