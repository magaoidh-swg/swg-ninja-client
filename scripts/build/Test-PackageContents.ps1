# Test-PackageContents.ps1 -- the command line of PackageContents.ps1 (the policy of what a package may contain).
#   -SelfTest                         the policy against synthetic file lists (bad names must be refused, the exact set must pass)
#   -Dir <package dir> -Arch x64      a real package directory (exit code 1 on a problem)
[CmdletBinding()]
param([string]$Dir, [ValidateSet('x86','x64')][string]$Arch = 'x64', [switch]$SelfTest)
. (Join-Path $PSScriptRoot 'PackageContents.ps1')
$ErrorActionPreference = 'Stop'
if ($SelfTest) {
    $bad = 0
    function Expect([bool]$cond, [string]$what) { if (-not $cond) { Write-Host "FAIL: $what"; $script:bad++ } }
    foreach ($a in 'x86','x64') {
        $good = $script:PackageAllowed[$a]
        Expect ((Get-PackageContentProblems $good $a).Count -eq 0) "the exact $a file set passes"
        Expect ((Get-PackageContentProblems ($good[0..($good.Count - 2)]) $a).Count -eq 1) "a missing file is one problem ($a)"
    }
    $withDxvk = $script:PackageAllowed['x64'] + $script:PackageOptional['x64']
    Expect ((Get-PackageContentProblems $withDxvk 'x64').Count -eq 0) 'the x64 file set with DXVK passes'
    Expect ((Get-PackageContentProblems ($script:PackageAllowed['x64'] + 'dxvk\d3d9.dll') 'x64').Count -eq 1) 'DXVK without its licence is one problem'
    foreach ($extra in 'd3d9.dll','dxvk\dxgi.dll','dxvk\d3d11.dll','other\d3d9.dll') {
        $p = @(Get-PackageContentProblems ($withDxvk + $extra) 'x64')
        Expect ($p.Count -eq 1 -and $p[0].StartsWith($extra)) "'$extra' is refused in the x64 package: $p"
    }
    Expect ((Get-PackageContentProblems ($script:PackageAllowed['x86'] + $script:PackageOptional['x64']) 'x86').Count -eq 2) 'DXVK is refused in the x86 package'
    $x64 = $script:PackageAllowed['x64']
    foreach ($extra in 'VkLayer_khronos_validation.dll','VkLayer_khronos_validation.json','vulkan-1.dll','SPIRV-Tools-shared.dll','spirv-val.exe','spirv-as.exe',
                       'glslangValidator.exe','shaderc_shared.dll','dxcompiler.dll','d3dcompiler_47.dll','d3dx9_43.dll','vulkaninfo.exe','vkconfig.exe','layers\VkLayer_x.json',
                       'recon_s207_r.lib','notes.txt','VkLayer_api_dump.dll','dxgi.dll') {
        $p = @(Get-PackageContentProblems ($x64 + $extra) 'x64')
        Expect ($p.Count -eq 1 -and $p[0].StartsWith($extra)) "'$extra' is refused in the x64 package: $p"
        $p = @(Get-PackageContentProblems ($script:PackageAllowed['x86'] + $extra) 'x86')
        Expect ($p.Count -eq 1) "'$extra' is refused in the x86 package: $p"
    }
    Expect ((Get-PackageContentProblems ($x64 | ForEach-Object { $_.ToUpper() }) 'x64').Count -eq 0) 'names compare case-insensitively'
    if ($bad) { Write-Host "$bad failures"; exit 1 }
    Write-Host 'PASS (package policy self test)'
    exit 0
}
if ($Dir) {
    $names = @(Get-ChildItem -Recurse -File -Path $Dir | ForEach-Object { $_.FullName.Substring((Resolve-Path $Dir).Path.Length).TrimStart('\') })
    $p = @(Get-PackageContentProblems $names $Arch)
    $names | ForEach-Object { Write-Host "  $_" }
    if ($p.Count) { $p | ForEach-Object { Write-Host "PROBLEM: $_" }; exit 1 }
    Write-Host "PASS ($($names.Count) files, all allowed)"
    exit 0
}
