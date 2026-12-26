<#
    test-core.ps1 - build and run the DSP core tests and the render tool's null
    test, with no JUCE and no plugin involved. This is the loop to run after
    every change to dsp/: it takes seconds, where a plugin build takes minutes.

        .\scripts\test-core.ps1
#>
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

cmake -B build-core -DPX_BUILD_TESTS=ON
if ($LASTEXITCODE -ne 0) { throw "cmake configure failed" }

cmake --build build-core --config Release --parallel 8
if ($LASTEXITCODE -ne 0) { throw "build failed" }

ctest --test-dir build-core -C Release --output-on-failure --parallel 8
if ($LASTEXITCODE -ne 0) { throw "tests failed" }

Write-Host "`nCore tests passed.`n" -ForegroundColor Green
