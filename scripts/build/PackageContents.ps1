# PackageContents.ps1 -- what a package may contain.  Dot-sourced by Package.ps1 (it refuses to pack anything else) and by Test-PackageContents.ps1 (its
# command line).  Tables and a function only, no param block (a dot-sourced param block would overwrite the caller's $Arch).
# One third-party file travels with the x64 package: DXVK's d3d9.dll, the Vulkan renderer, as dxvk\d3d9.dll with its licence dxvk\LICENSE.txt (vendored in
# third_party/dxvk; only when the build has the Vulkan choice, SWG_VULKAN).  Nothing else third-party does: no Vulkan loader (vulkan-1.dll is the GPU driver's), no
# Khronos validation layer, no SPIRV-Tools / glslang / shaderc binary, no Vulkan SDK file, no D3DX / HLSL compiler dll (the HLSL helper is this build's own
# hlslHelper.exe), and no other DXVK library.  Paths are compared relative to the package directory: a d3d9.dll anywhere but dxvk\ is refused.

# the exact file set of each package (names are compared case-insensitively)
$script:PackageAllowed = @{
    'x86' = @('SwgClient_r.exe','SwgClient_r.pdb','recon_s207_r.dll','recon_s207_r.pdb')
    'x64' = @('SwgClient_r.exe','SwgClient_r.pdb','recon_s207_r.dll','recon_s207_r.pdb','SwgClientSetup_r.exe','hlslHelper.exe','PACKAGE-x64.txt')
}
# allowed but not required (the x64 package of a build without SWG_VULKAN has no DXVK)
$script:PackageOptional = @{
    'x86' = @()
    'x64' = @('dxvk\d3d9.dll','dxvk\LICENSE.txt')
}
# names that get a plain reason (a dev tool or a third-party runtime); anything else not in the allowed set is reported as "not part of the package"
$script:PackageDenied = @(
    @{ Pattern = '^vulkan-1\.dll$';                Why = 'the Vulkan loader is the driver''s (installed with the GPU driver), never shipped' },
    @{ Pattern = '^vkLayer';                       Why = 'a Vulkan layer (validation layer): a dev tool' },
    @{ Pattern = 'validation';                     Why = 'a validation layer file: a dev tool' },
    @{ Pattern = '\.json$';                        Why = 'a layer / ICD manifest (json): a dev tool' },
    @{ Pattern = 'spirv|glslang|shaderc|spvasm|^spv-|\.spv$'; Why = 'SPIRV-Tools / glslang / shaderc: a dev tool' },
    @{ Pattern = '^(dxc|dxil|d3dcompiler|d3dx9)';  Why = 'a third-party shader compiler dll' },
    @{ Pattern = '^vulkaninfo|^vkconfig|^vkcube|^VkLayer'; Why = 'a Vulkan SDK tool' },
    @{ Pattern = '\.(lib|exp|obj|ilk|map)$';       Why = 'a build intermediate' }
)

function Get-PackageContentProblems([string[]]$Names, [string]$ForArch) {
    $problems = @()
    $allowed = $script:PackageAllowed[$ForArch]
    $optional = $script:PackageOptional[$ForArch]
    $relative = @($Names | ForEach-Object { ($_ -replace '/', '\').TrimStart('\') })
    foreach ($n in $relative) {
        $leaf = Split-Path -Leaf $n
        $hit = $script:PackageDenied | Where-Object { $leaf -match $_.Pattern } | Select-Object -First 1
        if ($hit) { $problems += "$n : $($hit.Why)"; continue }
        if ($allowed -notcontains $n -and $optional -notcontains $n) { $problems += "$n : not part of the $ForArch package" }
    }
    foreach ($a in $allowed) {
        if ($relative -notcontains $a) { $problems += "$a : missing from the $ForArch package" }
    }
    $dxvk = @($optional | Where-Object { $relative -contains $_ })
    if ($dxvk.Count -and $dxvk.Count -ne $optional.Count) { $problems += "dxvk : d3d9.dll and LICENSE.txt travel together" }
    return $problems
}

