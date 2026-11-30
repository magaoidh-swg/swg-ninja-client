# Build the 32-bit HLSL compiler helper (hlslHelper.exe) alone: scripts\build\Build-HlslHelper.ps1 [-Config Debug|Release]
# With [ClientImprovements] hlslInProcess=0 (or when no 64-bit compiler dll loads) the x64 client compiles the game's "//hlsl" vertex programs through
# hlslHelper.exe, a 32-bit process that runs the D3DXCompileShader of the game installation's s207_r.dll; only the x86 preset can build it.  This script is for a checkout with no x86 tree: it configures the x86
# preset and builds the one target (hlslHelper and what it needs -- not the client, not the tests), then prints the path of the exe.  The x64
# build and Package.ps1 -Arch x64 find it there (build\x86-<config>\bin\hlslHelper.exe); a helper built earlier or elsewhere can be named with
# the environment variable SWG_HLSL_HELPER_EXE instead.
# The output path is the last line written to the output stream.
[CmdletBinding()]
param([ValidateSet('Debug','Release')][string]$Config = 'Release')
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
. (Join-Path $root 'scripts\setup\Enter-DevEnv.ps1') -Arch x86 | Out-Null
try { & (Join-Path $root 'scripts\setup\Start-SccacheServer.ps1') -Root $root -Quiet } catch { Write-Warning "$_" }
$preset = "x86-$($Config.ToLower())"
$exe = Join-Path $root "build\$preset\bin\hlslHelper.exe"
& (Join-Path $PSScriptRoot 'Configure.ps1') -Config $Config -Arch x86
Push-Location $root
try {
    cmake --build --preset $preset --target hlslHelper
    if ($LASTEXITCODE) { throw "building hlslHelper failed ($LASTEXITCODE)" }
} finally { Pop-Location }
if (-not (Test-Path $exe)) { throw "hlslHelper.exe was not produced at $exe" }
Write-Host "Built: $exe"
$exe
