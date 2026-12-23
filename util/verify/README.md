# Checking the decompilation against the original executable

These tools were written by Claude, an AI model made by Anthropic. See [How AI was used](../../README.md#how-ai-was-used).

These scripts compare a build of this repository with the original `Blupi.exe`
(Speedy Blupi 2 / Speedy Eggbert 2, version 2.2, English) function by function.
They only read the original executable; nothing here runs it.

The original game is freeware and can be downloaded from blupi.org. It is not part of this
repository: point the scripts at your own copy.

## Requirements

- Python 3 with `capstone` and `pefile` (`pip install capstone pefile`)
- Ghidra (tested with 12.2) and a JDK, for the decompilation export
- Visual Studio Build Tools with the x86 C++ toolset (tested with v143), for the analysis build

On Windows keep Ghidra in a short path: its native decompiler fails silently when the path to
`decompile.exe` exceeds MAX_PATH.

## 1. Export the original with Ghidra

```
analyzeHeadless <project dir> sb2 -import Blupi.exe ^
    -scriptPath util\verify\ghidra_scripts ^
    -preScript PreOpts.java -postScript ExportAll.java <out dir>
```

This writes `functions.tsv` (address, size, name of each function) and `decompiled.c`
(Ghidra's C for each function) into `<out dir>`.

## 2. Build the repository for analysis

```
util\verify\abuild.cmd <repo dir> <build dir>
```

This is not the shipping configuration. It compiles every file in `src` with optimisation,
limited inlining and no COMDAT folding, and links with a map file at the original image base,
so that every function exists once and can be found by name. Output: `<build dir>\sb2.exe`
and `sb2.map`. The script expects the Build Tools in their default location.

## 3. Match functions

```
py util\verify\match.py Blupi.exe <out dir>\functions.tsv <build dir>\sb2.exe <build dir>\sb2.map match.tsv
```

Pairs original functions with rebuilt ones structurally: shared string literals first, then
call sequences, then definition order inside a translation unit, then similarity. Writes
`match.tsv` (original address, size, decorated name, name, object file, how it was matched,
similarity), `match.tsv.pkl` and `match.tsv.unmatched.txt`.

The last column is a similarity score, not a proof. Low scores deserve a second look.

## 4. Report differences

```
py util\verify\report.py Blupi.exe <out dir>\functions.tsv <build dir>\sb2.exe <build dir>\sb2.map match.tsv.pkl report.txt [layout files]
```

For each matched pair the report lists calls, strings and constants that only one side has.
Calls and strings are reliable. Constants are noisy, because the original was built with
MSVC 5 and the rebuild is not; treat them as hints.

Layout files are optional and let the report name member offsets. Produce one per class with

```
cl /nologo /Zs /d1reportSingleClassLayoutCDecor /I src src\decor.cpp > CDecor.txt
```

## 5. Look at one function

```
py util\verify\gd.py  <out dir>\decompiled.c 4161c0                  Ghidra C of the original function
py util\verify\gdn.py <out dir>\decompiled.c match.tsv <layout dir> 4161c0   same, with callee and member names filled in
py util\verify\dis.py Blupi.exe dis 4161c0 400                        disassembly
py util\verify\dis.py Blupi.exe str "demo"                            where a string is and who uses it
py util\verify\dis.py Blupi.exe calls 415230                          callers of a function
```

`gdn.py` annotates member offsets only for `CDecor` and `CEvent`, whose layouts in this
repository line up with the original. `CPixmap` has extra members here, so its offsets are
shifted.

## Other helpers

- `bpatch.py FILE PATCHFILE` applies text replacements without changing the file's encoding
  or line endings (the sources mix Windows-1252 and UTF-8 with CRLF).
- `bpatch2.py FILE PATCHFILE...` does the same for several patch files, skipping blocks that
  are already applied and listing the ones that do not match.
- `bfunc.py FILE START_MARKER END_MARKER NEWTEXT` replaces a whole function body.
- `ccheck.cmd <repo dir> <file.cpp>` type-checks one source file (for example a patched copy)
  against the repository headers without building.
- `callargs.py EXE functions.tsv TARGET` prints the instructions before every call of an
  original function, to read the arguments at each call site.
- `cmpargs.py` counts, for one function, the calls of a callee per argument value in the
  original and in the source (for example every `PlaySound` in `BlupiStep` by sound number).
  Call sites merged by the original compiler make the counts approximate.
- `gaps.py <src dir>` lists methods that are declared but not defined, and trivial bodies.
- `peinfo.py EXE` prints basic PE header facts.
- `peek.py` dumps the features the matcher sees for a function, for debugging a bad match.

## Conventions used when fixing code from the original

- Data tables are named after the address they have in the original: the table at virtual
  address 0x4367d0 is `table_367d0`, stored as `{count, values...}`.
- A block rewritten from the original carries a comment `// original: 0x4xxxxx` with the
  address of the function it was taken from.
