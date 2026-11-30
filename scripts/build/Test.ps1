# Run the tests with ctest: scripts\build\Test.ps1 [-Config Debug|Release] [-Include <regex>] [-Exclude <regex>] [-Jobs N]
#   (no switch)       every test of the build directory build\x86-debug or build\x86-release (build it first with Build.ps1)
#   -Include <regex>  only the tests whose name matches, as ctest -R (e.g. -Include '^math_|^w17_01_')
#   -Exclude <regex>  not the tests whose name matches, as ctest -E; combines with -Include
#   -Jobs N           the number of tests that run at the same time (default 3)
# The exit code is the one of ctest.  The ctest output goes through Write-Host (the information stream), so `Test.ps1 ... *> file` captures it.
[CmdletBinding()]
param([ValidateSet('Debug','Release')][string]$Config = 'Release', [string]$Include, [string]$Exclude, [ValidateRange(1, 64)][int]$Jobs = 3)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
. (Join-Path $root 'scripts\setup\Enter-DevEnv.ps1') | Out-Null
$bd = Join-Path $root "build\x86-$($Config.ToLower())"
if (-not (Test-Path $bd)) { throw "$bd missing; run scripts\build\Build.ps1 -Config $Config" }
# ctest is called in-process (never through Start-Process / cmd start / Invoke-Item, which raise the "Windows cannot find 'ctest'" dialog)
$ctest = Get-Command ctest -ErrorAction SilentlyContinue
if (-not $ctest) { throw "ctest is not on PATH: scripts\setup\Enter-DevEnv.ps1 found no tools\bin\cmake (run scripts\setup\Install-Toolchain.ps1 in the main checkout)" }
$a = @('--test-dir', $bd, '--output-on-failure', '-j', $Jobs)
if ($Include) { $a += @('-R', $Include) }
if ($Exclude) { $a += @('-E', $Exclude) }
& $ctest.Source @a | ForEach-Object { Write-Host $_ }
exit $LASTEXITCODE
