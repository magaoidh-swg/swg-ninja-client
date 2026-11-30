# Regen-SceneCompositeShaders.ps1 -- compile src\client\graphics\Direct3d9\Direct3d9SceneComposite.hlsl with the Windows SDK's fxc
# into the checked-in header src\client\graphics\Direct3d9\Direct3d9SceneCompositeShaders.h (the bytecode of the scene target's composite programs,
# vs_3_0 / ps_3_0).  The model is Regen-SmaaShaders.ps1.
#
#   scripts\build\Regen-SceneCompositeShaders.ps1 [-Fxc <path of fxc.exe>] [-Check]
#
# Run it after any change of Direct3d9SceneComposite.hlsl, and commit the header with the change.  The header records the SHA-256 of the source (CRLF read
# as LF): the test dxv_st2_shaders fails while the header is stale, and compiles the same source through the plugin's in-process D3DCompiler_47 to
# cross-check the bytecode.
#   -Check  write nothing: exit 1 when the header this run would write differs from the checked-in one (the same fxc is needed for a byte-equal header),
#           0 when it is equal, 77 when no fxc is found or the one found is of another SDK than the header's (the test dxv_st2_regen runs this).
# fxc: -Fxc, else the toolchain's (tools\bin\msvc\Windows Kits\10\bin\<version>\x64\fxc.exe of this checkout or, in a worktree, of the main checkout,
# where rc.exe and mt.exe come from), else the newest installed Windows 10/11 SDK's.  Flags: fxc's defaults (/O1), nothing else.
# Scratch files go to build\regen-scene-composite-shaders\<process id> (two runs of one tree do not share them).
param([string]$Fxc = '', [switch]$Check)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$dir = Join-Path $root 'src\client\graphics\Direct3d9'
$source = Join-Path $dir 'Direct3d9SceneComposite.hlsl'
$header = Join-Path $dir 'Direct3d9SceneCompositeShaders.h'

