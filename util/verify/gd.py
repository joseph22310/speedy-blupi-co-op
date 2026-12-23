"""Print Ghidra-decompiled C for functions.  gd.py DECOMPILED.c addr [addr...]  (hex, with or without 00 prefix)
   gd.py DECOMPILED.c range lo hi  -> list functions in range with sizes"""
import sys, re
text = open(sys.argv[1], encoding='utf-8').read()
parts = re.split(r'\n// ===== FUNC ([0-9a-f]{8}) (\S+) size=(\d+) =====\n', text)
funcs = {}
for i in range(1, len(parts), 4):
    funcs[int(parts[i], 16)] = (parts[i + 1], int(parts[i + 2]), parts[i + 3])
if sys.argv[2] == 'range':
    lo, hi = int(sys.argv[3], 16), int(sys.argv[4], 16)
    for a in sorted(funcs):
        if lo <= a < hi:
            print('%08x %5d %s' % (a, funcs[a][1], funcs[a][0]))
else:
    for a in sys.argv[2:]:
        a = int(a, 16)
        if a not in funcs:
            print('// no function at %08x' % a)
            continue
        print('// ---- %08x size=%d' % (a, funcs[a][1]))
        print(funcs[a][2].strip())
        print()
