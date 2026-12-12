@echo off
setlocal
cd /d "%~dp0"
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
if not exist build mkdir build
set CL=/nologo /std:c++20 /utf-8 /O2 /MT /W4 /EHsc
cl /c ..\..\src\layout_table.cpp /Fobuild\desh_layout.obj || exit /b 1
cl replay.cpp /Fobuild\replay.obj build\desh_layout.obj /Fe:build\replay.exe || exit /b 1
echo Built build\replay.exe
