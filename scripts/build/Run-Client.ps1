# Run the client built from this source: scripts\build\Run-Client.ps1 [-Client <dir>] [-Smoke] [-DebugScene] [-NoSplash] [-ClientArgs <more arguments>] [-Config Debug|Release] [-Frames N]
#   -Client <dir>   the directory of your game installation (the one that holds swgemu.cfg and the .tre files); -ClientDir is the same
#                   parameter.  Without it the environment variable SWG_CLIENT_DIR is used.  One of the two is required.
#   The user interface (splash, login, character selection, world) is the default start, no flag needed.  -DebugScene runs the
#   free-camera debug scene (--debug-scene), -NoSplash starts at the login page (--cui-no-splash), -Smoke runs -Frames frames and exits
#   (--smoke), -ClientArgs passes anything else (e.g. '--cui-selftest-server --no-input').
# The exit code is the client's exit code.
[CmdletBinding()]
param([switch]$Smoke, [switch]$DebugScene, [switch]$NoSplash, [string]$ClientArgs = '', [Alias('ClientDir')][string]$Client, [ValidateSet('Debug','Release')][string]$Config = 'Release', [int]$Frames = 120)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
. (Join-Path $root 'scripts\setup\Enter-DevEnv.ps1') | Out-Null
$bin = Join-Path $root "build\x86-$($Config.ToLower())\bin"
$exe = Join-Path $bin 'SwgClient_r.exe'
if (-not (Test-Path $exe)) { throw "$exe not found; run scripts\build\Build.ps1 -Config $Config" }
if (-not $Client) { $Client = $env:SWG_CLIENT_DIR }
if (-not $Client) { throw 'No game installation given. Pass -Client <dir> or set the environment variable SWG_CLIENT_DIR to the directory of your game installation (the one that holds swgemu.cfg).' }
if (-not (Test-Path -LiteralPath (Join-Path $Client 'swgemu.cfg'))) { throw "$Client is not a game installation: it holds no swgemu.cfg. Pass -Client <dir> or set the environment variable SWG_CLIENT_DIR." }
$log = Join-Path $bin 'SwgClient_recon.log'
# an automated run (-Smoke) has a private profile root and, without --log-file, its log in it (removed after a successful run): this script always names the log
$a = @('--client', "`"$Client`"", '--log-file', "`"$log`"")
if ($Smoke) { $a += @('--smoke', "$Frames") }
if ($DebugScene) { $a += '--debug-scene' }
if ($NoSplash) { $a += '--cui-no-splash' }
if ($ClientArgs) { $a += $ClientArgs }
# Launched without the Windows shell (UseShellExecute = false): Start-Process goes through ShellExecute, which can raise modal "Windows cannot find ..."
# dialogs on the desktop.
$psi = New-Object System.Diagnostics.ProcessStartInfo
$psi.FileName = $exe
$psi.Arguments = ($a -join ' ')
$psi.WorkingDirectory = $bin
$psi.UseShellExecute = $false
$p = [System.Diagnostics.Process]::Start($psi)
$p.WaitForExit()
if (Test-Path $log) { Write-Host "--- $log ---"; Get-Content $log }
Write-Host "exit code: $($p.ExitCode)"
exit $p.ExitCode
