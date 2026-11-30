# Prints the version of every tool of the build; exits non-zero if a required one is missing: scripts\setup\Test-Environment.ps1
. (Join-Path $PSScriptRoot 'Enter-DevEnv.ps1')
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
Check 'cl(x86)'  { $o = cmd /c 'cl 2>&1'; if (($o -join ' ') -notmatch 'x86') { throw 'cl is not x86' }; ($o | Select-Object -First 1) }
Check 'link'     { $o = cmd /c 'link 2>&1'; if (($o -join ' ') -notmatch 'Microsoft') { throw 'link is not the MSVC linker' }; ($o | Select-Object -First 1) }
Check 'cmake'    { cmake --version | Select-Object -First 1 }
Check 'ninja'    { 'ninja ' + (ninja --version) }
Check 'git'      { git --version } $false
Check 'sccache'  { $e = Get-SwgSccache $Root $Bin; if (-not $e) { throw 'missing' }; & $e --version } $false
if ($script:fail) { Write-Host "$($script:fail) required tool(s) missing" -ForegroundColor Red; exit 1 } else { Write-Host 'All required tools present.'; exit 0 }
