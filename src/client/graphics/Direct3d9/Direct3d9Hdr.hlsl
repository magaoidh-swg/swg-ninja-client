// no original counterpart: the HDR output's convert pass (vs_3_0 / ps_3_0), the source of the
// checked-in bytecode Direct3d9HdrShaders.h.
// Direct3d9Hdr.hlsl
//
// Implements published colour definitions: the sRGB curve of IEC 61966-2-1 (its power segment continued above 1), scRGB of
// IEC 61966-2-2 (linear BT.709, 1.0 = 80 nits), and for the highlights the extended operator of Reinhard, Stark, Shirley, Ferwerda, "Photographic Tone
// Reproduction for Digital Images" (SIGGRAPH 2002, equation 4) on the part above paper white.  The arithmetic is HdrConvert.h's, which the tests use as the
// CPU model.  No code from any other project.
//
// Build: compiled offline with the Windows SDK's fxc (scripts/build/Regen-HdrShaders.ps1) into Direct3d9HdrShaders.h; the test dxv_hdr23_shaders checks the
// header is not stale and compiles the same source through the plugin's in-process D3DCompiler path.  HDR is DXVK's only (Direct3D 9 has no HDR output), so
// the programs are vs_3_0 / ps_3_0 as the scene target's composite programs are.
//
// The draw: one triangle in clip space (-1, 1), (3, 1), (-1, -3) covers every pixel centre of the back buffer; the pixel program reads VPOS (the pixel's
// integer coordinate) and fetches the frame base's texel at its centre through a POINT / CLAMP sampler (tex2Dlod: exact, no filtering).
//
// Constants (pixel programs only; c34 and up: above every register of the game's programs, whose shader level is at most 2.0):
//   c34  (paperWhite / 80, H, 1 / H, w)        H = peak / paperWhite - 1, w = (4.953 - 1) / H; H = 0: 0, 0, 0 (no headroom: clamped at white)
//   c35  (1 / w^2, 1 / width, 1 / height, 0)
// The vertex program reads no constant.

sampler2D hdrSource : register(s0);
float4 hdrScale : register(c34);
float4 hdrShape : register(c35);

float4 hdrVs(float4 corner : POSITION) : POSITION
{
    return corner;
}

// IEC 61966-2-1, the power segment continued above 1 (v >= 0)
float3 srgbToLinear(float3 v)
{
    float3 lo = v / 12.92;
    float3 hi = pow((v + 0.055) / 1.055, 2.4);
    return v <= 0.04045 ? lo : hi;
}

float3 frameBase(float2 pixel)
{
    return tex2Dlod(hdrSource, float4((pixel + 0.5) * hdrShape.yz, 0.0, 0.0)).rgb;
}

// hdrHighlights=0: the frame base clamped to 0 .. 1 (it is the game's 8 bit format anyway), decoded, scaled to paper white
float4 hdrConvertPs(float2 pixel : VPOS) : COLOR
{
    float3 l = srgbToLinear(saturate(frameBase(pixel)));
    return float4(l * hdrScale.x, 1.0);
}

// hdrHighlights=1: the float frame base above 0, decoded, its largest channel above 1 rolled off towards the peak, r, g, b scaled alike
float4 hdrConvertHighlightsPs(float2 pixel : VPOS) : COLOR
{
    float3 l = srgbToLinear(max(frameBase(pixel), 0.0));
    float m = max(l.r, max(l.g, l.b));
    float e = min((m - 1.0) * hdrScale.z, hdrScale.w);
    float rolled = 1.0 + hdrScale.y * e * (1.0 + e * hdrShape.x) / (1.0 + e);
    float k = m > 1.0 ? rolled / m : 1.0;
    return float4(l * (k * hdrScale.x), 1.0);
}
