@echo off
rem Parallux beta - removes the plugin. Your own presets and settings, in %APPDATA%\Parallux, are
rem left in place; delete that folder too if you want everything gone.
setlocal
set "VST=%CommonProgramW6432%\VST3"
rem For testing, PX_VST3_DIR points somewhere else.
if not "%PX_VST3_DIR%"=="" set "VST=%PX_VST3_DIR%"
set "DST=%VST%\Parallux.vst3"
if not exist "%DST%" (
    echo Parallux is not installed in %VST%.
    if "%PX_NOPAUSE%"=="" pause
    exit /b 0
)
rem Not yet allowed to change that folder: ask Windows, and run again with permission.
2>nul (>"%VST%\.parallux-check" echo.) || goto :ask
del "%VST%\.parallux-check"
rmdir /s /q "%DST%" 2>nul
if exist "%DST%" (
    echo Parallux is open in a host right now. Close the host and run this again.
    if "%PX_NOPAUSE%"=="" pause
    exit /b 1
)
echo Parallux is removed.
if "%PX_NOPAUSE%"=="" pause
exit /b 0

:ask
powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
exit /b 0
