@echo off
setlocal
cd /d "%~dp0.."
call "C:\Program Files (x86)\Microsoft Visual Studio 10.0\VC\vcvarsall.bat" x86 >nul 2>&1
set "KIT=C:\Program Files (x86)\Windows Kits\10"
set "SDK=10.0.17763.0"
set "INCLUDE=%KIT%\Include\%SDK%\um;%KIT%\Include\%SDK%\shared;%INCLUDE%"
set "LIB=%KIT%\Lib\%SDK%\um\x86;%~dp0..\deps\libs;%LIB%"
if not exist out\Release mkdir out\Release
cl /nologo /TC /O2 /W3 /D_CRT_SECURE_NO_WARNINGS /Foout\Release\ /Fe"out\Release\hidprobe.exe" tools\hidprobe.c hid.lib setupapi.lib || exit /b 1
echo built out\Release\hidprobe.exe
