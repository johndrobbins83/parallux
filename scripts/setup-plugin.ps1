<#
    setup-plugin.ps1 - one-time setup to build the VST3.

    Fetches JUCE (and optionally the CLAP extensions) as submodules, then
    configures with the plugin target on. Needs network access; it is the only
    step in this project that does. Safe to re-run: anything already present is
    left alone.

    From the repo root:
        .\scripts\setup-plugin.ps1

    CLAP is optional. If it fails to fetch you still get a VST3, which is what
    loads in FL.
#>
param([switch]$SkipBuild, [switch]$NoClap)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

if (-not (Test-Path (Join-Path $root '.git'))) {
    Write-Host "Initialising the git repository..." -ForegroundColor Cyan
    git init | Out-Null
    git add -A
    git commit -m "Parallux: repo skeleton, chain interface, render tool and null test" | Out-Null
}

# Returns $true if the submodule ended up usable.
function Add-Sub {
    param([string]$Url, [string]$Path)
    if (Test-Path (Join-Path $root "$Path\CMakeLists.txt")) {
        Write-Host "  $Path already present" -ForegroundColor DarkGray
        return $true
    }
    Write-Host "  fetching $Path ..." -ForegroundColor Cyan
    # Native git failures must not abort the script: one optional dependency
    # failing should not cost you the whole setup.
    $old = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
    git submodule add --depth 1 $Url $Path 2>&1 | Out-Host
    git submodule update --init --recursive --depth 1 $Path 2>&1 | Out-Host
    $ErrorActionPreference = $old
    return (Test-Path (Join-Path $root "$Path\CMakeLists.txt"))
}

Write-Host "`nFetching dependencies (this is the slow part)..." -ForegroundColor Cyan
if (-not (Add-Sub 'https://github.com/juce-framework/JUCE.git' 'libs/JUCE')) {
    throw "JUCE could not be fetched. Check your network, then re-run this script."
}

if (-not $NoClap) {
    if (-not (Add-Sub 'https://github.com/free-audio/clap-juce-extensions.git' 'libs/clap-juce-extensions')) {
        Write-Host "  clap-juce-extensions did not fetch. Carrying on without CLAP." -ForegroundColor Yellow
    }
}

# Report what we actually ended up with, rather than what was intended.
$juceCMake = Join-Path $root 'libs\JUCE\CMakeLists.txt'
$ver = (Select-String -Path $juceCMake -Pattern 'project\(JUCE VERSION ([0-9.]+)').Matches[0].Groups[1].Value
Write-Host "`nUsing JUCE $ver" -ForegroundColor Green

Write-Host "`nConfiguring with the plugin target on..." -ForegroundColor Cyan
cmake -B build -DPX_BUILD_PLUGIN=ON
if ($LASTEXITCODE -ne 0) { throw "cmake configure failed" }

if (-not $SkipBuild) {
    Write-Host "`nBuilding. The first build compiles all of JUCE and takes a while.`n" -ForegroundColor Cyan
    cmake --build build --config Release
    if ($LASTEXITCODE -ne 0) { throw "build failed" }
}

Write-Host "`nDone." -ForegroundColor Green
Write-Host "The VST3 is in build\plugin\Parallux_artefacts\Release\VST3."
Write-Host "To install it: cmake -B build -DPX_INSTALL=ON with no host running, then rebuild.`n"
