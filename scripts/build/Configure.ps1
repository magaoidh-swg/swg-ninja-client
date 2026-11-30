# Configure the project: scripts\build\Configure.ps1 [-Config Debug|Release] [-Clean] [-ClientDir <dir>] [-NoSccache]
#   -Clean       removes the build directory (build\x86-debug or build\x86-release) first
#   -ClientDir   the directory of your game installation, stored as the CMake cache variable SWG_CLIENT_DIR.  The build does not need
#                it (see the top-level CMakeLists.txt); without the parameter the value already in the build directory is kept, and a
#                new build directory takes the environment variable SWG_CLIENT_DIR.
#   -NoSccache   compiles without the compiler cache (SWG_USE_SCCACHE=OFF); without the switch the cache is used when sccache is installed
[CmdletBinding()]
param([ValidateSet('Debug','Release')][string]$Config = 'Release', [switch]$Clean, [string]$ClientDir, [switch]$NoSccache)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
. (Join-Path $root 'scripts\setup\Enter-DevEnv.ps1') | Out-Null
$preset = "x86-$($Config.ToLower())"
$bd = Join-Path $root "build\$preset"
if ($Clean -and (Test-Path $bd)) { Remove-Item -Recurse -Force $bd }
$defines = @("-DSWG_USE_SCCACHE=$(if ($NoSccache) { 'OFF' } else { 'ON' })")
if ($ClientDir) {
    if (-not (Test-Path -LiteralPath $ClientDir -PathType Container)) { throw "-ClientDir: $ClientDir is not a directory" }
    $defines += "-DSWG_CLIENT_DIR=$((Resolve-Path -LiteralPath $ClientDir).Path -replace '\\', '/')"
}
Push-Location $root
try { cmake --preset $preset @defines; if ($LASTEXITCODE) { throw "configure failed ($LASTEXITCODE)" } } finally { Pop-Location }
