@echo off
rem Drop a mod's folder onto this file: it builds the mod and puts it into mods, ready to use.
setlocal
if "%~1"=="" goto nothing
for %%i in ("%~1\.") do set "SRC=%%~fi"
for %%i in ("%~1\.") do set "NAME=%%~nxi"
for %%i in ("%~dp0..\..") do set "ROOT=%%~fi"
set "MODS=%ROOT%\mods"
rem Another mods folder, if one was chosen in the game (F2, Mods). The settings file is UTF-8.
set "INI=%ROOT%\PS2Recomp\out\build\ps2xRuntime\Release\ps2x_settings.ini"
for /f "tokens=2 delims=:." %%c in ('chcp') do set "PAGE=%%c"
chcp 65001 >nul
if exist "%INI%" for /f "usebackq tokens=1,* delims==" %%a in ("%INI%") do if "%%a"=="mods_folder" if not "%%b"=="" set "MODS=%%b"
chcp %PAGE% >nul
set "TO=%MODS%\%NAME%"
if not exist "%SRC%\mod.ini" goto noini
set "DLL=%NAME%.dll"
for /f "usebackq tokens=1,* delims==" %%a in ("%SRC%\mod.ini") do if /i "%%a"=="dll" set "DLL=%%b"
set FILES=
for %%f in ("%SRC%\*.c" "%SRC%\*.cpp") do call set FILES=%%FILES%% "%%~f"
if not defined FILES goto files

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VS="
if exist "%VSWHERE%" for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS goto nocompiler
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
set "WORK=%TEMP%\br4_mod_%NAME%"
if not exist "%WORK%" mkdir "%WORK%"
pushd "%WORK%"
cl /nologo /LD /MD /O2 /W3 /EHsc /utf-8 /std:c++20 /D_CRT_SECURE_NO_WARNINGS /I "%ROOT%\PS2Recomp\ps2xRuntime\src\lib\modding_framework" %FILES% /Fe:"%WORK%\%DLL%"
set "CODE=%errorlevel%"
popd
if not "%CODE%"=="0" goto failed
if not exist "%TO%" mkdir "%TO%"
copy /y "%WORK%\%DLL%" "%TO%\" >nul
if errorlevel 1 goto locked

:files
robocopy "%SRC%" "%TO%" /E /XF *.c *.cpp *.h /NFL /NDL /NJH /NJS /NP /R:1 /W:1 >nul
if errorlevel 8 goto locked
echo.
echo %NAME% is in "%MODS%". Start the game again to use it; F2, Mods switches it on and off.
pause
exit /b 0

:nothing
echo Drop a mod's folder onto this file.
goto stop
:noini
echo There is no mod.ini in "%SRC%", so this is not a mod's folder.
goto stop
:nocompiler
echo The C++ compiler is missing. The README says where to get it.
goto stop
:failed
echo.
echo It could not be built. The lines above say why.
goto stop
:locked
echo Could not write to "%TO%". Is the game still running?
:stop
pause
exit /b 1
