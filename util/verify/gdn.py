"""Annotated Ghidra decompilation of functions of the ORIGINAL Blupi.exe.
usage: gdn.py DECOMPILED.c MATCH.tsv LAYOUT_DIR addr [addr...]      (hex addresses)

Like gd.py, but
 - every FUN_00xxxxxx is followed by /*Name*/ taken from MATCH.tsv (original address -> repo function)
 - for methods of classes whose repo layout is known to line up with the original (CDecor, CEvent),
   "+ 0xNNNN)" offsets are followed by /*member*/ from the class layout dump.
   m_moveObject offsets are shown as m_moveObject[k].field.
Annotations are hints, not proof: small constants are not annotated, and a name is only as good as the match.
"""
import sys, re, os

dec, tsv, laydir = sys.argv[1:4]
text = open(dec, encoding='utf-8').read()
parts = re.split(r'\n// ===== FUNC ([0-9a-f]{8}) (\S+) size=(\d+) =====\n', text)
funcs = {}
for i in range(1, len(parts), 4):
    funcs[int(parts[i], 16)] = (parts[i + 1], int(parts[i + 2]), parts[i + 3])

names = {}
for line in open(tsv, encoding='utf-8'):
    f = line.rstrip('\n').split('\t')
    if len(f) >= 4:
        names[int(f[0], 16)] = f[3]

ALIGNED = ('CDecor', 'CEvent')
layouts = {}
for cls in ALIGNED:
    p = os.path.join(laydir, cls + '.txt')
    if not os.path.exists(p):
        continue
    lay = []
    on = False
    for line in open(p, encoding='utf-8', errors='replace'):
        if re.match(r'class %s\s+size' % cls, line):
            on = True
            continue
        m = re.match(r'\s*(\d+)\s*\|\s+(?:\w+ )?(\w+)\s*$', line)
        if m and on:
            lay.append((int(m.group(1)), m.group(2)))
    layouts[cls] = lay

MO = [(0, 'type'), (2, 'stepAdvance'), (4, 'stepRecede'), (6, 'timeStopStart'), (8, 'timeStopEnd'),
      (10, 'unknown1'), (12, 'posStart.x'), (16, 'posStart.y'), (20, 'posEnd.x'), (24, 'posEnd.y'),
      (28, 'posCurrent.x'), (32, 'posCurrent.y'), (36, 'step'), (38, 'time'), (40, 'phase'),
      (42, 'channel'), (44, 'icon'), (46, 'unknown2')]


def member(cls, off):
    lay = layouts.get(cls)
    if not lay:
        return None
    best = None
    for o, n in lay:
        if o <= off:
            best = (o, n)
        else:
            break
    if not best:
        return None
    d = off - best[0]
    if best[1] == 'm_moveObject':
        k, r = divmod(d, 0x30)
        fld = [n for o, n in MO if o == r]
        return 'm_moveObject[%s].%s' % ('i' if k == 0 else 'i+%d' % k, fld[0] if fld else '+%d' % r)
    return best[1] if d == 0 else '%s+%d' % (best[1], d)


for a in sys.argv[4:]:
    a = int(a, 16)
    if a not in funcs:
        print('// no function at %08x' % a)
        continue
    name = names.get(a, '?')
    cls = name.split('::')[0] if '::' in name else None
    body = funcs[a][2].strip()
    body = re.sub(r'FUN_([0-9a-f]{8})',
                  lambda m: m.group(0) + ('/*%s*/' % names[int(m.group(1), 16)] if int(m.group(1), 16) in names else ''),
                  body)
    if cls in layouts:
        def ann(m):
            v = int(m.group(1), 0)
            if v < 0x40:
                return m.group(0)
            n = member(cls, v)
            return m.group(0) + ('/*%s*/' % n if n else '')
        body = re.sub(r'\+ (0x[0-9a-f]+|\d+)(?=\))', ann, body)
    print('// ---- %08x size=%d  repo name: %s%s' % (a, funcs[a][1], name,
          '' if cls in layouts or cls is None else '  (no offset annotation: %s layout differs from the original)' % cls))
    print(body)
    print()
