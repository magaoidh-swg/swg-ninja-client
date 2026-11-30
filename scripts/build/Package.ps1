# Package exe + plugin dll + pdbs into out\package\ and zip: scripts\build\Package.ps1 [-Config Release|Debug]
[CmdletBinding()]
param([ValidateSet('Debug','Release')][string]$Config = 'Release')
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
. (Join-Path $root 'scripts\setup\Enter-DevEnv.ps1') | Out-Null
$bin = Join-Path $root "build\x86-$($Config.ToLower())\bin"
$out = Join-Path $root 'out\package'
if (Test-Path $out) { Remove-Item -Recurse -Force $out }
New-Item -ItemType Directory -Force $out | Out-Null
foreach ($f in 'SwgClient_r.exe','SwgClient_r.pdb','recon_s207_r.dll','recon_s207_r.pdb') {
    $src = Join-Path $bin $f
    if (-not (Test-Path $src)) { throw "missing $src; run Build.ps1 -Config $Config" }
    Copy-Item $src $out
}
$zip = Join-Path $root "out\SwgClient_recon_$($Config.ToLower()).zip"
if (Test-Path $zip) { Remove-Item $zip }
Compress-Archive -Path (Join-Path $out '*') -DestinationPath $zip
Write-Host "Packaged: $out"
Write-Host "Zip: $zip"
