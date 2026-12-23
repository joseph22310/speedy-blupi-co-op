"""peek.py ORIG tsv NEW map  cmd...
   o <hexva>        features of original function
   n <substr>       features of rebuilt functions whose undecorated name contains substr
   seq <obj>        rebuilt function order in an obj with match status (needs match.tsv.pkl path as last arg)
"""
import os, sys, pickle
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from binfeat import load_original, load_rebuilt, undecorate

cache = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'imgs.pkl')
O = load_original(sys.argv[1], sys.argv[2])
N = load_rebuilt(sys.argv[3], sys.argv[4])
names = {va: undecorate(f.name) for va, f in N.funcs.items()}


def show(img, f, isnew):
    print('%08x %s size=%d insns=%d frame=%s obj=%s' % (f.va, undecorate(f.name), f.size, f.ninsn, f.frame, f.obj))
    cs = []
    for c in f.calls:
        if isinstance(c, str):
            cs.append(c)
        elif isinstance(c, tuple):
            cs.append('&' + (names.get(c[1], '%08x' % c[1]) if isnew else '%08x' % c[1]))
        else:
            cs.append(names.get(c, '%08x' % c) if isnew else '%08x' % c)
    print('  calls:', ' '.join(cs))
    print('  strings:', sorted(f.strings))
    print('  consts:', ' '.join(hex(c) for c in sorted(f.consts)))


cmd = sys.argv[5]
if cmd == 'o':
    for a in sys.argv[6:]:
        show(O, O.funcs[int(a, 16)], False)
elif cmd == 'n':
    for sub in sys.argv[6:]:
        for va, f in sorted(N.funcs.items()):
            if sub in names[va]:
                show(N, f, True)
elif cmd == 'seq':
    obj = sys.argv[6]
    m = pickle.load(open(sys.argv[7], 'rb'))['match']
    rm = {v: k for k, v in m.items()}
    for va, f in sorted(N.funcs.items()):
        if f.obj == obj:
            print('%s %-40s %4d insns %s -> %s' % ('i' if f.inline else ' ', names[va], f.ninsn, '', ('%08x' % rm[va]) if va in rm else '--------'))
elif cmd == 'olist':
    lo, hi = int(sys.argv[6], 16), int(sys.argv[7], 16)
    m = pickle.load(open(sys.argv[8], 'rb'))['match']
    for va, f in sorted(O.funcs.items()):
        if lo <= va < hi:
            print('%08x %4d insns  -> %s' % (va, f.ninsn, names.get(m.get(va), '-')))
