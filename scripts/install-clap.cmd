@echo off
rem Parallux - install the CLAP that was last built, for the CLAP row of docs\HOST_MATRIX.md.
rem Double-click it, with the DAW closed. Windows asks for permission: the CLAP folder is for
rem administrators. To take it out again, run it with  remove.
setlocal
set "SRC=%~dp0..\build\plugin\Parallux_artefacts\Release\CLAP\Parallux.clap"
set "DST=%CommonProgramW6432%\CLAP"

net session >nul 2>&1
if errorlevel 1 (
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -ArgumentList '%~1 ' -Verb RunAs"
    exit /b
)

if /i "%~1"=="remove" (
    del "%DST%\Parallux.clap" && echo Removed.
    pause
    exit /b
)
if not exist "%SRC%" echo No CLAP has been built yet. & pause & exit /b 1
if not exist "%DST%" mkdir "%DST%"
copy /y "%SRC%" "%DST%\Parallux.clap" >nul
if errorlevel 1 echo It could not be copied. Is the DAW open? & pause & exit /b 1
fc /b "%SRC%" "%DST%\Parallux.clap" >nul
if errorlevel 1 echo The copy does not match the build. & pause & exit /b 1
echo Installed and checked: %DST%\Parallux.clap
pause
