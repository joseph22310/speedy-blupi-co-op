"""Compare, for one function, the first argument of calls to a callee between the original and the repo source.
usage: cmpargs.py EXE FUNC_START_HEX FUNC_END_HEX CALLEE_HEX REPO_CPP START_MARKER END_MARKER CALL_REGEX DEF_H PREFIX [ARGPOS]
 CALL_REGEX must have one group capturing the argument text in the repo source.
 ARGPOS: which push before the call holds the argument, counted from the call (1 = last push). default 1
"""
import sys, re, collections
import pefile, capstone
exe, fs, fe, callee, cpp, m1, m2, rx, defh, prefix = sys.argv[1:11]
argpos = int(sys.argv[11]) if len(sys.argv) > 11 else 1
fs, fe, callee = int(fs, 16), int(fe, 16), int(callee, 16)
pe = pefile.PE(exe, fast_load=True)
base = pe.OPTIONAL_HEADER.ImageBase
text = [s for s in pe.sections if s.Name.startswith(b'.text')][0]
data = text.get_data()
tva = base + text.VirtualAddress
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
ins = list(md.disasm(data[fs - tva:fe - tva], fs))
orig = collections.Counter()
where = collections.defaultdict(list)
for k, x in enumerate(ins):
    if x.mnemonic == 'call' and x.op_str == hex(callee):
        n = 0
        val = '?'
        for y in reversed(ins[max(0, k - 14):k]):
            if y.mnemonic == 'push':
                n += 1
                if n == argpos:
                    try:
                        val = int(y.op_str, 0)
                    except ValueError:
                        val = '?'
                    break
            elif y.mnemonic in ('call', 'jmp', 'ret') or y.mnemonic.startswith('j'):
                break
        orig[val] += 1
        where[val].append('%x' % x.address)
# names
names = {}
for line in open(defh, encoding='latin-1'):
    m = re.match(r'\s*#define\s+(%s\w*)\s+(-?\d+|0x[0-9a-fA-F]+)\b' % prefix, line)
    if m:
        names[m.group(1)] = int(m.group(2), 0)
rev = {}
for k, v in names.items():
    rev.setdefault(v, k)
src = open(cpp, encoding='latin-1').read()
a = src.index(m1)
b = src.index(m2, a)
body = src[a:b]
base_line = src[:a].count('\n') + 1
repo = collections.Counter()
rwhere = collections.defaultdict(list)
for m in re.finditer(rx, body):
    t = m.group(1).strip()
    if t in names:
        v = names[t]
    else:
        try:
            v = int(t, 0)
        except ValueError:
            v = '?' + t
    repo[v] += 1
    rwhere[v].append(str(base_line + body[:m.start()].count('\n')))
print('original calls: %d   repo calls: %d' % (sum(orig.values()), sum(repo.values())))
for v in sorted(set(orig) | set(repo), key=str):
    if orig[v] != repo[v]:
        nm = rev.get(v, '') if isinstance(v, int) else ''
        print('  %-6s %-22s original %d (%s)   repo %d (%s)' % (v, nm, orig[v], ' '.join(where[v][:8]), repo[v], ' '.join(rwhere[v][:8])))
