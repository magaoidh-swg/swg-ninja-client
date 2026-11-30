# Idempotent, no-admin toolchain install into tools\bin: scripts\setup\Install-Toolchain.ps1 [-NoSccache]
#   CMake, Ninja, sccache (optional compiler cache; -NoSccache leaves it out) and a portable MSVC (x86/x64 compilers + Windows SDK).
#   Every download is checked against a SHA-256 written in this file.  The portable MSVC step needs Python 3 on PATH; it is skipped
#   when tools\bin\msvc\setup_x86.bat exists.  An installed Visual Studio with the x86 C++ tools works as well (see Enter-DevEnv.ps1).
# Afterwards: scripts\setup\Test-Environment.ps1, then scripts\build\Build.ps1.
[CmdletBinding()]
param([switch]$NoSccache)
$ErrorActionPreference = 'Stop'; $ProgressPreference = 'SilentlyContinue'
$Root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$Bin = Join-Path $Root 'tools\bin'; $Dl = Join-Path $Bin '_dl'
New-Item -ItemType Directory -Force $Bin, $Dl | Out-Null

function Get-Verified($url, $out, $sha256) {
    if (-not (Test-Path $out)) { Invoke-WebRequest $url -OutFile $out }
    $h = (Get-FileHash $out -Algorithm SHA256).Hash
    if ($sha256 -and $h -ne $sha256.ToUpper()) { Remove-Item $out; throw "SHA-256 mismatch for $out ($h)" }
    Write-Host "$(Split-Path $out -Leaf) sha256=$h"
}
function Expand-Flat($zip, $dest, $tmpName) {
    $tmp = Join-Path $Dl $tmpName; Remove-Item $tmp -Recurse -Force -ErrorAction SilentlyContinue
    Expand-Archive $zip $tmp -Force
    $inner = Get-ChildItem $tmp
    if ($inner.Count -eq 1 -and $inner[0].PSIsContainer) { Move-Item $inner[0].FullName $dest } else { Move-Item $tmp $dest }
}

# CMake 4.4.4
if (-not (Test-Path "$Bin\cmake\bin\cmake.exe")) {
    $z = "$Bin\cmake-4.4.4-windows-x86_64.zip"
    Get-Verified 'https://github.com/Kitware/CMake/releases/download/v4.4.4/cmake-4.4.4-windows-x86_64.zip' $z 'bace36e94b31c68ab6fa295f26dfa11219e0701cf7c94b0284a7d1cb13dac536'
    Expand-Flat $z "$Bin\cmake" 'cm'
}
# Ninja 1.13.2
if (-not (Test-Path "$Bin\ninja\ninja.exe")) {
    $z = "$Bin\ninja-win-1.13.2.zip"
    Get-Verified 'https://github.com/ninja-build/ninja/releases/download/v1.13.2/ninja-win.zip' $z '07fc8261b42b20e71d1720b39068c2e14ffcee6396b76fb7a795fb460b78dc65'
    New-Item -ItemType Directory -Force "$Bin\ninja" | Out-Null; Expand-Archive $z "$Bin\ninja" -Force
}
# sccache 0.18.0 (compiler cache; CMakeLists.txt enables it automatically when tools\bin\sccache\sccache.exe exists)
if (-not $NoSccache -and -not (Test-Path "$Bin\sccache\sccache.exe")) {
    $z = "$Bin\sccache-v0.18.0-x86_64-pc-windows-msvc.zip"
    Get-Verified 'https://github.com/mozilla/sccache/releases/download/v0.18.0/sccache-v0.18.0-x86_64-pc-windows-msvc.zip' $z '8965c74d5e8a225244f741e18ad2f3f504f48228dc1bac948fc22761a348363d'
    Expand-Flat $z "$Bin\sccache" 'scc'
}
# MSVC x86/x64 + Windows SDK, portable (no admin needed). Uses mmozeiko's portable-msvc.py, which downloads
# Microsoft's own VS channel-manifest packages and verifies their SHA-256.
if (-not (Test-Path "$Bin\msvc\setup_x86.bat")) {
    if (-not (Get-Command python -ErrorAction SilentlyContinue)) { throw 'Python 3 is not on PATH; the download of the portable MSVC needs it. Install Python 3 and run this script again, or install Visual Studio with the x86 C++ tools (Enter-DevEnv.ps1 finds it).' }
    $py = Join-Path $Dl 'portable-msvc.py'
    Get-Verified 'https://gist.githubusercontent.com/mmozeiko/7f3162ec2988e81e56d5c4e22cde9977/raw/portable-msvc.py' $py '1791CCCCA594FF083CE8D3E0A139E6156D2C312E24332A909E608010F0230A51'
    $work = Join-Path $Bin 'msvcwork'; New-Item -ItemType Directory -Force $work | Out-Null
    Push-Location $work; try { python -I $py --accept-license --target x86,x64 --host x64 } finally { Pop-Location }
    Move-Item "$work\msvc" "$Bin\msvc"; Move-Item "$work\downloads" "$Dl\msvc-downloads" -Force
    Remove-Item $work -Recurse -Force
}
Write-Host 'Toolchain install complete. Run scripts\setup\Test-Environment.ps1'
