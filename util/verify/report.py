"""Per-function difference report between the original and the rebuilt exe.

usage: report.py ORIG.exe ghidra_functions.tsv NEW.exe NEW.map MATCH.tsv.pkl OUT.txt [layout.txt ...]

For every matched pair it lists what one side references and the other does not:
strings, imported API calls, calls to other game functions and constants / member offsets.
Compiler differences (MSVC 5 vs. current MSVC) add noise in the constants; calls and strings
are reliable.  Layout files are `cl /d1reportSingleClassLayoutX` dumps used to name offsets.
"""
import os
import re
import sys
import pickle
import collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from binfeat import load_original, load_rebuilt, undecorate

orig_exe, tsv, new_exe, new_map, pkl, out = sys.argv[1:7]
layouts = {}
for lf in sys.argv[7:]:
    cls = None
    for line in open(lf, encoding='utf-8', errors='replace'):
        m = re.match(r'class (\w+)\s+size\((\d+)\)', line)
        if m:
            cls = m.group(1)
            layouts[cls] = []
            continue
        m = re.match(r'\s*(\d+)\s*\|\s+(?:\w+ )?(\w+)\s*$', line)
        if m and cls:
            layouts[cls].append((int(m.group(1)), m.group(2)))


def member(cls, off):
    lay = layouts.get(cls)
    if not lay or off < 0:
        return None
    best = None
    for o, n in lay:
        if o <= off:
            best = (o, n)
        else:
            break
    if not best:
        return None
    return best[1] if best[0] == off else '%s+%d' % (best[1], off - best[0])


O = load_original(orig_exe, tsv)
N = load_rebuilt(new_exe, new_map)
match = pickle.load(open(pkl, 'rb'))['match']
rmatch = {v: k for k, v in match.items()}
nname = {va: undecorate(f.name) for va, f in N.funcs.items()}


def calls_o(f):
    c = collections.Counter()
    for x in f.calls:
        if isinstance(x, str):
            c[x] += 1
        else:
            ref = isinstance(x, tuple)
            va = x[1] if ref else x
            nm = nname[match[va]] if va in match else 'orig_%08x' % va
            c[('&' if ref else '') + nm] += 1
    return c


def calls_n(f):
    c = collections.Counter()
    for x in f.calls:
        if isinstance(x, str):
            c[x] += 1
        else:
            ref = isinstance(x, tuple)
            va = x[1] if ref else x
            c[('&' if ref else '') + nname.get(va, 'new_%08x' % va)] += 1
    return c


# CRT / compiler helper noise that differs between MSVC 5 and current MSVC
NOISE = re.compile(r'^(memcpy|memset|memmove|strcpy|strlen|strcat|strcmp|_?alloca_probe.*|__chkstk|_chkstk|'
                   r'__ftol.*|_ftol.*|__allmul|__alldiv|operator [+\-*/]=?|@__security.*|_?_RTC.*|'
                   r'__EH_prolog.*|___std_.*|__SEH.*|operator new|operator delete|_?memcpy_s)$')

entries = []
for o, n in match.items():
    fo, fn = O.funcs[o], N.funcs[n]
    if fn.obj is None or ':' in fn.obj:
        continue
    name = nname[n]
    cls = name.split('::')[0] if '::' in name else None
    co, cn = calls_o(fo), calls_n(fn)
    only_o = co - cn
    only_n = cn - co
    only_o = collections.Counter({k: v for k, v in only_o.items() if not NOISE.match(k.lstrip('&'))})
    only_n = collections.Counter({k: v for k, v in only_n.items() if not NOISE.match(k.lstrip('&'))})
    so, sn = fo.strings - fn.strings, fn.strings - fo.strings
    ko = {c for c in fo.consts - fn.consts if abs(c) >= 0x10}
    kn = {c for c in fn.consts - fo.consts if abs(c) >= 0x10}
    score = 3 * (sum(only_o.values()) + sum(only_n.values())) + 3 * (len(so) + len(sn)) + len(ko) + len(kn)
    entries.append((score, o, name, fn.obj, fo, fn, only_o, only_n, so, sn, ko, kn, cls))

entries.sort(key=lambda e: (-e[0], e[1]))
with open(out, 'w', encoding='utf-8') as fh:
    clean = sum(1 for e in entries if e[0] == 0)
    fh.write('# %d matched game functions; %d with no reference differences at all\n\n' % (len(entries), clean))
    for score, o, name, obj, fo, fn, only_o, only_n, so, sn, ko, kn, cls in entries:
        if score == 0:
            continue
        fh.write('== %s  [%s]  orig %08x (%d insns)  rebuilt %d insns  score %d\n' % (name, obj, o, fo.ninsn, fn.ninsn, score))
        if only_o:
            fh.write('   calls only in ORIGINAL: %s\n' % ', '.join('%s x%d' % kv if kv[1] > 1 else kv[0] for kv in sorted(only_o.items())))
        if only_n:
            fh.write('   calls only in REBUILT : %s\n' % ', '.join('%s x%d' % kv if kv[1] > 1 else kv[0] for kv in sorted(only_n.items())))
        if so:
            fh.write('   strings only in ORIGINAL: %r\n' % sorted(so))
        if sn:
            fh.write('   strings only in REBUILT : %r\n' % sorted(sn))

        def fmt(vals):
            r = []
            for v in sorted(vals):
                m = member(cls, v) if cls else None
                r.append('%#x' % v + ('(%s)' % m if m else ''))
            return ' '.join(r)
        if ko:
            fh.write('   consts only in ORIGINAL: %s\n' % fmt(ko))
        if kn:
            fh.write('   consts only in REBUILT : %s\n' % fmt(kn))
        fh.write('\n')
    fh.write('\n# functions with identical references\n')
    for e in sorted(entries, key=lambda e: e[1]):
        if e[0] == 0:
            fh.write('%08x %s\n' % (e[1], e[2]))
print('report: %d functions, %d clean, written to %s' % (len(entries), sum(1 for e in entries if e[0] == 0), out))
