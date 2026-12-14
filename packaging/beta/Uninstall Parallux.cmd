@echo off
rem Parallux beta - removes the plugin. Your own presets and settings, in %APPDATA%\Parallux, are
rem left in place; delete that folder too if you want everything gone.
setlocal
set "VST=%CommonProgramW6432%\VST3"
set "CLAP=%CommonProgramW6432%\CLAP"
rem For testing, PX_VST3_DIR and PX_CLAP_DIR point somewhere else.
if not "%PX_VST3_DIR%"=="" set "VST=%PX_VST3_DIR%"
if not "%PX_CLAP_DIR%"=="" set "CLAP=%PX_CLAP_DIR%"
set "DST=%VST%\Parallux.vst3"
set "DSTCLAP=%CLAP%\Parallux.clap"
if not exist "%DST%" if not exist "%DSTCLAP%" (
    echo Parallux is not installed in %VST% or %CLAP%.
    if "%PX_NOPAUSE%"=="" pause
    exit /b 0
)
rem Not yet allowed to change that folder: ask Windows, and run again with permission.
if exist "%DST%" (
    2>nul (>"%VST%\.parallux-check" echo.) || goto :ask
    del "%VST%\.parallux-check"
)
if exist "%DSTCLAP%" (
    2>nul (>"%CLAP%\.parallux-check" echo.) || goto :ask
    del "%CLAP%\.parallux-check"
)
if exist "%DST%" rmdir /s /q "%DST%" 2>nul
if exist "%DST%" goto :inuse
if exist "%DSTCLAP%" del /q "%DSTCLAP%" 2>nul
if exist "%DSTCLAP%" goto :inuse
echo Parallux is removed.
if "%PX_NOPAUSE%"=="" pause
exit /b 0

:inuse
echo Parallux is open in a host right now. Close the host and run this again.
if "%PX_NOPAUSE%"=="" pause
exit /b 1

:ask
powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
exit /b 0