function Find-Fxc {
    $bins = @(Join-Path $root 'tools\bin')
    try {
        $common = git -C $root rev-parse --path-format=absolute --git-common-dir 2>$null
        if ($LASTEXITCODE -eq 0 -and $common) { $bins += Join-Path (Split-Path ("$common".Trim() -replace '/', '\') -Parent) 'tools\bin' }
    } catch { }
    foreach ($b in $bins) {
        $kits = Join-Path $b 'msvc\Windows Kits\10\bin'
        if (Test-Path $kits) {
            $f = Get-ChildItem $kits -Directory | Sort-Object { try { [version]$_.Name } catch { [version]'0.0' } } -Descending |
                 ForEach-Object { Join-Path $_.FullName 'x64\fxc.exe' } | Where-Object { Test-Path $_ } | Select-Object -First 1
            if ($f) { return $f }
        }
    }
    $sdk = Join-Path ${env:ProgramFiles(x86)} 'Windows Kits\10\bin'
    if (Test-Path $sdk) {
        $f = Get-ChildItem $sdk -Directory | Sort-Object { try { [version]$_.Name } catch { [version]'0.0' } } -Descending |
             ForEach-Object { Join-Path $_.FullName 'x64\fxc.exe' } | Where-Object { Test-Path $_ } | Select-Object -First 1
        if ($f) { return $f }
    }
    throw 'fxc.exe not found: give -Fxc <path>'
}
if ($Check) {
    # (the test dxv_st2_regen runs -Check: no fxc, or an fxc of another SDK than the header's, cannot make a byte-equal header: skip with 77)
    try { if (-not $Fxc) { $Fxc = Find-Fxc } } catch { Write-Host "SKIP: $($_.Exception.Message)"; exit 77 }
    if (-not (Test-Path $Fxc)) { Write-Host "SKIP: fxc.exe not found at $Fxc"; exit 77 }
    $checkedIn = if (Test-Path $header) { [IO.File]::ReadAllText($header) } else { '' }
    $wanted = Split-Path (Split-Path (Split-Path $Fxc -Parent) -Parent) -Leaf
    if ($checkedIn -match 'fxc\.exe, Windows SDK ([0-9.]+),' -and $Matches[1] -ne $wanted) {
        Write-Host "SKIP: the header was made by the fxc of SDK $($Matches[1]); the one found is SDK $wanted ($Fxc)"
        exit 77
    }
}
if (-not $Fxc) { $Fxc = Find-Fxc }
if (-not (Test-Path $Fxc)) { throw "fxc.exe not found at $Fxc" }
$sdkVersion = Split-Path (Split-Path (Split-Path $Fxc -Parent) -Parent) -Leaf

# the source's hash: the file, CRLF read as LF (tests\dxvk_visuals\st2\dxv_st2_shaders_test.cpp computes the same)
$text = [IO.File]::ReadAllText($source) -replace "`r`n", "`n"
$sha = [Security.Cryptography.SHA256]::Create()
$hash = -join ($sha.ComputeHash([Text.Encoding]::UTF8.GetBytes($text)) | ForEach-Object { $_.ToString('x2') })

# Filter: -1 the vertex program, -2 the copy, 0 box, 1 triangle (bilinear), 2 cubic (bicubic); Taps: texels per output pixel
$programs = @(
    @{ Entry = 'compositeVs';           Profile = 'vs_3_0'; Name = 'kVertex';       Filter = -1; Taps = 0 },
    @{ Entry = 'compositeCopyPs';       Profile = 'ps_3_0'; Name = 'kCopy';         Filter = -2; Taps = 1 },
    @{ Entry = 'compositeBox4Ps';       Profile = 'ps_3_0'; Name = 'kBox4';         Filter = 0;  Taps = 4 },
    @{ Entry = 'compositeBox6Ps';       Profile = 'ps_3_0'; Name = 'kBox6';         Filter = 0;  Taps = 6 },
    @{ Entry = 'compositeBilinear4Ps';  Profile = 'ps_3_0'; Name = 'kBilinear4';    Filter = 1;  Taps = 4 },
    @{ Entry = 'compositeBilinear6Ps';  Profile = 'ps_3_0'; Name = 'kBilinear6';    Filter = 1;  Taps = 6 },
    @{ Entry = 'compositeBilinear8Ps';  Profile = 'ps_3_0'; Name = 'kBilinear8';    Filter = 1;  Taps = 8 },
    @{ Entry = 'compositeBilinear10Ps'; Profile = 'ps_3_0'; Name = 'kBilinear10';   Filter = 1;  Taps = 10 },
    @{ Entry = 'compositeBicubic6Ps';   Profile = 'ps_3_0'; Name = 'kBicubic6';     Filter = 2;  Taps = 6 },
    @{ Entry = 'compositeBicubic8Ps';   Profile = 'ps_3_0'; Name = 'kBicubic8';     Filter = 2;  Taps = 8 },
    @{ Entry = 'compositeBicubic10Ps';  Profile = 'ps_3_0'; Name = 'kBicubic10';    Filter = 2;  Taps = 10 },
    @{ Entry = 'compositeBicubic12Ps';  Profile = 'ps_3_0'; Name = 'kBicubic12';    Filter = 2;  Taps = 12 },
    @{ Entry = 'compositeBicubic14Ps';  Profile = 'ps_3_0'; Name = 'kBicubic14';    Filter = 2;  Taps = 14 },
    @{ Entry = 'compositeBicubic16Ps';  Profile = 'ps_3_0'; Name = 'kBicubic16';    Filter = 2;  Taps = 16 },
    @{ Entry = 'compositeBicubic18Ps';  Profile = 'ps_3_0'; Name = 'kBicubic18';    Filter = 2;  Taps = 18 })

$work = Join-Path $root "build\regen-scene-composite-shaders\$PID"
New-Item -ItemType Directory -Force $work | Out-Null
$nl = "`n"
$out = New-Object Text.StringBuilder
[void]$out.Append([string](@"
// no original counterpart: GENERATED by scripts/build/Regen-SceneCompositeShaders.ps1 from
// Direct3d9SceneComposite.hlsl.  Do not edit: change the source and run the script again (the test dxv_st2_shaders fails while this file is stale).
// Direct3d9SceneCompositeShaders.h
//
// The bytecode of the scene target's composite programs (see Direct3d9SceneComposite.hlsl) as the Windows SDK's fxc
// compiles them, with the disassembly fxc listed for each.  Used by Direct3d9SceneComposite.cpp.
//
// Compiler: fxc.exe of Windows SDK $sdkVersion (x64), default flags (/O1).
#ifndef SWG_CLIENT_GRAPHICS_DIRECT3D9_DIRECT3D9SCENECOMPOSITESHADERS_H
#define SWG_CLIENT_GRAPHICS_DIRECT3D9_DIRECT3D9SCENECOMPOSITESHADERS_H

#include <cstddef>
#include <cstdint>

namespace Direct3d9
{
namespace compositeShaders
{
    // SHA-256 of Direct3d9SceneComposite.hlsl (CRLF read as LF) when this file was made
    constexpr char kSourceSha256[] = "$hash";
    constexpr char kCompiler[] = "fxc.exe, Windows SDK $sdkVersion, /O1";

"@ -replace "`r`n", "`n"))
try {
    foreach ($p in $programs) {
        $cso = Join-Path $work "$($p.Entry).cso"
        $asm = Join-Path $work "$($p.Entry).asm"
        & $Fxc /nologo /T $p.Profile /E $p.Entry /Fo $cso /Fc $asm $source | Out-Null
        if ($LASTEXITCODE -ne 0 -or -not (Test-Path $cso)) { throw "fxc failed for $($p.Entry) ($LASTEXITCODE)" }
        $bytes = [IO.File]::ReadAllBytes($cso)
        if ($bytes.Length % 4) { throw "$($p.Entry): $($bytes.Length) bytes is not a whole number of tokens" }
        $words = for ($i = 0; $i -lt $bytes.Length; $i += 4) { '0x{0:x8}' -f [BitConverter]::ToUInt32($bytes, $i) }
        [void]$out.Append("    // $($p.Entry) ($($p.Profile)), $($bytes.Length) bytes.  fxc's listing:$nl")
        foreach ($line in (Get-Content $asm)) {
            $l = $line.TrimEnd()
            if ($l -eq '') { [void]$out.Append("    //$nl") } else { [void]$out.Append("    //   $l$nl") }
        }
        [void]$out.Append("    constexpr uint32_t $($p.Name)[] = {$nl")
        for ($i = 0; $i -lt $words.Count; $i += 8) {
            $last = [Math]::Min($i + 7, $words.Count - 1)
            [void]$out.Append('        ' + (($words[$i..$last]) -join ', ') + ",$nl")
        }
        [void]$out.Append("    };$nl$nl")
    }
} finally {
    Remove-Item -Recurse -Force $work -ErrorAction SilentlyContinue
}
[void]$out.Append([string](@"
    struct Program
    {
        const char *entry;
        const char *profile;
        int filter;              // -1 the vertex program, -2 the 1:1 copy, 0 box, 1 triangle (renderScaleFilter=bilinear), 2 cubic (bicubic)
        int taps;                // texels fetched per output pixel
        const uint32_t *words;   // the bytecode (Direct3D 9 token stream), for CreateVertexShader / CreatePixelShader
        size_t bytes;
    };
    // the vertex program, the copy, then the filters by filter and number of taps
"@ -replace "`r`n", "`n"))
[void]$out.Append("$nl    constexpr Program kPrograms[] = {$nl")
foreach ($p in $programs) { [void]$out.Append("        { `"$($p.Entry)`", `"$($p.Profile)`", $($p.Filter), $($p.Taps), $($p.Name), sizeof($($p.Name)) },$nl") }
[void]$out.Append("    };$nl}$nl}$nl$nl#endif$nl")

$new = $out.ToString()
if ($Check) {
    $old = if (Test-Path $header) { [IO.File]::ReadAllText($header) -replace "`r`n", "`n" } else { '' }
    if ($old -ne $new) { Write-Host "Direct3d9SceneCompositeShaders.h differs from what $Fxc makes of the source"; exit 1 }
    Write-Host "Direct3d9SceneCompositeShaders.h is current ($hash)"
    exit 0
}
[IO.File]::WriteAllText($header, $new, (New-Object Text.UTF8Encoding($false)))
Write-Host "wrote $header (source $hash, $Fxc)"
