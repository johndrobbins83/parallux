# The host matrix's automated rows (Stage G, step 2; docs/HOST_MATRIX.md).
#
# Runs the Release VST3 through pluginval at strictness 10, with the editor
# opened (this machine has a screen, unlike CI), at every sample rate and a
# spread of block sizes from 32 to 1,024 that includes odd sizes like the ones
# FL Studio hands over, twice in a random order. The wrapper tests already
# cover layouts, latency, state and export-against-live; this adds a host's
# view of the finished binary.
#
#   .\scripts\host-matrix.ps1              # the build in build\
#   .\scripts\host-matrix.ps1 -Plugin <path to Parallux.vst3>
#
# The log goes to out\host-matrix\ and the summary to the console. Exit code 0
# only if pluginval passed.

param(
    [string]$Plugin = "$PSScriptRoot\..\build\plugin\Parallux_artefacts\Release\VST3\Parallux.vst3",
    [string]$Pluginval = "$PSScriptRoot\..\out\pv\x\pluginval.exe",
    [string]$Rates = "44100,48000,88200,96000",
    [string]$Blocks = "32,64,100,128,256,441,512,1000,1024",
    [int]$Seed = 1211
)

$ErrorActionPreference = 'Stop'
$Plugin = (Resolve-Path $Plugin).Path
if (-not (Test-Path $Pluginval)) {
    throw "pluginval not found at $Pluginval. Get it from https://github.com/Tracktion/pluginval/releases and pass -Pluginval."
}
$Pluginval = (Resolve-Path $Pluginval).Path

$logs = Join-Path $PSScriptRoot "..\out\host-matrix"
New-Item -ItemType Directory -Force $logs | Out-Null
$logs = (Resolve-Path $logs).Path
$stamp = Get-Date -Format 'yyyy-MM-dd_HHmm'
$name = "pluginval_$stamp.txt"
$log = Join-Path $logs $name

Write-Host "pluginval: $Plugin"
Write-Host "  rates $Rates; blocks $Blocks; seed $Seed; log $log"
$t0 = Get-Date
# pluginval is a windowed program: Start-Process -Wait, as CI does, or the
# shell returns before it has run.
$p = Start-Process -FilePath $Pluginval -Wait -PassThru -NoNewWindow -ArgumentList @(
    '--strictness-level', '10', '--validate-in-process',
    '--sample-rates', $Rates, '--block-sizes', $Blocks,
    '--repeat', '2', '--randomise', '--random-seed', "$Seed", '--timeout-ms', '120000',
    '--output-dir', "`"$logs`"", '--output-filename', $name,
    '--validate', "`"$Plugin`"")
$code = $p.ExitCode
if ($null -eq $code) { $code = 1 }
$mins = [math]::Round(((Get-Date) - $t0).TotalMinutes, 1)

$lines = if (Test-Path $log) { Get-Content $log } else { @("(no log written)") }
$fails = $lines | Select-String -Pattern '!!! |FAILED|\*\*\* FAILED' | Select-Object -First 20
Write-Host ""
if ($code -eq 0) {
    Write-Host "PASS: pluginval at strictness 10, $mins minutes."
} else {
    Write-Host "FAIL: pluginval exit code $code after $mins minutes."
    $fails | ForEach-Object { Write-Host "  $($_.Line)" }
}
exit $code
