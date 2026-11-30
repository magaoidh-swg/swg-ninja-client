# Prints the version of every build tool; exits non-zero if a required one is missing: scripts\setup\Test-Environment.ps1 [-Arch x86|x64]
[CmdletBinding()]
param([ValidateSet('x86', 'x64')][string]$Arch = 'x64')
. (Join-Path $PSScriptRoot 'Enter-DevEnv.ps1') -Arch $Arch
$script:fail = 0
function Check($name, [scriptblock]$sb, [bool]$required = $true) {
    try {
        $v = (& $sb 2>&1 | Select-Object -First 1 | Out-String).Trim()
        if (-not $v) { throw 'no output' }
        Write-Host ("OK    {0,-10} {1}" -f $name, $v)
    } catch {
        if ($required) { $script:fail++; Write-Host ("FAIL  {0,-10} {1}" -f $name, $_) -ForegroundColor Red }
        else { Write-Host ("MISS  {0,-10} (optional)" -f $name) -ForegroundColor Yellow }
    }
}
Check "cl($Arch)" { $o = cmd /c 'cl 2>&1'; if (($o -join ' ') -notmatch "for $Arch") { throw "cl is not the $Arch compiler" }; ($o | Select-Object -First 1) }
Check 'link'     { $o = cmd /c 'link 2>&1'; if (($o -join ' ') -notmatch 'Microsoft') { throw 'link is not the MSVC linker' }; ($o | Select-Object -First 1) }
Check 'cmake'    { cmake --version | Select-Object -First 1 }
Check 'ninja'    { 'ninja ' + (ninja --version) }
Check 'git'      { git --version } $false
Check 'python'   { python --version } $false
Check 'sccache'  { $s = Get-SwgSccache $Root $Bin; if (-not $s) { throw 'missing' }; & $s --version } $false
if ($script:fail) { Write-Host "$($script:fail) required tool(s) missing" -ForegroundColor Red; exit 1 } else { Write-Host 'All required tools present.'; exit 0 }
