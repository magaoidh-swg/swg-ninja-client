# Build: scripts\build\Build.ps1 [-Config Debug|Release] [-Arch x86|x64] [-Clean] [-KeepGoing] [-ClientDir <dir>] [-WithTests]
#   -Arch x64 (default) builds the client, the plugin and the setup program (preset x64-<config>, build\x64-<config>).  -Arch x86 stops with
#             a message: in the x86 preset only the target hlslHelper builds, and scripts\build\Build-HlslHelper.ps1 builds it.
#   -WithTests  builds the tests and the developer tool terrain_heightmap too; scripts\build\Test.ps1 needs them.
#   -Clean, -ClientDir <dir>, -WithTests, -NoTests   as for scripts\build\Configure.ps1, which this script runs first.
#   -KeepGoing  ninja -k 0: build everything that can be built, report every failing step, and do not fail the script on a build error (it prints
#               "BUILD FINISHED WITH ERRORS (exit code N)" instead).
# The x64 client compiles its HLSL vertex programs with the system's D3DCompiler_47.dll ([ClientImprovements] hlslInProcess=1, the default).  Only with
# hlslInProcess=0 does it need the 32-bit hlslHelper.exe: run scripts\build\Build-HlslHelper.ps1 once, before or after the x64 build.
[CmdletBinding()]
param([ValidateSet('Debug','Release')][string]$Config = 'Release', [ValidateSet('x86','x64')][string]$Arch = 'x64', [switch]$Clean, [switch]$KeepGoing,
      [string]$ClientDir, [switch]$WithTests, [switch]$NoTests)
$ErrorActionPreference = 'Stop'
if ($Arch -eq 'x86') { throw "-Arch x86: this branch builds the client and the tests for x64 only.  In the x86 preset only the 32-bit helper program builds: run scripts\build\Build-HlslHelper.ps1.  The 32-bit client is on the branch original." }
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
. (Join-Path $root 'scripts\setup\Enter-DevEnv.ps1') -Arch $Arch | Out-Null
# The sccache server (no-op when sccache is not installed or the server is already up).  A failure here only warns: an sccache client that
# finds no server starts one itself with the same settings (Sccache-Env.ps1).
try { & (Join-Path $root 'scripts\setup\Start-SccacheServer.ps1') -Root $root -Quiet } catch { Write-Warning "$_" }
$preset = "$Arch-$($Config.ToLower())"
& (Join-Path $PSScriptRoot 'Configure.ps1') -Config $Config -Arch $Arch -Clean:$Clean -ClientDir $ClientDir -WithTests:$WithTests -NoTests:$NoTests
Push-Location $root
try {
    if ($KeepGoing) {
        cmake --build --preset $preset -- -k 0
        if ($LASTEXITCODE) { Write-Host "BUILD FINISHED WITH ERRORS (exit code $LASTEXITCODE)"; return }
    } else {
        cmake --build --preset $preset; if ($LASTEXITCODE) { throw "build failed ($LASTEXITCODE)" }
    }
} finally { Pop-Location }
Write-Host "Built: $root\build\$preset\bin\SwgClient_r.exe"
