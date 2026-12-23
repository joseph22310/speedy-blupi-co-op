@echo off
rem Analysis build of sb2-decomp: optimised, no inlining surprises, static CRT, map file.
rem usage: abuild.cmd <repo dir> <out dir>
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul 2>&1
set REPO=%~1
set OUT=%~2
if not exist "%OUT%" mkdir "%OUT%"
cd /d "%REPO%"
set CF=/nologo /c /W0 /O2 /Ob1 /Oy /GS- /Gy- /GF /MT /arch:IA32 /Zi /FAs /D_CRT_SECURE_NO_WARNINGS /D_CRT_NONSTDC_NO_DEPRECATE /DWIN32 /D_WIN32 /DNDEBUG /UUNICODE /U_UNICODE /Idxsdk3\sdk\inc /Ibass\inc /Isrc
cl %CF% /Fo"%OUT%\\" /Fa"%OUT%\\" /Fd"%OUT%\vc.pdb" /MP src\*.cpp > "%OUT%\cl.log" 2>&1
if errorlevel 1 ( echo COMPILE FAILED & type "%OUT%\cl.log" | findstr /C:"error" & exit /b 1 )
rc /nologo /fo "%OUT%\res.res" /i resource /i src resource\speedy-e.rc > "%OUT%\rc.log" 2>&1
if errorlevel 1 ( echo RC FAILED & type "%OUT%\rc.log" & exit /b 1 )
link /nologo /OUT:"%OUT%\sb2.exe" /MAP:"%OUT%\sb2.map" /MAPINFO:EXPORTS /DEBUG /PDB:"%OUT%\sb2.pdb" /OPT:NOREF /OPT:NOICF /INCREMENTAL:NO /SUBSYSTEM:WINDOWS /FIXED /BASE:0x400000 /DYNAMICBASE:NO /SAFESEH:NO "%OUT%\*.obj" "%OUT%\res.res" dxsdk3\sdk\lib\ddraw.lib dxsdk3\sdk\lib\dsound.lib dxsdk3\sdk\lib\dplayx.lib dxsdk3\sdk\lib\dxguid.lib bass\lib\*.lib winmm.lib kernel32.lib user32.lib gdi32.lib legacy_stdio_definitions.lib > "%OUT%\link.log" 2>&1
if errorlevel 1 ( echo LINK FAILED & type "%OUT%\link.log" & exit /b 1 )
echo BUILD OK
