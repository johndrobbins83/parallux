<#
    report.ps1 - run every WAV in test-audio through every setting, per band, and
    save the table to out\report.txt. Private: both folders are gitignored.

        .\scripts\report.ps1
#>
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path -Parent $PSScriptRoot)

$render = 'build-core\render\Release\render.exe'
if (-not (Test-Path $render)) { throw "run .\scripts\test-core.ps1 first" }

$wavs = @(Get-ChildItem test-audio -Filter *.wav | ForEach-Object { $_.FullName })
if ($wavs.Count -eq 0) { throw "no WAV files in test-audio" }

New-Item -ItemType Directory -Force out | Out-Null
& $render --report @wavs | Out-File out\report.txt -Encoding utf8
if ($LASTEXITCODE -ne 0) { throw "a file failed - see out\report.txt" }
Write-Host "$($wavs.Count) files -> out\report.txt" -ForegroundColor Green
