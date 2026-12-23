"""Match functions of the original Blupi.exe to functions of a rebuilt sb2 exe.

usage: match.py ORIG.exe ghidra_functions.tsv NEW.exe NEW.map OUT.tsv

Strategy (all structural, nothing guessed from names):
  1. functions that reference the same unique set of string literals
  2. propagate along call sequences of already matched pairs
  3. propagate along source order: both linkers keep a translation unit's functions in
     definition order, so equal-sized gaps between two matched anchors pair up positionally
"""
import os
import sys
import collections
import pickle
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from binfeat import load_original, load_rebuilt, undecorate

orig_exe, tsv, new_exe, new_map, out = sys.argv[1:6]
O = load_original(orig_exe, tsv)
N = load_rebuilt(new_exe, new_map)

GAME_OBJS = {'blupi.obj', 'button.obj', 'ddutil.obj', 'decblock.obj', 'decblupi.obj', 'decdesign.obj',
             'decio.obj', 'decmove.obj', 'decnet.obj', 'decor.obj', 'dectables.obj', 'event.obj',
             'jauge.obj', 'menu.obj', 'misc.obj', 'movie.obj', 'network.obj', 'obstacle.obj',
             'pixmap.obj', 'sound_bass.obj', 'sound_dx.obj', 'text.obj', 'wave.obj'}

match = {}      # orig va -> new va
rmatch = {}
how = {}


def add(o, n, why):
    if o in match or n in rmatch:
        return False
    match[o] = n
    rmatch[n] = o
    how[o] = why
    return True


# ---- 1. unique string sets
def by_strings(img, game_only):
    d = collections.defaultdict(list)
    for va, f in img.funcs.items():
        if game_only and f.obj not in GAME_OBJS:
            continue
        if f.strings:
            d[frozenset(f.strings)].append(va)
    return d


so, sn = by_strings(O, False), by_strings(N, True)
for key, ovas in so.items():
    if len(ovas) == 1 and len(sn.get(key, ())) == 1:
        add(ovas[0], sn[key][0], 'strings')

# single-string fallback: a string referenced by exactly one function on each side
s1o, s1n = collections.defaultdict(set), collections.defaultdict(set)
for va, f in O.funcs.items():
    for s in f.strings:
        s1o[s].add(va)
for va, f in N.funcs.items():
    if f.obj in GAME_OBJS:
        for s in f.strings:
            s1n[s].add(va)
for s, ovas in s1o.items():
    if len(ovas) == 1 and len(s1n.get(s, ())) == 1:
        add(next(iter(ovas)), next(iter(s1n[s])), 'string')


def tok_o(c):
    if isinstance(c, str):
        return c
    if isinstance(c, tuple):
        c = c[1]
        return ('M', match[c]) if c in match else None
    return ('M', match[c]) if c in match else None


def tok_n(c):
    if isinstance(c, str):
        return c
    if isinstance(c, tuple):
        c = c[1]
    return ('M', c) if c in rmatch else None


def raw(c):
    return c[1] if isinstance(c, tuple) else c


