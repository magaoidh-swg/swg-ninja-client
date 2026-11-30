# Run the tests (ctest): scripts\build\Test.ps1 [-Config Debug|Release] [-Arch x86|x64] [-Name <regex>] [-Exclude <regex>] [-Fast] [-Range <start,end>] [-Jobs N]
#   -Arch x64 (default) tests build\x64-<config> (the tests are x64 only).  Build first: scripts\build\Build.ps1 -WithTests, with the same -Config and -Arch.
#   (no switch)        the full suite
#   -Name <regex>      only the tests whose name matches <regex> (ctest -R), e.g. -Name '^math_|^collision_'
#   -Exclude <regex>   not the tests whose name matches <regex> (ctest -E)
#   -Fast              every test NOT labelled "slow" (ctest -LE slow)
#   -Range <start,end> only the tests with these 1-based numbers of the full suite (ctest -I start,end), e.g. -Range '1,300' then -Range '301,'.
#                      `ctest --test-dir <build> -N` lists the numbers.
#   -Jobs N            how many tests run at the same time (default 3)
# The switches combine.  The exit code is ctest's.
# The ctest output goes through Write-Host (the information stream), so `Test.ps1 ... *> file` captures it.
[CmdletBinding()]
param([ValidateSet('Debug','Release')][string]$Config = 'Release', [ValidateSet('x86','x64')][string]$Arch = 'x64', [string]$Name, [string]$Exclude, [switch]$Fast,
      [ValidatePattern('^\d+,\d*$')][string]$Range, [ValidateRange(1, 16)][int]$Jobs = 3)
$ErrorActionPreference = 'Stop'
if ($Arch -eq 'x86') { throw "-Arch x86: this branch builds the client and the tests for x64 only.  In the x86 preset only the 32-bit helper program builds: run scripts\build\Build-HlslHelper.ps1.  The 32-bit client is on the branch original." }
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
. (Join-Path $root 'scripts\setup\Enter-DevEnv.ps1') -Arch $Arch | Out-Null
$bd = Join-Path $root "build\$Arch-$($Config.ToLower())"
if (-not (Test-Path $bd)) { throw "$bd missing; run scripts\build\Build.ps1 -Config $Config -Arch $Arch -WithTests" }
$cache = Join-Path $bd 'CMakeCache.txt'
if ((Test-Path $cache) -and -not (Select-String -LiteralPath $cache -Pattern '^SWG_BUILD_TESTS:\w+=(ON|TRUE|YES|1)$' -Quiet)) {
    throw "$bd was built without the tests; run scripts\build\Build.ps1 -Config $Config -Arch $Arch -WithTests"
}
# ctest is called in-process (never through Start-Process / cmd start / Invoke-Item, which raise the "Windows cannot find 'ctest'" dialog)
$ctest = Get-Command ctest -ErrorAction SilentlyContinue
if (-not $ctest) { throw "ctest is not on PATH: run scripts\setup\Install-Toolchain.ps1, or install CMake" }

$a = @('--test-dir', $bd, '--output-on-failure', '-j', $Jobs)
if ($Fast) { $a += @('-LE', 'slow') }
if ($Name) { $a += @('-R', $Name) }
if ($Exclude) { $a += @('-E', $Exclude) }
if ($Range) { $a += @('-I', $Range) }
& $ctest.Source @a | ForEach-Object { Write-Host $_ }
exit $LASTEXITCODE
