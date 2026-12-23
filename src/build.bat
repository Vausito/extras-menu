@echo off
rem Builds extras_menu.asi. Needs Visual Studio 2022 (C++ desktop tools, x64).
where cl >nul 2>nul || call "%ProgramFiles%\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0"
cl /nologo /W4 /O2 /EHsc /LD /MT /utf-8 /std:c++20 /I vise /D_CRT_SECURE_NO_WARNINGS extras_menu.cpp /Fe:extras_menu.asi kernel32.lib user32.lib || exit /b 1
del extras_menu.obj extras_menu.exp extras_menu.lib 2>nul
