@echo off
rem A build with the dev cursor and menu request files. Never ship it.
setlocal
set "DESH_DEFINES=/DDESHROUDED_DEV /DGREENEYE_INPUT_TEST"
set "DESH_OUT=bin-dev\loader"
call "%~dp0build.bat"