def propagate_calls():
    votes = collections.Counter()
    for o, n in list(match.items()):
        fo, fn = O.funcs[o], N.funcs[n]
        co = [c for c in fo.calls]
        cn = [c for c in fn.calls]
        to = [tok_o(c) for c in co]
        tn = [tok_n(c) for c in cn]
        # anchors: known tokens; walk both lists splitting into segments at matching anchors
        i = j = 0
        seg_o, seg_n = [], []

        def flush():
            if seg_o and len(seg_o) == len(seg_n):
                for a, b in zip(seg_o, seg_n):
                    if isinstance(a, int) and isinstance(b, int):
                        votes[(a, b)] += 1
            seg_o.clear()
            seg_n.clear()

        while i < len(co) and j < len(cn):
            if to[i] is None and tn[j] is None:
                seg_o.append(raw(co[i])); seg_n.append(raw(cn[j])); i += 1; j += 1
            elif to[i] is not None and tn[j] is not None:
                if to[i] == tn[j]:
                    flush(); i += 1; j += 1
                else:
                    # anchor mismatch: resync is unreliable, stop this pair
                    seg_o.clear(); seg_n.clear(); break
            elif to[i] is None:
                seg_o.append(raw(co[i])); i += 1
            else:
                seg_n.append(raw(cn[j])); j += 1
        else:
            while i < len(co):
                if to[i] is None:
                    seg_o.append(raw(co[i]))
                i += 1
            while j < len(cn):
                if tn[j] is None:
                    seg_n.append(raw(cn[j]))
                j += 1
            flush()
    best_o, best_n = {}, {}
    for (a, b), v in votes.items():
        if a in match or b in rmatch:
            continue
        if v > best_o.get(a, (0, None))[0]:
            best_o[a] = (v, b)
        if v > best_n.get(b, (0, None))[0]:
            best_n[b] = (v, a)
    added = 0
    for a, (v, b) in best_o.items():
        if best_n.get(b, (0, None))[1] == a:
            # reject if another candidate ties
            ties = [1 for (x, y), w in votes.items() if (x == a or y == b) and (x, y) != (a, b) and w == v]
            if ties:
                continue
            if a in O.funcs and b in N.funcs and (v >= 2 or similar(O.funcs[a], N.funcs[b], 0.35)) and add(a, b, 'calls'):
                added += 1
    return added


def jacc(a, b):
    if not a and not b:
        return None
    return len(a & b) / len(a | b)


def mjacc(a, b):
    if not a and not b:
        return None
    inter = sum((a & b).values())
    union = sum((a | b).values())
    return inter / union


def sim(fo, fn):
    a, b = fo.ninsn, fn.ninsn
    if min(a, b) == 0:
        return 0.0
    parts = []
    r = min(a, b) / max(a, b)
    if abs(a - b) <= 6:
        r = max(r, 0.8)
    parts.append((r, 1.0))
    io = collections.Counter(c for c in fo.calls if isinstance(c, str))
    inn = collections.Counter(c for c in fn.calls if isinstance(c, str))
    j = mjacc(io, inn)
    if j is not None:
        parts.append((j, 2.0))
    j = jacc(fo.strings, fn.strings)
    if j is not None:
        parts.append((j, 2.0))
    ko = collections.Counter(t for t in (tok_o(c) for c in fo.calls) if isinstance(t, tuple))
    kn = collections.Counter(t for t in (tok_n(c) for c in fn.calls) if isinstance(t, tuple))
    j = mjacc(ko, kn)
    if j is not None:
        parts.append((j, 2.0))
    co = {c for c in fo.consts if abs(c) >= 16}
    cn = {c for c in fn.consts if abs(c) >= 16}
    j = jacc(co, cn)
    if j is not None:
        parts.append((j, 1.5))
    no = sum(1 for c in fo.calls if not isinstance(c, str))
    nn = sum(1 for c in fn.calls if not isinstance(c, str))
    if no or nn:
        parts.append((min(no, nn) / max(no, nn), 1.0))
    return sum(v * w for v, w in parts) / sum(w for v, w in parts)


def similar(fo, fn, thr=0.5):
    return sim(fo, fn) >= thr


def propagate_order():
    added = 0
    oorder = sorted(O.funcs)
    opos = {va: i for i, va in enumerate(oorder)}
    by_obj = collections.defaultdict(list)
    for va in sorted(N.funcs):
        f = N.funcs[va]
        if f.obj in GAME_OBJS and not f.inline:
            by_obj[f.obj].append(va)
    for obj, nvas in by_obj.items():
        anchors = [(i, rmatch[va]) for i, va in enumerate(nvas) if va in rmatch]
        # keep anchors monotonic in the original too
        for k in range(len(anchors) - 1):
            (i1, o1), (i2, o2) = anchors[k], anchors[k + 1]
            if o2 <= o1:
                continue
            gap_n = nvas[i1 + 1:i2]
            gap_o = oorder[opos[o1] + 1:opos[o2]]
            gap_o = [o for o in gap_o if o not in match]
            gap_n = [n for n in gap_n if n not in rmatch]
            if gap_n and len(gap_n) == len(gap_o):
                if all(similar(O.funcs[o], N.funcs[n]) for o, n in zip(gap_o, gap_n)):
                    for o, n in zip(gap_o, gap_n):
                        if add(o, n, 'order'):
                            added += 1
    return added


