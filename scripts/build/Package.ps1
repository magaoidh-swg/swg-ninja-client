# Package exe + plugin dll + pdbs into out\package\ and zip: scripts\build\Package.ps1 [-Config Release|Debug] [-Arch x86|x64] [-HelperExe <path>] [-NoBuildHelper]
#                                                               [-OutDir <dir>] [-NoZip]
# -Arch x64 (default) packages build\x64-<config> (out\package-x64, out\SwgClient_recon_x64_<config>.zip) and ships hlslHelper.exe -- the 32-bit
#   HLSL compiler helper the x64 plugin uses with [ClientImprovements] hlslInProcess=0 (by default it compiles in process with D3DCompiler_47.dll).
#   The x64 package also carries SwgClientSetup_r.exe, the x64 options editor / launcher (AMD64, checked), next to the x64 client, and the Vulkan renderer:
#   DXVK's d3d9.dll and its licence as dxvk\d3d9.dll and dxvk\LICENSE.txt, taken from build\x64-<config>\bin\dxvk (the build copies them there from
#   third_party/dxvk) and checked to be the vendored file.  A build without SWG_VULKAN has no bin\dxvk, and its package has no DXVK.
#   The x64 package needs no local x86 tree.  The helper is taken from, in this order: -HelperExe <path> (a prebuilt one), the environment variable
#   SWG_HLSL_HELPER_EXE, build\x64-<config>\bin (the x64 build copies it there when it can), build\x86-<config>\bin, build\x86-release\bin; when none exists
#   Build-HlslHelper.ps1 builds the helper alone (the x86 preset, the one target) unless -NoBuildHelper says to fail instead.  Every file is checked for its
#   machine type (the x64 exe and plugin AMD64, the helper I386) before it is packed.  The x64 package carries PACKAGE-x64.txt (how to run it).
# The package is checked against PackageContents.ps1 before it is zipped: it ships the binaries of this build and, of third-party files, only DXVK's
#   dxvk\d3d9.dll and dxvk\LICENSE.txt (no Vulkan loader, no validation layer, no dev tool, no d3d9.dll outside dxvk\).  -Arch x86 stops with a message:
#   this branch has no 32-bit client.
#   -OutDir <dir> packs into <dir> instead of out\package[-x64]; -NoZip skips the zip.
[CmdletBinding()]
param([ValidateSet('Debug','Release')][string]$Config = 'Release', [ValidateSet('x86','x64')][string]$Arch = 'x64', [string]$HelperExe, [switch]$NoBuildHelper, [string]$OutDir, [switch]$NoZip)
$ErrorActionPreference = 'Stop'
if ($Arch -eq 'x86') { throw "-Arch x86: this branch builds the client and the tests for x64 only.  In the x86 preset only the 32-bit helper program builds: run scripts\build\Build-HlslHelper.ps1.  The 32-bit client is on the branch original." }
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
. (Join-Path $root 'scripts\setup\Enter-DevEnv.ps1') -Arch $Arch | Out-Null
$bin = Join-Path $root "build\$Arch-$($Config.ToLower())\bin"
$out = if ($OutDir) { $OutDir } elseif ($Arch -eq 'x86') { Join-Path $root 'out\package' } else { Join-Path $root 'out\package-x64' }
. (Join-Path $PSScriptRoot 'PackageContents.ps1')

# the machine field of a PE file's header: 0x014C (I386) or 0x8664 (AMD64)
function Get-PeMachine([string]$path) {
    $fs = [System.IO.File]::OpenRead($path)
    try {
        $b = New-Object byte[] 64
        if ($fs.Read($b, 0, 64) -lt 64 -or $b[0] -ne 0x4D -or $b[1] -ne 0x5A) { return 'not-a-pe' }
        $fs.Seek([BitConverter]::ToInt32($b, 60), 'Begin') | Out-Null
        $h = New-Object byte[] 6
        if ($fs.Read($h, 0, 6) -lt 6 -or $h[0] -ne 0x50 -or $h[1] -ne 0x45) { return 'not-a-pe' }
        switch ([BitConverter]::ToUInt16($h, 4)) { 0x014C { 'I386' } 0x8664 { 'AMD64' } default { 'other' } }
    } finally { $fs.Dispose() }
}

