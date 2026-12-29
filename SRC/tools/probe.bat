@echo off
cd /d "C:\Program Files (x86)\MUSG-05 Gaming Mouse\SRC"
call "C:\Program Files (x86)\Microsoft Visual Studio 10.0\VC\vcvarsall.bat" x86 >nul 2>&1
echo === probe A: source only ===
cl /nologo "app\main.c"
echo rcA=%ERRORLEVEL%
echo === probe B: + /I include ===
cl /nologo /I"include" "app\main.c"
echo rcB=%ERRORLEVEL%