def propagate_neighbours(thr=0.6):
    added = 0
    oorder = sorted(O.funcs)
    opos = {va: i for i, va in enumerate(oorder)}
    by_obj = collections.defaultdict(list)
    for va in sorted(N.funcs):
        f = N.funcs[va]
        if f.obj in GAME_OBJS and not f.inline:
            by_obj[f.obj].append(va)
    for obj, nvas in by_obj.items():
        npos = {va: i for i, va in enumerate(nvas)}
        for n in nvas:
            if n not in rmatch:
                continue
            o = rmatch[n]
            for d in (1, -1):
                i, k = npos[n] + d, opos[o] + d
                if 0 <= i < len(nvas) and 0 <= k < len(oorder):
                    n2, o2 = nvas[i], oorder[k]
                    if n2 not in rmatch and o2 not in match and similar(O.funcs[o2], N.funcs[n2], thr):
                        if add(o2, n2, 'neighbour'):
                            added += 1
    return added


def propagate_best(thr=0.72, margin=0.08):
    """mutual best similarity among everything still unmatched (order-independent)."""
    ou = [va for va in O.funcs if va not in match and va < 0x42b400 and O.funcs[va].ninsn >= 6]
    nu = [va for va, f in N.funcs.items() if va not in rmatch and f.obj in GAME_OBJS and not f.inline and f.ninsn >= 6]
    if not ou or not nu:
        return 0
    best_o, best_n = {}, {}
    for o in ou:
        fo = O.funcs[o]
        for n in nu:
            fn = N.funcs[n]
            a, b = fo.ninsn, fn.ninsn
            if min(a, b) * 3 < max(a, b) and abs(a - b) > 12:
                continue
            sc = sim(fo, fn)
            x = best_o.setdefault(o, [(-1, None), (-1, None)])
            if sc > x[0][0]:
                x[1] = x[0]; x[0] = (sc, n)
            elif sc > x[1][0]:
                x[1] = (sc, n)
            y = best_n.setdefault(n, [(-1, None), (-1, None)])
            if sc > y[0][0]:
                y[1] = y[0]; y[0] = (sc, o)
            elif sc > y[1][0]:
                y[1] = (sc, o)
    added = 0
    for o, x in best_o.items():
        sc, n = x[0]
        if n is None or sc < thr or sc - x[1][0] < margin:
            continue
        y = best_n[n]
        if y[0][1] != o or y[0][0] - y[1][0] < margin:
            continue
        if add(o, n, 'best'):
            added += 1
    return added


rounds = 0
while True:
    rounds += 1
    a = propagate_calls()
    b = propagate_order()
    c = propagate_neighbours()
    print('round %d: +%d by calls, +%d by order, +%d by neighbour, total %d' % (rounds, a, b, c, len(match)))
    a += c
    if a + b == 0:
        d = propagate_best()
        print('   best-similarity pass: +%d' % d)
        a += d
    if a + b == 0 or rounds > 60:
        break


# ---- refinement: re-estimate callee identities from aligned call sequences of all matched pairs
import difflib


