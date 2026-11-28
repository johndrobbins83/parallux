@echo off
rem Parallux - build the plugin and install the VST3 for FL Studio.
rem
rem   1. Remove Parallux from your FL project, or close FL Studio.
rem   2. Run this script.        (add  nobuild  to install the last build as it is)
rem   3. Open FL and load Parallux.
rem
rem For testing, PX_VST3_DIR overrides the destination folder.
setlocal

set "ROOT=%~dp0.."
if "%PX_VST3_DIR%"=="" set "PX_VST3_DIR=%CommonProgramW6432%\VST3"
set "SRC=%ROOT%\build\plugin\Parallux_artefacts\Release\VST3\Parallux.vst3"
set "DST=%PX_VST3_DIR%\Parallux.vst3"
set "DLL=Contents\x86_64-win\Parallux.vst3"

rem Checked before building, so a locked file costs seconds rather than a build.
rem The append writes nothing; it only fails if the file cannot be written.
if exist "%DST%\%DLL%" (
    2>nul (>>"%DST%\%DLL%" call;) || goto :locked
)

if /i "%~1"=="nobuild" goto :install
cmake --build "%ROOT%\build" --config Release
if errorlevel 1 (
    echo.
    echo The build failed, so nothing was installed.
    exit /b 1
)

:install
if not exist "%SRC%\%DLL%" (
    echo No Release build found. Run scripts\setup-plugin.ps1 once first.
    exit /b 1
)
robocopy "%SRC%" "%DST%" /MIR /R:1 /W:1 /NJH /NJS /NFL /NDL /NP >nul
if errorlevel 8 goto :copyfailed
fc /b "%SRC%\%DLL%" "%DST%\%DLL%" >nul || goto :copyfailed

echo.
echo Installed and checked: %DST%
for %%F in ("%DST%\%DLL%") do echo Built: %%~tF
echo.
exit /b 0

:locked
echo.
echo Cannot write to the installed Parallux. FL Studio probably has it loaded:
echo remove it from the project or close FL, then run this again.
echo Nothing was changed.
echo.
exit /b 2

:copyfailed
echo.
echo Copying failed, so the installed Parallux may be incomplete.
echo Close FL Studio and run this again.
echo.
exit /b 3
