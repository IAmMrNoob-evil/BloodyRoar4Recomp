@echo off
rem Makes the game from your own copy. You can also drop your .iso onto this file.
set "BR4_GAME=%~1"
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\install.ps1"
set "CODE=%errorlevel%"
pause
exit /b %CODE%