def refine():
    votes = collections.Counter()
    for o, n in match.items():
        fo, fn = O.funcs[o], N.funcs[n]
        so_, sn_, ro, rn = [], [], [], []
        for c in fo.calls:
            if isinstance(c, str):
                so_.append(c); ro.append(None)
            else:
                va = raw(c)
                so_.append(('M', match[va]) if va in match else ('O', va)); ro.append(va)
        for c in fn.calls:
            if isinstance(c, str):
                sn_.append(c); rn.append(None)
            else:
                va = raw(c)
                sn_.append(('M', va) if va in rmatch else ('N', va)); rn.append(va)
        sm = difflib.SequenceMatcher(None, so_, sn_, autojunk=False)
        for tag, i1, i2, j1, j2 in sm.get_opcodes():
            if tag == 'equal' or (tag == 'replace' and i2 - i1 == j2 - j1):
                for a, b in zip(ro[i1:i2], rn[j1:j2]):
                    if a is not None and b is not None and a in O.funcs and b in N.funcs:
                        votes[(a, b)] += 1
    per_o = collections.defaultdict(list)
    per_n = collections.defaultdict(list)
    for (a, b), v in votes.items():
        per_o[a].append((v, b))
        per_n[b].append((v, a))
    changed = 0
    for a, lst in per_o.items():
        lst.sort(reverse=True)
        v, b = lst[0]
        if len(lst) > 1 and lst[1][0] * 2 > v:
            continue                      # no clear winner
        back = sorted(per_n[b], reverse=True)
        if back[0][1] != a or (len(back) > 1 and back[1][0] * 2 > back[0][0]):
            continue
        if match.get(a) == b:
            continue
        cur = match.get(a)
        cur_votes = votes.get((a, cur), 0) if cur is not None else 0
        need = 2 if cur is not None or b in rmatch else 1
        if v < need or v <= cur_votes * 2:
            continue
        if how.get(a) in ('strings', 'string'):
            continue
        if b in rmatch and how.get(rmatch[b]) in ('strings', 'string'):
            continue
        # displace existing assignments
        if cur is not None:
            del rmatch[cur]; del match[a]
        if b in rmatch:
            old = rmatch[b]
            del match[old]; del rmatch[b]; how.pop(old, None)
        match[a] = b; rmatch[b] = a; how[a] = 'votes%d' % v
        changed += 1
    return changed


for it in range(12):
    ch = refine()
    a = propagate_calls(); b = propagate_order(); c = propagate_neighbours()
    d = propagate_best() if a + b + c == 0 else 0
    print('refine %d: %d reassigned, +%d calls +%d order +%d neighbour +%d best, total %d' % (it, ch, a, b, c, d, len(match)))
    if ch + a + b + c + d == 0:
        break

with open(out, 'w', encoding='utf-8') as fh:
    for o in sorted(match):
        fn = N.funcs[match[o]]
        fo = O.funcs[o]
        fh.write('%08x\t%d\t%s\t%s\t%s\t%s\t%.2f\n' % (o, fo.size, fn.name, undecorate(fn.name), fn.obj, how[o], sim(fo, fn)))

game_new = [f for f in N.funcs.values() if f.obj in GAME_OBJS and not f.inline]
un_new = [f for f in game_new if f.va not in rmatch]
print('matched %d; rebuilt game functions %d, unmatched %d' % (len(match), len(game_new), len(un_new)))
by = collections.Counter(f.obj for f in un_new)
print('unmatched by obj:', dict(by))
tot = collections.Counter(f.obj for f in game_new)
print('total by obj:', dict(tot))
pickle.dump({'match': match, 'how': how}, open(out + '.pkl', 'wb'))
with open(out + '.unmatched.txt', 'w', encoding='utf-8') as fh:
    fh.write('# rebuilt game functions with no match\n')
    for f in sorted(un_new, key=lambda f: f.va):
        fh.write('%s\t%s\t%d insns\n' % (f.obj, undecorate(f.name), f.ninsn))
    fh.write('# original functions below 0x42b400 with no match\n')
    for va in sorted(O.funcs):
        if va < 0x42b400 and va not in match:
            fh.write('%08x\t%d insns\n' % (va, O.funcs[va].ninsn))

