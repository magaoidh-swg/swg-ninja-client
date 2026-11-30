# Dot-source: . .\scripts\setup\Enter-DevEnv.ps1 [-Arch x86|x64]
# Sets up the MSVC environment for this session and puts CMake, Ninja and the Python environment of tools\bin on PATH.  -Arch picks the
# target architecture of the compiler: x64 (the default: the client and the tests, presets x64-*) or x86 (presets x86-*, for hlslHelper.exe only).
# The tools come from tools\bin (scripts\setup\Install-Toolchain.ps1 fills it); a Visual Studio installation with the C++ tools and a
# CMake / Ninja on PATH work as well.
param([ValidateSet('x86', 'x64')][string]$Arch = 'x64')
$script:Root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$script:Bin  = Join-Path $Root 'tools\bin'
# A git worktree (git worktree add) has no tools\bin of its own, because the directory is not tracked.  Use the tools\bin of the main
# working tree instead; its root is the parent of the shared git directory (git rev-parse --git-common-dir).
if (-not (Test-Path (Join-Path $Bin 'cmake\bin'))) {
    try {
        $common = git -C $Root rev-parse --path-format=absolute --git-common-dir 2>$null
        if ($LASTEXITCODE -eq 0 -and $common) {
            $mainBin = Join-Path (Split-Path ("$common".Trim() -replace '/', '\') -Parent) 'tools\bin'
            if (Test-Path (Join-Path $mainBin 'cmake\bin')) { $script:Bin = $mainBin }
        }
    } catch { }
}

# Entering the other architecture in the same PowerShell process (Build-HlslHelper.ps1, then Build.ps1) starts again from the PATH this
# process had before its first Enter-DevEnv, so the compiler directories of the two architectures never mix.  (INCLUDE and LIB are
# replaced by the setup batch files anyway.)
if ($null -eq $global:SwgDevEnvBasePath) { $global:SwgDevEnvBasePath = $env:PATH }
elseif ($global:SwgDevEnvArch -and $global:SwgDevEnvArch -ne $Arch) { $env:PATH = $global:SwgDevEnvBasePath }
$global:SwgDevEnvArch = $Arch

$env:SWG_ROOT = $Root

# Runs a batch file (with its arguments) in cmd and copies the environment it leaves into this session.  The two commands go through a
# small .cmd file, so that the quoting of a path with spaces does not depend on how PowerShell passes arguments to cmd.
function script:Import-CmdEnv([string]$batch, [string]$batchArgs = '') {
    $tmp = [IO.Path]::GetTempFileName(); $cmdFile = "$tmp.cmd"
    Set-Content -LiteralPath $cmdFile -Encoding Ascii -Value "@call `"$batch`" $batchArgs >nul`r`n@set > `"$tmp`""
    cmd /c "`"$cmdFile`""
    Get-Content $tmp | ForEach-Object { if ($_ -match '^([^=]+)=(.*)$') { Set-Item -Path "env:$($Matches[1])" -Value $Matches[2] } }
    Remove-Item $tmp, $cmdFile -Force
}

# MSVC: prefer the portable install (tools\bin\msvc: setup_x86.bat / setup_x64.bat), else a Visual Studio install with the x86/x64 tools via vswhere.
$portable = Join-Path $Bin "msvc\setup_$Arch.bat"
if (Test-Path $portable) {
    Import-CmdEnv $portable
} else {
    $vsw = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = if (Test-Path $vsw) { & $vsw -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath } else { $null }
    if ($vs) { Import-CmdEnv "$vs\VC\Auxiliary\Build\vcvarsall.bat" $Arch }
    else { Write-Warning "No $Arch MSVC found. Run scripts\setup\Install-Toolchain.ps1 -AcceptMsvcLicense, or install Visual Studio with the C++ tools." }
}

$extra = @((Join-Path $Bin 'cmake\bin'), (Join-Path $Bin 'ninja'), (Join-Path $Bin 'venv\Scripts'))
$env:PATH = (($extra | Where-Object { Test-Path $_ }) -join ';') + ';' + $env:PATH
if (-not (Get-Command ctest -ErrorAction SilentlyContinue)) { Write-Warning "cmake / ctest not found under $Bin or on PATH. Run scripts\setup\Install-Toolchain.ps1, or install CMake and Ninja." }
# Compiler cache (sccache, optional): the settings live in Sccache-Env.ps1.  The launcher is tools\bin\sccache\sccache.exe of this checkout
# if present, else the one under $Bin.  Build.ps1 starts the server (Start-SccacheServer.ps1).  The x86 and x64 compilers are different
# executables, so their cache entries never mix.
$env:SWG_BIN = $Bin
. (Join-Path $PSScriptRoot 'Sccache-Env.ps1')
$env:SCCACHE_C_CUSTOM_CACHE_BUSTER = "swg-checkout=$($Root.ToLowerInvariant())"   # path-stable cache keys: see Sccache-Env.ps1
if (Get-SwgSccache $Root $Bin) {
    New-Item -ItemType Directory -Force $env:SCCACHE_DIR | Out-Null
    $env:PATH = (Split-Path (Get-SwgSccache $Root $Bin) -Parent) + ';' + $env:PATH
}
Write-Host "Dev env ready ($Arch)."