function Find-HlslHelper {
    if ($HelperExe) {
        if (-not (Test-Path $HelperExe)) { throw "-HelperExe $HelperExe does not exist" }
        return (Resolve-Path $HelperExe).Path
    }
    $candidates = @()
    if ($env:SWG_HLSL_HELPER_EXE) { $candidates += $env:SWG_HLSL_HELPER_EXE }
    . (Join-Path $PSScriptRoot 'HlslHelperPath.ps1')
    $candidates += Get-HlslHelperCandidates $root $bin $Config
    $found = $candidates | Where-Object { Test-Path $_ } | Select-Object -First 1
    if ($found) { return (Resolve-Path $found).Path }
    if ($NoBuildHelper) { throw "no hlslHelper.exe (looked at: $($candidates -join '; ')); run scripts\build\Build-HlslHelper.ps1, or pass -HelperExe <path>" }
    Write-Host "No hlslHelper.exe yet: building the helper alone (scripts\build\Build-HlslHelper.ps1 -Config $Config)"
    $built = & (Join-Path $PSScriptRoot 'Build-HlslHelper.ps1') -Config $Config | Select-Object -Last 1
    return "$built"
}

$files = @('SwgClient_r.exe','SwgClient_r.pdb','recon_s207_r.dll','recon_s207_r.pdb')
foreach ($f in $files) {
    if (-not (Test-Path (Join-Path $bin $f))) { throw "missing $(Join-Path $bin $f); run Build.ps1 -Config $Config -Arch $Arch" }
}
if ($Arch -eq 'x64') {
    $setupFiles = @('SwgClientSetup_r.exe')
    foreach ($f in $setupFiles) {
        if (-not (Test-Path (Join-Path $bin $f))) { throw "missing $(Join-Path $bin $f); run Build.ps1 -Config $Config -Arch $Arch" }
    }
    $files += $setupFiles
}
$want = if ($Arch -eq 'x64') { 'AMD64' } else { 'I386' }
foreach ($f in @('SwgClient_r.exe','recon_s207_r.dll') + $(if ($Arch -eq 'x64') { @('SwgClientSetup_r.exe') } else { @() })) {
    $m = Get-PeMachine (Join-Path $bin $f)
    if ($m -ne $want) { throw "$(Join-Path $bin $f) is a $m file, expected $want" }
}
$helper = $null
if ($Arch -eq 'x64') {
    $helper = Find-HlslHelper
    $m = Get-PeMachine $helper
    if ($m -ne 'I386') { throw "$helper is a $m file; the helper must be the 32-bit one (it loads the original 32-bit s207_r.dll)" }
}

# the Vulkan renderer (x64): DXVK's d3d9.dll as vendored in third_party/dxvk, when the build copied it into bin\dxvk
$dxvk = $null
if ($Arch -eq 'x64' -and (Test-Path (Join-Path $bin 'dxvk\d3d9.dll'))) {
    $dxvk = Join-Path $bin 'dxvk'
    $vendored = Join-Path $root 'third_party\dxvk\d3d9.dll'
    if ((Get-FileHash (Join-Path $dxvk 'd3d9.dll') -Algorithm SHA256).Hash -ne (Get-FileHash $vendored -Algorithm SHA256).Hash) {
        throw "$(Join-Path $dxvk 'd3d9.dll') is not the vendored $vendored; build again (Build.ps1 -Config $Config -Arch $Arch)"
    }
    $m = Get-PeMachine (Join-Path $dxvk 'd3d9.dll')
    if ($m -ne 'AMD64') { throw "$(Join-Path $dxvk 'd3d9.dll') is a $m file, expected AMD64" }
    if (-not (Test-Path (Join-Path $dxvk 'LICENSE.txt'))) { throw "missing $(Join-Path $dxvk 'LICENSE.txt'); build again (Build.ps1 -Config $Config -Arch $Arch)" }
}

