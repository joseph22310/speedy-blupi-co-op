"""Feature extraction shared by the original Blupi.exe and a rebuilt sb2 exe.

A "function" here is: start VA, byte size, and a linear capstone disassembly.
For each function we collect
  calls    ordered list of direct call / tail-jump targets (VAs) and import names ("imp:Name")
  strings  set of C strings whose address appears as an immediate
  consts   set of immediates and non-stack memory displacements (ints)
  globals  set of data addresses referenced (image-specific; only useful after mapping)
"""
import re
import struct
import pefile
import capstone
from capstone import x86_const as X

md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
md.detail = True


class Func:
    __slots__ = ('va', 'size', 'name', 'obj', 'inline', 'calls', 'strings', 'consts', 'globals',
                 'ninsn', 'frame', 'insns', 'thisoffs')

    def __init__(self, va, size, name=None, obj=None, inline=False):
        self.va = va
        self.size = size
        self.name = name or 'FUN_%08x' % va
        self.obj = obj
        self.inline = inline
        self.calls = []
        self.strings = set()
        self.consts = set()
        self.globals = set()
        self.ninsn = 0
        self.frame = False
        self.insns = []
        self.thisoffs = set()


class Image:
    def __init__(self, path):
        self.path = path
        self.pe = pefile.PE(path)
        self.base = self.pe.OPTIONAL_HEADER.ImageBase
        self.mem = self.pe.get_memory_mapped_image()
        self.end = self.base + len(self.mem)
        t = [s for s in self.pe.sections if s.Name.startswith(b'.text')][0]
        self.t0 = self.base + t.VirtualAddress
        self.t1 = self.t0 + t.Misc_VirtualSize
        self.imports = {}
        for imp in getattr(self.pe, 'DIRECTORY_ENTRY_IMPORT', []):
            for i in imp.imports:
                nm = i.name.decode() if i.name else '%s#%d' % (imp.dll.decode().lower(), i.ordinal)
                self.imports[i.address] = nm
        self.funcs = {}
        self._strcache = {}

    def rd(self, va, n):
        o = va - self.base
        return self.mem[o:o + n]

    def cstr(self, va):
        if va in self._strcache:
            return self._strcache[va]
        r = None
        if self.base <= va < self.end and not (self.t0 <= va < self.t1):
            b = self.rd(va, 200)
            e = b.find(b'\0')
            if e >= 4:
                s = b[:e]
                if all(32 <= c < 127 or c in (9, 10, 13) or c >= 0xa0 for c in s):
                    # require the previous byte to be a terminator or non-text, so we do not
                    # pick up the middle of another string
                    r = s.decode('latin-1')
        self._strcache[va] = r
        return r

    def in_image(self, v):
        return self.base + 0x1000 <= v < self.end

    def analyse(self, f):
        code = self.rd(f.va, f.size)
        head = code[:3]
        f.frame = head == b'\x55\x8b\xec'
        calls = []
        for ins in md.disasm(code, f.va):
            f.ninsn += 1
            m = ins.mnemonic
            ops = ins.operands
            f.insns.append((ins.address, m, ins.op_str))
            if m == 'call' or m == 'jmp' or (m[0] == 'j' and False):
                if ops and ops[0].type == X.X86_OP_IMM:
                    t = ops[0].imm & 0xffffffff
                    if m == 'call' or not (f.va <= t < f.va + f.size):
                        if self.t0 <= t < self.t1:
                            calls.append(t)
                    continue
            if m in ('ret', 'retn', 'int3', 'nop'):
                continue
            stackadj = m in ('add', 'sub') and ops and ops[0].type == X.X86_OP_REG and ops[0].reg == X.X86_REG_ESP
            for op in ops:
                if op.type == X.X86_OP_IMM:
                    if stackadj or m[0] == 'j' or m == 'call':
                        continue
                    v = op.imm & 0xffffffff
                    self._value(f, v, calls)
                elif op.type == X.X86_OP_MEM:
                    base = op.mem.base
                    disp = op.mem.disp & 0xffffffff
                    if base == X.X86_REG_ESP:
                        continue
                    if base == X.X86_REG_EBP and f.frame:
                        continue
                    if base == 0 and op.mem.index == 0:
                        if disp in self.imports:
                            calls.append('imp:' + self.imports[disp])
                        elif self.in_image(disp):
                            f.globals.add(disp)
                        continue
                    if disp == 0:
                        continue
                    if self.in_image(disp):
                        f.globals.add(disp)      # table[index*scale]
                        continue
                    f.consts.add(disp if disp < 0x80000000 else disp - 0x100000000)
        f.calls = calls

    def _value(self, f, v, calls):
        if self.in_image(v):
            s = self.cstr(v)
            if s is not None:
                f.strings.add(s)
            elif self.t0 <= v < self.t1:
                calls.append(('ref', v))        # function pointer taken
            else:
                f.globals.add(v)
            return
        f.consts.add(v if v < 0x80000000 else v - 0x100000000)

    def resolve_thunks(self):
        """calls to `jmp [IAT]` stubs become import calls."""
        thunk = {}
        for va, f in self.funcs.items():
            b = self.rd(va, 6)
            if b[:2] == b'\xff\x25':
                slot = struct.unpack('<I', b[2:6])[0]
                if slot in self.imports:
                    thunk[va] = 'imp:' + self.imports[slot]
        for f in self.funcs.values():
            f.calls = [thunk.get(c, c) if isinstance(c, int) else c for c in f.calls]
        return thunk


