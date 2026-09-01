@echo off
setlocal
pushd "%~dp0"
cls
echo Building the 64-bit native Windows game...

windres game_resources.rc -O coff -o game_resources.res
if errorlevel 1 goto build_failed

gcc -std=c11 -Wall -Wextra -Wpedantic -O2 -mwindows main_win32.c game_resources.res -o ..\windows\Lilly_n_Flip.exe -lgdi32 -luser32 -lkernel32 -lwinmm -lm
if errorlevel 1 goto build_failed

del game_resources.res
echo.
echo =================================================
echo  Build completed successfully.
echo  ..\windows\Lilly_n_Flip.exe is a 64-bit Windows GUI executable.
echo =================================================

if /I "%~1"=="--no-run" goto build_complete
start "" "..\windows\Lilly_n_Flip.exe"

:build_complete
popd
exit /b 0

:build_failed
del game_resources.res 2>nul
echo.
echo Build failed.
popd
pause
exit /b 1
