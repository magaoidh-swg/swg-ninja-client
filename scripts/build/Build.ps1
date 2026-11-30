# Build: scripts\build\Build.ps1 [-Config Debug|Release] [-Clean] [-ClientDir <dir>] [-NoSccache]
#   Configures (Configure.ps1, which explains -Clean, -ClientDir and -NoSccache) and builds every target of the preset x86-debug or
#   x86-release into build\<preset>.
[CmdletBinding()]
param([ValidateSet('Debug','Release')][string]$Config = 'Release', [switch]$Clean, [string]$ClientDir, [switch]$NoSccache)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
. (Join-Path $root 'scripts\setup\Enter-DevEnv.ps1') | Out-Null
# The sccache server (no-op when sccache is not installed or the server is already up).  A failure here only warns: an sccache client
# that finds no server starts one itself with the same settings (Sccache-Env.ps1).
if (-not $NoSccache) { try { & (Join-Path $root 'scripts\setup\Start-SccacheServer.ps1') -Root $root -Quiet } catch { Write-Warning "$_" } }
$preset = "x86-$($Config.ToLower())"
& (Join-Path $PSScriptRoot 'Configure.ps1') -Config $Config -Clean:$Clean -ClientDir $ClientDir -NoSccache:$NoSccache
Push-Location $root
try { cmake --build --preset $preset; if ($LASTEXITCODE) { throw "build failed ($LASTEXITCODE)" } } finally { Pop-Location }
Write-Host "Built: $root\build\$preset\bin\SwgClient_r.exe"
