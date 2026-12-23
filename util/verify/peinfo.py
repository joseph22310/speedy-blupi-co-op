import sys, pefile, datetime
pe = pefile.PE(sys.argv[1])
print('ImageBase %#x  Entry %#x  TimeDateStamp %s' % (pe.OPTIONAL_HEADER.ImageBase, pe.OPTIONAL_HEADER.AddressOfEntryPoint,
      datetime.datetime.fromtimestamp(pe.FILE_HEADER.TimeDateStamp, datetime.UTC)))
print('Linker %d.%d  Subsystem %d' % (pe.OPTIONAL_HEADER.MajorLinkerVersion, pe.OPTIONAL_HEADER.MinorLinkerVersion, pe.OPTIONAL_HEADER.Subsystem))
for s in pe.sections:
    print('%-8s va=%#07x vsz=%#07x raw=%#07x rsz=%#07x' % (s.Name.rstrip(b'\0').decode(), s.VirtualAddress, s.Misc_VirtualSize, s.PointerToRawData, s.SizeOfRawData))
for imp in pe.DIRECTORY_ENTRY_IMPORT:
    print(imp.dll.decode(), len(imp.imports))
print('debug dir:', hasattr(pe, 'DIRECTORY_ENTRY_DEBUG'))
# Rich header
rh = pe.parse_rich_header()
if rh:
    vals = rh['values']
    for i in range(0, len(vals), 2):
        print('rich: prodid=%d build=%d count=%d' % (vals[i] >> 16, vals[i] & 0xffff, vals[i+1]))
