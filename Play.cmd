@echo off
cd /d "%~dp0"
set "EXE=PS2Recomp\out\build\ps2xRuntime\Release\ps2EntryRunner.exe"
if not exist "%EXE%" (
  echo The game is not made yet. Run Install.cmd first.
  pause
  exit /b 1
)
set "PS2X_MODS_DIR=%~dp0mods"
start "" "%EXE%" "%~dp0game\SLUS_207.95"
