<#
    test-plugin.ps1 - every section of the plugin's tests, in parts side by side. Each part has a
    temp folder of its own, since the tests write presets and projects there. All of it runs, as
    "ctest -R plugin" does in turn; the count of sections is checked. Build first.

        .\scripts\test-plugin.ps1 [-Parts 8]
#>
param([int]$Parts = 8)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $root 'build\plugin\tests\Release\test_plugin.exe'
$out = Join-Path $root 'build\test-parts'
$running = @()
foreach ($k in 1..$Parts) {
    $dir = Join-Path $out $k
    New-Item -ItemType Directory -Force $dir | Out-Null
    $env:TMP = $dir; $env:TEMP = $dir
    $p = Start-Process $exe "--part $k $Parts" -WorkingDirectory $dir -RedirectStandardOutput "$dir\out.log" -RedirectStandardError "$dir\err.log" -PassThru -WindowStyle Hidden
    $null = $p.Handle       # kept, or the exit code is lost
    $running += $p
}
$bad = 0; $ran = 0
foreach ($k in 1..$Parts) {
    $running[$k - 1].WaitForExit()
    $code = $running[$k - 1].ExitCode
    $log = Get-Content "$out\$k\out.log"
    $ran += @($log | Where-Object { $_ -like 'section *' }).Count
    $log | Where-Object { $_ -like 'section *' -or $_ -like 'FAIL*' -or $_ -like 'stopped*' }
    if ($code -ne 0) { $bad++; Write-Host "part $k failed (exit $code): $out\$k\out.log" }
}
$want = @(Select-String -Path (Join-Path $root 'plugin\tests\test_plugin.cpp') -Pattern '^        \{ "\w+", \[&\] \{').Count
if ($ran -ne $want) { throw "$ran sections ran, not $want" }
if ($bad) { throw "$bad parts failed" }
Write-Host "All $ran sections passed."
