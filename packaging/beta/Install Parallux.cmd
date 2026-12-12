@echo off
rem Parallux beta - installs the plugin for every VST3 host on this computer.
rem Copies Parallux.vst3, from beside this file, into C:\Program Files\Common Files\VST3.
rem Windows asks once for permission: that folder belongs to the system.
setlocal
set "SRC=%~dp0Parallux.vst3"
set "VST=%CommonProgramW6432%\VST3"
rem For testing, PX_VST3_DIR puts it somewhere else.
if not "%PX_VST3_DIR%"=="" set "VST=%PX_VST3_DIR%"
set "DST=%VST%\Parallux.vst3"
set "DLL=Contents\x86_64-win\Parallux.vst3"

if not exist "%SRC%\%DLL%" (
    echo Parallux.vst3 is not beside this file. Unzip the whole download first, then run this again.
    pause
    exit /b 1
)

rem Not yet allowed to write there: ask Windows, and run again with permission.
if not exist "%VST%" mkdir "%VST%" 2>nul
2>nul (>"%VST%\.parallux-check" echo.) || goto :ask
del "%VST%\.parallux-check"

if exist "%DST%\%DLL%" (
    2>nul (>>"%DST%\%DLL%" call;) || goto :inuse
)
robocopy "%SRC%" "%DST%" /MIR /R:1 /W:1 /NJH /NJS /NFL /NDL /NP >nul
if errorlevel 8 goto :failed
fc /b "%SRC%\%DLL%" "%DST%\%DLL%" >nul || goto :failed
echo.
echo Parallux is installed in %DST%
echo In FL Studio: Options, Manage plugins, Find installed plugins. Then add Parallux to a mixer slot.
echo.
if "%PX_NOPAUSE%"=="" pause
exit /b 0

:ask
powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
exit /b 0

:inuse
echo Parallux is open in a host right now. Close the host, or remove Parallux from the
echo project, and run this again.
if "%PX_NOPAUSE%"=="" pause
exit /b 1

:failed
echo The copy failed. Run this again; if it fails again, copy the Parallux.vst3 folder into
echo %VST% by hand.
if "%PX_NOPAUSE%"=="" pause
exit /b 1
