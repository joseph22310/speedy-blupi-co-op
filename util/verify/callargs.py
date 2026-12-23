"""Show the instructions leading to every call of TARGET.
usage: callargs.py EXE FUNCTIONS_TSV TARGET_HEX [N_BEFORE]
"""
import sys, bisect
import pefile, capstone
exe, tsv, target = sys.argv[1], sys.argv[2], int(sys.argv[3], 16)
nb = int(sys.argv[4]) if len(sys.argv) > 4 else 7
pe = pefile.PE(exe, fast_load=True)
base = pe.OPTIONAL_HEADER.ImageBase
text = [s for s in pe.sections if s.Name.startswith(b'.text')][0]
data = text.get_data()
tva = base + text.VirtualAddress
starts = []
for line in open(tsv, encoding='utf-8'):
    p = line.split('\t')
    try:
        starts.append(int(p[0], 16))
    except ValueError:
        pass
starts.sort()
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
for i, s in enumerate(starts):
    e = starts[i + 1] if i + 1 < len(starts) else tva + len(data)
    if s < tva or s >= tva + len(data):
        continue
    ins = list(md.disasm(data[s - tva:e - tva], s))
    for k, x in enumerate(ins):
        if x.mnemonic == 'call' and x.op_str == hex(target):
            print('--- call at %08x in fn %08x' % (x.address, s))
            for y in ins[max(0, k - nb):k]:
                print('   %08x  %-6s %s' % (y.address, y.mnemonic, y.op_str))
