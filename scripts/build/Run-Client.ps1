# Run the client built from this source tree: scripts\build\Run-Client.ps1 -Client <dir> [-Config Debug|Release] [-Arch x86|x64] [-Smoke] [-Frames N] [-DebugScene]
#                                                                           [-NoSplash] [-ClientArgs <more arguments>] [-Prewarm]
#   -Client <dir>   the game installation (the directory that holds swgemu.cfg).  Without the switch the environment variable SWG_CLIENT_DIR names it.
#                   One of the two is required.  The client reads the installation's archives and configuration and writes its profiles and
#                   options there, so use a copy of your installation.
# The user interface (splash, login, character selection, world) is the default start, no flag needed.  -DebugScene runs the free-camera debug scene
# (--debug-scene), -NoSplash starts at the login page (--cui-no-splash), -Smoke runs -Frames frames (default 120) and exits (--smoke), -ClientArgs passes
# anything else (e.g. '--cui-selftest-server --no-input').  The exit code is the client's exit code; the log is build\<arch>-<config>\bin\SwgClient_recon.log.
# -Arch x64 (default) runs build\x64-<config>\bin\SwgClient_r.exe.  The x64 plugin compiles the installation's HLSL vertex programs with the system's
#   D3DCompiler_47.dll ([ClientImprovements] hlslInProcess=1, the default).  With hlslInProcess=0 it uses the 32-bit hlslHelper.exe instead: the x64 build
#   copies the x86 tree's helper beside the exe; when it is not there, this script names the x86 tree's one (SWG_HLSL_HELPER_EXE).
#   -Prewarm first runs `hlslHelper.exe --prewarm --client <dir>`: the shader cache then holds every HLSL program, and the client needs the helper only for
#   a program / vertex format pair the prewarm did not cover.
[CmdletBinding()]
param([switch]$Smoke, [switch]$DebugScene, [switch]$NoSplash, [string]$ClientArgs = '', [string]$Client, [ValidateSet('Debug','Release')][string]$Config = 'Release',
      [int]$Frames = 120, [ValidateSet('x86','x64')][string]$Arch = 'x64', [switch]$Prewarm)
$ErrorActionPreference = 'Stop'
if ($Arch -eq 'x86') { throw "-Arch x86: this branch builds the client and the tests for x64 only.  In the x86 preset only the 32-bit helper program builds: run scripts\build\Build-HlslHelper.ps1.  The 32-bit client is on the branch original." }
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
. (Join-Path $root 'scripts\setup\Enter-DevEnv.ps1') -Arch $Arch | Out-Null
$bin = Join-Path $root "build\$Arch-$($Config.ToLower())\bin"
$exe = Join-Path $bin 'SwgClient_r.exe'
if (-not (Test-Path $exe)) { throw "$exe not found; run scripts\build\Build.ps1 -Config $Config -Arch $Arch" }
if (-not $Client) { $Client = $env:SWG_CLIENT_DIR }
if (-not $Client) { throw "No game installation named: pass -Client <dir> (the directory that holds swgemu.cfg) or set the environment variable SWG_CLIENT_DIR" }
if (-not (Test-Path -LiteralPath (Join-Path $Client 'swgemu.cfg'))) { throw "'$Client' is not a game installation: there is no swgemu.cfg in it (-Client <dir> or the environment variable SWG_CLIENT_DIR)" }
$Client = (Resolve-Path -LiteralPath $Client).Path
$log = Join-Path $bin 'SwgClient_recon.log'

# the HLSL helper (32-bit, built by the x86 tree): beside the x64 exe, else the x86 tree's
$helper = $null
if ($Arch -eq 'x64') {
    . (Join-Path $PSScriptRoot 'HlslHelperPath.ps1')
    $candidates = Get-HlslHelperCandidates $root $bin $Config
    $helper = $candidates | Where-Object { Test-Path $_ } | Select-Object -First 1
    if (-not $helper) { Write-Warning "no hlslHelper.exe (scripts\build\Build-HlslHelper.ps1 builds it alone, no full x86 build needed): with [ClientImprovements] hlslInProcess=0 the x64 client compiles no HLSL program its shader cache does not hold" }
    elseif ($helper -ne $candidates[0] -and -not $env:SWG_HLSL_HELPER_EXE) { $env:SWG_HLSL_HELPER_EXE = $helper }
} elseif ($Prewarm) {
    $helper = Join-Path $bin 'hlslHelper.exe'
}

# Launched without the Windows shell (UseShellExecute = false): Start-Process goes through ShellExecute, which can raise modal "Windows cannot find ..."
# dialogs on the user's desktop.
function Invoke-Program([string]$file, [string[]]$arguments, [string]$directory) {
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $file
    $psi.Arguments = ($arguments -join ' ')
    $psi.WorkingDirectory = $directory
    $psi.UseShellExecute = $false
    $p = [System.Diagnostics.Process]::Start($psi)
    $p.WaitForExit()
    return $p.ExitCode
}

if ($Prewarm) {
    if (-not $helper -or -not (Test-Path $helper)) { throw "-Prewarm needs hlslHelper.exe (scripts\build\Build-HlslHelper.ps1 builds it alone)" }
    $rc = Invoke-Program $helper @('--prewarm', '--client', "`"$Client`"") $bin
    Write-Host "hlslHelper --prewarm: exit code $rc"
    if ($rc -ne 0) { exit $rc }
}

# an automated run (-Smoke) has a private profile root and, without --log-file, its log in it (removed after a successful run): the log of this script is where it always was
$a = @('--client', "`"$Client`"", '--log-file', "`"$log`"")
if ($Smoke) { $a += @('--smoke', "$Frames") }
if ($DebugScene) { $a += '--debug-scene' }
if ($NoSplash) { $a += '--cui-no-splash' }
if ($ClientArgs) { $a += $ClientArgs }
$code = Invoke-Program $exe $a $bin
if (Test-Path $log) { Write-Host "--- $log ---"; Get-Content $log }
Write-Host "exit code: $code"
exit $code
