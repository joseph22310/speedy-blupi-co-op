"""Small capstone helper for Blupi.exe.
  dis.py EXE str <text>            -> VA of string(s) and code xrefs
  dis.py EXE xref <hexva>          -> code locations referencing an immediate/disp VA
  dis.py EXE func <hexva>          -> start of function containing VA (heuristic)
  dis.py EXE dis <hexva> [maxins]  -> disassemble from VA until ret (+ padding)
  dis.py EXE calls <hexva>         -> callers of function VA
"""
import sys, struct, pefile, capstone

exe = sys.argv[1]
pe = pefile.PE(exe)
base = pe.OPTIONAL_HEADER.ImageBase
data = pe.get_memory_mapped_image()
text = [s for s in pe.sections if s.Name.startswith(b'.text')][0]
t0 = base + text.VirtualAddress
t1 = t0 + text.Misc_VirtualSize
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
md.detail = False

imports = {}
for imp in pe.DIRECTORY_ENTRY_IMPORT:
    for i in imp.imports:
        imports[i.address] = (i.name or b'ord%d' % i.ordinal).decode()

def rd(va, n):
    return data[va - base: va - base + n]

def cstr(va, maxlen=80):
    b = rd(va, maxlen)
    e = b.find(b'\0')
    if e <= 0:
        return None
    s = b[:e]
    if all(32 <= c < 127 or c in (9, 10, 13) for c in s) and len(s) >= 3:
        return s.decode('latin-1')
    return None

def find_refs(va):
    pat = struct.pack('<I', va)
    out = []
    blob = rd(t0, t1 - t0)
    i = blob.find(pat)
    while i >= 0:
        out.append(t0 + i)
        i = blob.find(pat, i + 1)
    return out

def func_start(va):
    """walk back to the nearest plausible function start: preceded by ret/int3/nop padding
    and aligned to 16 (MSVC5 aligns functions to 16)."""
    a = va & ~0xf
    while a > t0:
        prev = rd(a - 1, 1)[0]
        if prev in (0xcc, 0x90, 0xc3) or rd(a - 3, 1)[0] == 0xc2:
            return a
        a -= 0x10
    return t0

def disasm(va, maxins=4000):
    code = rd(va, 0x8000)
    n = 0
    maxtarget = va
    for ins in md.disasm(code, va):
        op = ins.op_str
        note = ''
        for tok in op.replace('[', ' ').replace(']', ' ').replace(',', ' ').split():
            if tok.startswith('0x'):
                try:
                    v = int(tok, 16)
                except ValueError:
                    continue
                if v in imports:
                    note = '  ; ' + imports[v]
                elif base + 0x34000 <= v < base + 0x8c000:
                    s = cstr(v)
                    if s:
                        note = '  ; "%s"' % s.replace('\n', '\\n')
        if ins.mnemonic.startswith('j') and op.startswith('0x'):
            maxtarget = max(maxtarget, int(op, 16))
        print('%08x  %-7s %s%s' % (ins.address, ins.mnemonic, op, note))
        n += 1
        if ins.mnemonic in ('ret', 'retn') and ins.address >= maxtarget:
            break
        if ins.mnemonic == 'jmp' and ins.address >= maxtarget and not op.startswith('0x'):
            break
        if n >= maxins:
            print('... truncated')
            break

cmd = sys.argv[2]
if cmd == 'str':
    needle = sys.argv[3].encode('latin-1')
    i = data.find(needle)
    while i >= 0:
        # back up to string start
        s = i
        while s > 0 and data[s - 1] != 0:
            s -= 1
        va = base + s
        refs = find_refs(va)
        print('%08x "%s" refs: %s' % (va, cstr(va, 200), ' '.join('%08x(fn %08x)' % (r, func_start(r)) for r in refs)))
        i = data.find(needle, i + 1)
elif cmd == 'xref':
    va = int(sys.argv[3], 16)
    for r in find_refs(va):
        print('%08x (fn %08x)' % (r, func_start(r)))
elif cmd == 'func':
    print('%08x' % func_start(int(sys.argv[3], 16)))
elif cmd == 'dis':
    disasm(int(sys.argv[3], 16), int(sys.argv[4]) if len(sys.argv) > 4 else 4000)
elif cmd == 'calls':
    target = int(sys.argv[3], 16)
    blob = rd(t0, t1 - t0)
    for i in range(len(blob) - 5):
        if blob[i] == 0xe8:
            rel = struct.unpack_from('<i', blob, i + 1)[0]
            if t0 + i + 5 + rel == target:
                print('%08x (fn %08x)' % (t0 + i, func_start(t0 + i)))
elif cmd == 'funcs':
    lo = int(sys.argv[3], 16); hi = int(sys.argv[4], 16)
    blob = rd(t0, t1 - t0)
    targets = {}
    for i in range(len(blob) - 5):
        if blob[i] == 0xe8:
            rel = struct.unpack_from('<i', blob, i + 1)[0]
            t = t0 + i + 5 + rel
            if t0 <= t < t1 and (t & 0xf) == 0:
                targets[t] = targets.get(t, 0) + 1
    for t in sorted(targets):
        if lo <= t < hi:
            print('%08x  callers=%d' % (t, targets[t]))
