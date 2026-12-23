"""Like bpatch.py, but tolerant: applies every block that matches exactly once, treats a block whose
old text is gone and whose new text is present as already applied, and reports the rest.
usage: bpatch2.py FILE PATCHFILE [PATCHFILE ...]
"""
import sys, re
path = sys.argv[1]
raw = open(path, 'rb').read()
nl = b'\r\n' if b'\r\n' in raw else b'\n'
try:
    raw.decode('utf-8')
    enc = 'utf-8'
except UnicodeDecodeError:
    enc = 'cp1252'
for patch in sys.argv[2:]:
    ptxt = open(patch, encoding='utf-8').read().replace('\r\n', '\n')
    blocks = re.findall(r'<<<<\n(.*?)\n====\n(.*?)\n?>>>>', ptxt, flags=re.S)
    ok = done = 0
    bad = []
    for n, (old, new) in enumerate(blocks, 1):
        ob = old.encode(enc).replace(b'\n', nl)
        nb = new.encode(enc).replace(b'\n', nl)
        c = raw.count(ob)
        if c == 1:
            raw = raw.replace(ob, nb)
            ok += 1
        elif c == 0 and nb and raw.count(nb) >= 1:
            done += 1
        else:
            bad.append((n, c, old))
    print('%s: %d applied, %d already present, %d FAILED (of %d)' % (patch.split('\\')[-2], ok, done, len(bad), len(blocks)))
    for n, c, old in bad:
        print('  block %d matches %d times: %s' % (n, c, old.strip().split('\n')[0][:110]))
open(path, 'wb').write(raw)
