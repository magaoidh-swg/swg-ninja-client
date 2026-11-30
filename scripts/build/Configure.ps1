# Configure the project: scripts\build\Configure.ps1 [-Config Debug|Release] [-Arch x86|x64] [-Clean] [-ClientDir <dir>] [-WithTests]
#   -Arch x64 (default) uses preset x64-<config> / build\x64-<config>; -Arch x86 (x86-<config>) is for the target hlslHelper only.
#   -Clean            deletes the build directory first.
#   -ClientDir <dir>  the game installation (the directory that holds swgemu.cfg); stored in the build directory as SWG_CLIENT_DIR.  Without the
#                     switch CMake uses the environment variable SWG_CLIENT_DIR when it is set.  The build works without an installation:
#                     cmake/SwgInstall.cmake says what an installation adds.
#   -WithTests        configures the tests and the developer tool terrain_heightmap too (-DSWG_BUILD_TESTS=ON).  Without it only the programs a
#                     player needs are configured (-DSWG_BUILD_TESTS=OFF); every configure sets the value, so a later one without the switch turns
#                     the tests off again.
#   -NoTests          the default; accepted so that older command lines keep working.
[CmdletBinding()]
param([ValidateSet('Debug','Release')][string]$Config = 'Release', [ValidateSet('x86','x64')][string]$Arch = 'x64', [switch]$Clean, [string]$ClientDir,
      [switch]$WithTests, [switch]$NoTests)
$ErrorActionPreference = 'Stop'
if ($WithTests -and $NoTests) { throw "-WithTests and -NoTests contradict each other; give one of them" }
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
. (Join-Path $root 'scripts\setup\Enter-DevEnv.ps1') -Arch $Arch | Out-Null
$preset = "$Arch-$($Config.ToLower())"
$bd = Join-Path $root "build\$preset"
if ($Clean -and (Test-Path $bd)) { Remove-Item -Recurse -Force $bd }
$a = @('--preset', $preset)
if ($ClientDir) {
    if (-not (Test-Path -LiteralPath (Join-Path $ClientDir 'swgemu.cfg'))) { throw "-ClientDir '$ClientDir' is not a game installation: there is no swgemu.cfg in it" }
    $a += "-DSWG_CLIENT_DIR:PATH=$((Resolve-Path -LiteralPath $ClientDir).Path -replace '\\', '/')"
}
$a += $(if ($WithTests) { '-DSWG_BUILD_TESTS=ON' } else { '-DSWG_BUILD_TESTS=OFF' })
Push-Location $root
try { cmake @a; if ($LASTEXITCODE) { throw "configure failed ($LASTEXITCODE)" } } finally { Pop-Location }
