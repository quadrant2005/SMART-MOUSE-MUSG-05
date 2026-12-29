@echo off
setlocal EnableExtensions
cd /d "%~dp0.."
call "C:\Program Files (x86)\Microsoft Visual Studio 10.0\VC\vcvarsall.bat" x86 >nul 2>&1
set "KIT=C:\Program Files (x86)\Windows Kits\10"
set "SDK=10.0.17763.0"
set "INCLUDE=%KIT%\Include\%SDK%\um;%KIT%\Include\%SDK%\shared;%INCLUDE%"
set "LIB=%KIT%\Lib\%SDK%\um\x86;%~dp0..\deps\libs;%LIB%"
if not exist out\tools mkdir out\tools
echo [build] musgwatch.exe  C89 (/TC) VS2010
cl /nologo /TC /O2 /W3 /D_CRT_SECURE_NO_WARNINGS /I"include" /Fo"out\tools\musgwatch.obj" /c tools\musgwatch.c || goto fail
cl /nologo /TC /O2 /W3 /D_CRT_SECURE_NO_WARNINGS /I"include" /Fo"out\tools\musgwatch_hid.obj" /c app\hiddev.c || goto fail
link /nologo /SUBSYSTEM:CONSOLE /OUT:tools\musgwatch.exe out\tools\musgwatch.obj out\tools\musgwatch_hid.obj user32.lib hid.lib setupapi.lib kernel32.lib || goto fail
echo [build] OK -> tools\musgwatch.exe
exit /b 0
:fail
echo [build] FAILED
exit /b 1
