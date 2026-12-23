@echo off
rem Syntax/type check of ONE .cpp file (anywhere on disk) against the repo headers. No object file is written.
rem usage: ccheck.cmd <repo dir> <file.cpp>
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul 2>&1
set REPO=%~1
cl /nologo /Zs /W0 /D_CRT_SECURE_NO_WARNINGS /D_CRT_NONSTDC_NO_DEPRECATE /DWIN32 /D_WIN32 /DNDEBUG /UUNICODE /U_UNICODE /I"%REPO%\dxsdk3\sdk\inc" /I"%REPO%\bass\inc" /I"%REPO%\src" "%~2"
if errorlevel 1 ( echo CHECK FAILED & exit /b 1 )
echo CHECK OK
