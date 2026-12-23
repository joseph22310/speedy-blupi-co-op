"""Rough gap finder for the sb2 decomp: declared-but-undefined methods,
empty / trivial function bodies, and TODO-style comments."""
import re, sys, pathlib

root = pathlib.Path(sys.argv[1])
files = sorted(p for p in root.rglob('*') if p.suffix in ('.cpp', '.h', '.hpp'))

def strip_comments(s):
    s = re.sub(r'/\*.*?\*/', lambda m: re.sub(r'[^\n]', ' ', m.group()), s, flags=re.S)
    return re.sub(r'//[^\n]*', '', s)

src = {p: p.read_text(encoding='latin-1') for p in files}
clean = {p: strip_comments(t) for p, t in src.items()}

# ---- class member declarations in headers
decls = {}  # (cls, name) -> header
for p, t in clean.items():
    if p.suffix == '.cpp':
        continue
    for m in re.finditer(r'\bclass\s+(\w+)[^;{]*\{', t):
        cls = m.group(1)
        i = m.end(); depth = 1
        while i < len(t) and depth:
            depth += (t[i] == '{') - (t[i] == '}')
            i += 1
        body = t[m.end():i]
        for d in re.finditer(r'(~?\w+)\s*\(([^;{}]*)\)\s*(const)?\s*;', body):
            name = d.group(1)
            if name in ('if', 'while', 'for', 'return', 'sizeof', 'switch'):
                continue
            decls.setdefault((cls, name), p.name)

# ---- definitions in all files
defs = {}  # (cls, name) -> list of (file, line, body)
alltext = clean
for p, t in alltext.items():
    for m in re.finditer(r'\b(\w+)::(~?\w+)\s*\(([^;{}]*)\)\s*(const)?\s*(:[^{;]*)?\{', t):
        cls, name = m.group(1), m.group(2)
        i = m.end(); depth = 1
        while i < len(t) and depth:
            depth += (t[i] == '{') - (t[i] == '}')
            i += 1
        body = t[m.end():i - 1]
        line = t.count('\n', 0, m.start()) + 1
        defs.setdefault((cls, name), []).append((p.name, line, body))

print('=== DECLARED BUT NOT DEFINED ===')
by_cls = {}
for (cls, name), hdr in sorted(decls.items()):
    if (cls, name) not in defs:
        by_cls.setdefault(cls, []).append(name)
for cls, names in by_cls.items():
    print(f'{cls} ({len(names)}): ' + ', '.join(names))

print('\n=== EMPTY / TRIVIAL BODIES (<=1 statement) ===')
for (cls, name), lst in sorted(defs.items(), key=lambda kv: (kv[1][0][0], kv[1][0][1])):
    for f, line, body in lst:
        stmts = [s for s in re.split(r';', body) if s.strip()]
        b = ' '.join(body.split())
        if len(stmts) == 0:
            print(f'{f}:{line}  {cls}::{name}  EMPTY')
        elif len(stmts) == 1 and re.fullmatch(r'return\s*(0|FALSE|TRUE|NULL|-1|false|true)?', stmts[0].strip()):
            print(f'{f}:{line}  {cls}::{name}  {{ {b} }}')

print('\n=== TODO-STYLE COMMENTS ===')
pat = re.compile(r'(?i)(//|/\*).*\b(todo|fixme|unfinished|stub|unimplemented|incomplete|not (yet )?(implemented|done|decompiled)|winphone|wrong|broken|\?\?\?|hack|unknown|unsure|idk|check this|verify|temp)\b')
for p, t in src.items():
    for n, l in enumerate(t.splitlines(), 1):
        if pat.search(l):
            print(f'{p.name}:{n}: {l.strip()[:150]}')

print('\n=== #if 0 / disabled blocks ===')
for p, t in src.items():
    for n, l in enumerate(t.splitlines(), 1):
        if re.match(r'\s*#\s*if\s+(0|FALSE)\b', l):
            print(f'{p.name}:{n}: {l.strip()}')

print('\n=== definition counts per class ===')
cnt = {}
for (cls, name), lst in defs.items():
    cnt[cls] = cnt.get(cls, 0) + len(lst)
for cls, c in sorted(cnt.items(), key=lambda kv: -kv[1]):
    d = sum(1 for (c2, _n) in decls if c2 == cls)
    print(f'{cls}: {c} defined, {d} declared')
