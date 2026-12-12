@echo off
setlocal
cd /d "%~dp0"
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
if not exist build mkdir build
if not defined DESH_OUT set "DESH_OUT=bin\loader"
if not exist "%DESH_OUT%" mkdir "%DESH_OUT%"
rc /nologo /fo build\default_ini.res src\default_ini.rc || exit /b 1
cl /nologo /std:c++20 /utf-8 /O2 /MT /W4 /EHa /DUNICODE %DESH_DEFINES% /Fobuild\ /LD src\main.cpp src\layout_table.cpp build\default_ini.res /link /MAP:build\deshrouded.map /IMPLIB:build\deshrouded.lib /OUT:%DESH_OUT%\deshrouded.dll user32.lib kernel32.lib winmm.lib advapi32.lib || exit /b 1
copy /y mod.json %DESH_OUT%\mod.json >nul || exit /b 1
if exist %DESH_OUT%\deshrouded.ini del %DESH_OUT%\deshrouded.ini
echo Built %DESH_OUT%\deshrouded.dll for Greeneye Loader API 2
