# Dot-source: . .\scripts\setup\Enter-DevEnv.ps1
# Sets up an x86 (Win32) MSVC environment with CMake and Ninja for this session.  The tools come from tools\bin (filled by
# scripts\setup\Install-Toolchain.ps1); without a portable MSVC there, an installed Visual Studio with the x86 C++ tools is used.
$script:Root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$script:Bin  = Join-Path $Root 'tools\bin'
# A git worktree (git worktree add) has no tools\bin of its own: the directory is gitignored and links into it are not allowed.  Without this
# fallback cmake / ctest / ninja never reach PATH there, and Build.ps1 / Test.ps1 fail with "cmake is not recognized" or "cannot find ctest".
# Use the main checkout's tools\bin instead; its root is the parent of the shared git directory (git rev-parse --git-common-dir).
if (-not (Test-Path (Join-Path $Bin 'cmake\bin'))) {
    try {
        $common = git -C $Root rev-parse --path-format=absolute --git-common-dir 2>$null
        if ($LASTEXITCODE -eq 0 -and $common) {
            $mainBin = Join-Path (Split-Path ("$common".Trim() -replace '/', '\') -Parent) 'tools\bin'
            if (Test-Path (Join-Path $mainBin 'cmake\bin')) { $script:Bin = $mainBin }
        }
    } catch { }
}

$env:SWG_ROOT    = $Root

# Runs a batch file (with its arguments) in cmd and copies the environment it leaves into this session.  The two commands go through a
# small .cmd file, so that the quoting of a path with spaces does not depend on how PowerShell passes arguments to cmd.
function script:Import-CmdEnv([string]$batch, [string]$batchArgs = '') {
    $tmp = [IO.Path]::GetTempFileName(); $cmdFile = "$tmp.cmd"
    Set-Content -LiteralPath $cmdFile -Encoding Ascii -Value "@call `"$batch`" $batchArgs >nul`r`n@set > `"$tmp`""
    cmd /c "`"$cmdFile`""
    Get-Content $tmp | ForEach-Object { if ($_ -match '^([^=]+)=(.*)$') { Set-Item -Path "env:$($Matches[1])" -Value $Matches[2] } }
    Remove-Item $tmp, $cmdFile -Force
}

# MSVC: prefer portable install (tools\bin\msvc), else a VS install with x86 tools via vswhere.
$portable = Join-Path $Bin 'msvc\setup_x86.bat'
if (Test-Path $portable) {
    Import-CmdEnv $portable
} else {
    $vsw = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = if (Test-Path $vsw) { & $vsw -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath } else { $null }
    if ($vs) { Import-CmdEnv "$vs\VC\Auxiliary\Build\vcvarsall.bat" 'x86' }
    else { Write-Warning 'No x86 MSVC found. Run scripts\setup\Install-Toolchain.ps1' }
}

$extra = @((Join-Path $Bin 'cmake\bin'), (Join-Path $Bin 'ninja'))
$env:PATH = (($extra | Where-Object { Test-Path $_ }) -join ';') + ';' + $env:PATH
if (-not (Get-Command ctest -ErrorAction SilentlyContinue)) { Write-Warning "cmake / ctest not found under $Bin or on PATH. Run scripts\setup\Install-Toolchain.ps1 in the main checkout." }
# Compiler cache (sccache, optional): the settings (one server on a fixed port, one cache directory, path-stable keys and why) are in
# Sccache-Env.ps1.  The launcher of this checkout is its own tools\bin\sccache\sccache.exe if present, else the main checkout's.
# Build.ps1 starts the server (Start-SccacheServer.ps1).
$env:SWG_BIN = $Bin
. (Join-Path $PSScriptRoot 'Sccache-Env.ps1')
$env:SCCACHE_C_CUSTOM_CACHE_BUSTER = "swg-checkout=$($Root.ToLowerInvariant())"   # path-stable cache keys: see Sccache-Env.ps1
if (Get-SwgSccache $Root $Bin) {
    New-Item -ItemType Directory -Force $env:SCCACHE_DIR | Out-Null
    $env:PATH = (Split-Path (Get-SwgSccache $Root $Bin) -Parent) + ';' + $env:PATH
}
Write-Host "Dev env ready (x86). Tools: $Bin"
