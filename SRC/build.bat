@echo off
setlocal EnableExtensions
cd /d "%~dp0"
call "C:\Program Files (x86)\Microsoft Visual Studio 10.0\VC\vcvarsall.bat" x86 >nul 2>&1
set "KIT=C:\Program Files (x86)\Windows Kits\10"
set "SDK=10.0.17763.0"
set "INCLUDE=%KIT%\Include\%SDK%\um;%KIT%\Include\%SDK%\shared;%INCLUDE%"
set "LIB=%KIT%\Lib\%SDK%\um\x86;%~dp0deps\libs;%LIB%"
if not exist out\Release mkdir out\Release
echo [build] OemDRV.exe  C89/C90 (/TC) VS2010 + Win10 SDK %SDK%
for %%F in (main cfgini hiddev prostore skin ui_skin) do (
  cl /nologo /TC /O2 /W3 /D_CRT_SECURE_NO_WARNINGS /I"include" /Foout\Release\ /c "app\%%F.c" || goto fail
)
echo [link] OemDRV.exe
link /nologo /SUBSYSTEM:WINDOWS /OUT:out/Release/OemDRV.exe out/Release/main.obj out/Release/cfgini.obj out/Release/hiddev.obj out/Release/prostore.obj out/Release/skin.obj out/Release/ui_skin.obj user32.lib gdi32.lib msimg32.lib comdlg32.lib hid.lib setupapi.lib shell32.lib advapi32.lib kernel32.lib || goto fail
echo [build] OK -> %~dp0out\Release\OemDRV.exe
exit /b 0
:fail
echo [build] FAILED
exit /b 1
