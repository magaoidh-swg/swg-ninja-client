# Where the build trees put the 32-bit HLSL compiler helper (hlslHelper.exe): dot-sourced by Run-Client.ps1 and Package.ps1.
# Order: beside the exe of the tree that runs / is packed (the x64 build copies the helper there when it can), the x86 tree of the same configuration,
# the x86 Release tree.  The callers add their own first choices (Package.ps1: -HelperExe, SWG_HLSL_HELPER_EXE).
function Get-HlslHelperCandidates([string]$Root, [string]$Bin, [string]$Config) {
    return @((Join-Path $Bin 'hlslHelper.exe'),
             (Join-Path $Root "build\x86-$($Config.ToLower())\bin\hlslHelper.exe"),
             (Join-Path $Root 'build\x86-release\bin\hlslHelper.exe'))
}