def load_original(exe, ghidra_tsv):
    img = Image(exe)
    starts = {}
    for line in open(ghidra_tsv, encoding='utf-8'):
        p = line.rstrip('\n').split('\t')
        if len(p) < 3:
            continue
        va = int(p[0], 16)
        if img.t0 <= va < img.t1:
            starts[va] = int(p[1])
    # add direct call targets Ghidra missed
    blob = img.rd(img.t0, img.t1 - img.t0)
    for i in range(len(blob) - 5):
        if blob[i] == 0xe8:
            t = img.t0 + i + 5 + struct.unpack_from('<i', blob, i + 1)[0]
            if img.t0 <= t < img.t1 and (t & 0xf) == 0 and t not in starts:
                starts[t] = 0
    order = sorted(starts)
    for i, va in enumerate(order):
        nxt = order[i + 1] if i + 1 < len(order) else img.t1
        size = starts[va] or (nxt - va)
        size = min(size, nxt - va) if nxt > va else size
        f = Func(va, size)
        img.funcs[va] = f
    for f in img.funcs.values():
        img.analyse(f)
    img.resolve_thunks()
    return img


MAPLINE = re.compile(r'^\s*([0-9a-f]{4}):([0-9a-f]{8})\s+(\S+)\s+([0-9a-f]{8})\s+(f?)\s*(i?)\s+(\S+)\s*$')


def load_rebuilt(exe, mapfile):
    img = Image(exe)
    syms = {}
    for line in open(mapfile, encoding='latin-1'):
        m = MAPLINE.match(line)
        if not m:
            continue
        sec, off, name, va, isf, isi, obj = m.groups()
        va = int(va, 16)
        if not (img.t0 <= va < img.t1):
            continue
        if not isf:
            continue
        if va not in syms:
            syms[va] = (name, obj, bool(isi))
    order = sorted(syms)
    for i, va in enumerate(order):
        nxt = order[i + 1] if i + 1 < len(order) else img.t1
        name, obj, inl = syms[va]
        f = Func(va, nxt - va, name, obj, inl)
        # trim trailing int3 padding
        code = img.rd(va, f.size)
        n = len(code)
        while n > 0 and code[n - 1] == 0xcc:
            n -= 1
        f.size = n
        img.funcs[va] = f
    for f in img.funcs.values():
        img.analyse(f)
    img.resolve_thunks()
    return img


def undecorate(name):
    """Readable form of an MSVC mangled name: ?Method@Class@@... -> Class::Method"""
    if name.startswith('??0'):
        m = re.match(r'\?\?0(\w+)@@', name)
        return '%s::%s' % (m.group(1), m.group(1)) if m else name
    if name.startswith('??1'):
        m = re.match(r'\?\?1(\w+)@@', name)
        return '%s::~%s' % (m.group(1), m.group(1)) if m else name
    m = re.match(r'\?(\w+)@(\w+)@@', name)
    if m:
        return '%s::%s' % (m.group(2), m.group(1))
    m = re.match(r'\?(\w+)@@', name)
    if m:
        return m.group(1)
    if name.startswith('_'):
        return name[1:].split('@')[0]
    return name