if (Test-Path $out) { Remove-Item -Recurse -Force $out }
New-Item -ItemType Directory -Force $out | Out-Null
foreach ($f in $files) { Copy-Item (Join-Path $bin $f) $out }
if ($dxvk) {
    New-Item -ItemType Directory -Force (Join-Path $out 'dxvk') | Out-Null
    foreach ($f in 'd3d9.dll','LICENSE.txt') { Copy-Item (Join-Path $dxvk $f) (Join-Path $out 'dxvk') }
}
if ($helper) {
    Copy-Item $helper (Join-Path $out 'hlslHelper.exe')
    $readme = @"
SwgClient_r.exe (x64) - the Star Wars Galaxies Pre-CU client built from source

Files:  SwgClient_r.exe + recon_s207_r.dll + SwgClientSetup_r.exe (64-bit), hlslHelper.exe (32-bit), the .pdb files (symbols for crash reports), and
        dxvk\d3d9.dll with dxvk\LICENSE.txt: DXVK 3.2 (https://github.com/doitsujin/dxvk, zlib/libpng licence), the Vulkan renderer, unmodified.
Needs:  an original Pre-CU install (not in this package) and a Core3 server.  Work on a COPY of the install.

Run (the working directory does not matter; --client names the install):
    SwgClient_r.exe --client "<install dir>"
The options editor / launcher SwgClientSetup_r.exe (x64) starts SwgClient_r.exe from its current directory: run it with the install as the current
directory, like the original's LaunchPad does, or keep the x64 client exe in the directory it runs in.
Renderer: Vulkan by default with an automatic fall back to Direct3D 9.  The Vulkan renderer is DXVK, in the folder "dxvk" of this package: keep it beside
SwgClient_r.exe (dxvk\d3d9.dll).  It needs a GPU driver with Vulkan (its vulkan-1.dll):
    SwgClient_r.exe --client "<install dir>" -s ClientImprovements renderer=vulkan           (the default; or renderer=vulkan under [ClientImprovements] in swgemu.cfg)
The log (SwgClient_recon.log) names the renderer at device creation: "Direct3d9 [ClientImprovements] renderer: in use: Vulkan (DXVK, <path>) on <GPU> ..." or "... in use:
Direct3D 9 on <adapter> ...; fell back from Vulkan: <reason>" -- without DXVK or a Vulkan driver the client falls back to Direct3D 9 by itself.  To go back to Direct3D 9: -s
ClientImprovements renderer=d3d9 (or renderer=d3d9 under [ClientImprovements] in swgemu.cfg).  Crash reports carry the same "Renderer:" line.
The game's HLSL vertex programs are compiled in the client's process by Windows' D3DCompiler_47.dll ([ClientImprovements] hlslInProcess=1, the default).
With hlslInProcess=0 they are compiled by hlslHelper.exe (it must stay next to SwgClient_r.exe) and the install's s207_r.dll; a cache for that compiler can be
filled in one go with:
    hlslHelper.exe --prewarm --client "<install dir>"
The compiled programs are kept in %LOCALAPPDATA%\SwgClientReconstructed\ShaderCache, keyed on the compiler that made them.  The log (SwgClient_recon.log) and
crash reports go next to the exe.
"@
    Set-Content -Path (Join-Path $out 'PACKAGE-x64.txt') -Value $readme -Encoding ASCII
}
$problems = @(Get-PackageContentProblems @(Get-ChildItem -File -Recurse $out | ForEach-Object { $_.FullName.Substring((Resolve-Path $out).Path.Length).TrimStart('\') }) $Arch)
if ($problems.Count) { throw "the package contains / lacks files it must not (scripts\build\PackageContents.ps1):`n  $($problems -join "`n  ")" }
$outFull = (Resolve-Path $out).Path
function Write-PackageListing {   # every file with its path in the package (dxvk\d3d9.dll), not the folder dxvk as one row
    Get-ChildItem -File -Recurse $out | Sort-Object FullName | ForEach-Object {
        Write-Host ("  {0,-24} {1,12:N0} bytes  {2}" -f $_.FullName.Substring($outFull.Length).TrimStart('\'), $_.Length, $(if ($_.Extension -in '.exe','.dll') { Get-PeMachine $_.FullName } else { '' }))
    }
}
if ($NoZip) { Write-PackageListing; Write-Host "Packaged: $out"; return }
$zip = if ($Arch -eq 'x86') { Join-Path $root "out\SwgClient_recon_$($Config.ToLower()).zip" } else { Join-Path $root "out\SwgClient_recon_x64_$($Config.ToLower()).zip" }
if (Test-Path $zip) { Remove-Item $zip }
Compress-Archive -Path (Join-Path $out '*') -DestinationPath $zip
Write-PackageListing
Write-Host "Packaged: $out"
Write-Host "Zip: $zip"
