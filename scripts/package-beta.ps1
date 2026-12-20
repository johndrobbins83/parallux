# Parallux - make the beta package (Stage G, D-159).
#
#   .\scripts\package-beta.ps1            build, test, and zip what testers get
#   .\scripts\package-beta.ps1 -NoTests   skip the plugin tests (only to remake a zip already tested)
#
# Writes dist\Parallux-<version>-windows.zip: Parallux.vst3, Parallux.clap, "Read me first.txt", the install and
# uninstall scripts, LICENSE.txt and THIRD_PARTY.txt. The .pdb and the DLL it matches go to
# dist\symbols\<version>\, never into the zip: keep them for as long as testers have this build, as
# they turn a crash report's "Parallux.vst3+0x..." into a file and line.
param([switch]$NoTests)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

# The version as testers see it: CMake's version and PX_RELEASE_LABEL ("0.9.0 beta 1").
$version = (Select-String -Path CMakeLists.txt -Pattern '^\s*VERSION\s+(\d+\.\d+\.\d+)').Matches[0].Groups[1].Value
$label = (Select-String -Path build\CMakeCache.txt -Pattern '^PX_RELEASE_LABEL:STRING=(.*)$').Matches[0].Groups[1].Value
$shown = ($version + ' ' + $label).Trim()
$name = 'Parallux-' + ($shown -replace ' ', '-')
Write-Host "Packaging $shown"

# What is packaged is what is committed: a build from changes not in git could not be found again.
$dirty = git status --porcelain --untracked-files=no
if ($dirty) { throw "There are uncommitted changes. Commit them first, so the package matches a commit:`n$dirty" }
$commit = (git rev-parse --short HEAD).Trim()

cmake --build build --config Release
if ($LASTEXITCODE -ne 0) { throw 'The build failed.' }
if (-not $NoTests) {
    cmake --build build --config Release --target test_plugin
    if ($LASTEXITCODE -ne 0) { throw 'The tests did not build.' }
    $out = & build\plugin\tests\Release\test_plugin.exe
    if ($LASTEXITCODE -ne 0) { $out | Select-String 'FAIL'; throw 'The plugin tests failed; nothing was packaged.' }
    Write-Host 'Plugin tests: all good'
}

$art = 'build\plugin\Parallux_artefacts\Release\VST3'
$dll = "$art\Parallux.vst3\Contents\x86_64-win\Parallux.vst3"
if (-not (Test-Path $dll)) { throw "No built plugin at $dll" }
$clap = 'build\plugin\Parallux_artefacts\Release\CLAP\Parallux.clap'
if (-not (Test-Path $clap)) { throw "No built CLAP at $clap" }
$built = (Get-Item $dll).LastWriteTime.ToString('yyyy-MM-dd HH:mm')

$dist = Join-Path $root 'dist'
$stage = Join-Path $dist $name
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
New-Item -ItemType Directory -Force $stage | Out-Null
Copy-Item -Recurse "$art\Parallux.vst3" $stage
Copy-Item $clap $stage
Copy-Item 'packaging\beta\Install Parallux.cmd', 'packaging\beta\Uninstall Parallux.cmd' $stage
$readme = (Get-Content -Raw 'packaging\beta\Read me first.txt').Replace('{VERSION}', $shown).Replace('{BUILT}', $built).Replace('{COMMIT}', $commit)
# Windows line endings, so Notepad on any version shows it as written.
[IO.File]::WriteAllText((Join-Path $stage 'Read me first.txt'), ($readme -replace "`r?`n", "`r`n"))
[IO.File]::WriteAllText((Join-Path $stage 'LICENSE.txt'), ((Get-Content -Raw LICENSE) -replace "`r?`n", "`r`n"))
[IO.File]::WriteAllText((Join-Path $stage 'THIRD_PARTY.txt'), ((Get-Content -Raw THIRD_PARTY.md) -replace "`r?`n", "`r`n"))
Get-ChildItem $stage -Filter *.cmd | ForEach-Object { [IO.File]::WriteAllText($_.FullName, ((Get-Content -Raw $_.FullName) -replace "`r?`n", "`r`n")) }

$zip = Join-Path $dist "$name-windows.zip"
if (Test-Path $zip) { Remove-Item -Force $zip }
Compress-Archive -Path $stage -DestinationPath $zip

# The symbols for this build, beside the DLL they match.
$sym = Join-Path $dist "symbols\$name"
New-Item -ItemType Directory -Force $sym | Out-Null
Copy-Item "$art\Parallux.pdb", $dll $sym
# The CLAP is a DLL of its own, with its own: a crash report says which ("Parallux.clap+0x...").
New-Item -ItemType Directory -Force (Join-Path $sym 'CLAP') | Out-Null
Copy-Item $clap, ([IO.Path]::ChangeExtension($clap, '.pdb')) (Join-Path $sym 'CLAP')
Set-Content -Path (Join-Path $sym 'BUILD.txt') -Value "Parallux $shown`r`nCommit $commit`r`nBuilt $built"

$hash = (Get-FileHash $zip -Algorithm SHA256).Hash
Write-Host ''
Write-Host "Package:  $zip ($([math]::Round((Get-Item $zip).Length / 1MB, 1)) MB)"
Write-Host "SHA-256:  $hash"
Write-Host "Symbols:  $sym (keep these)"

# The update notice (D-181): what the website's file says once this version can be downloaded.
[IO.File]::WriteAllText((Join-Path $dist 'parallux-version.txt'), "$shown`r`n")
Write-Host ''
Write-Host 'When the testers'' page has this version, for Windows and Mac, and not before:'
Write-Host '  upload dist\parallux-version.txt to https://www.buffterrieraudio.com/parallux-version.txt'
Write-Host '  then check it: build\plugin\tests\Release\test_plugin.exe --look'
