// no original counterpart: the programs of the scene target's composite (vs_3_0 / ps_3_0), the source
// of the checked-in bytecode Direct3d9SceneCompositeShaders.h.
// Direct3d9SceneComposite.hlsl
//
// Implements published filters: D. P. Mitchell, A. N. Netravali, "Reconstruction Filters in Computer Graphics", SIGGRAPH '88
// (equation 8, the cubic with B = 0, C = 1/2: the Catmull-Rom spline; the triangle filter of the same paper for "bilinear"), and the box filter (tests
// only: the supersampled reference).  Written in HLSL from the paper, not from any other project's shader.  No code from any other project.
//
// Build: compiled offline with the Windows SDK's fxc (scripts/build/Regen-SceneCompositeShaders.ps1) into Direct3d9SceneCompositeShaders.h; the test
// dxv_st2_shaders compiles it again through the plugin's in-process D3DCompiler path and checks the header is not stale.  Neither compiler rewrites
// anything here: the file has no input register annotations and no "#pragma def" (HlslInProcess.cpp changes those), and nothing is named "point".
//
// The draw: one triangle in clip space (-1, 1), (3, 1), (-1, -3) (POSITION float4, w = 1) covers every pixel centre of the target on both renderers,
// with no half pixel term: the pixel programs read VPOS (the pixel's integer coordinate), not interpolated coordinates.
//
// The separable filter (one program per filter and number of taps; the axis is a constant).  For output pixel p along the axis:
//   u    = (p + 0.5) ratio + shift                       the position in the source in edge coordinates (texel i covers i .. i + 1); shift = 0.5 - 0.5 ratio
//                                                        puts 3D content where the window's own frame has it, 0 with SWG_D3D9_SCENE_NO_SHIFT
//   o    = clamp(floor(p across), 0, last across)        the row (column): the other axis is 1:1 in this pass
//   i_j  = floor(u - 0.5) - (taps / 2 - 1) + j           j < taps: every texel within the kernel's support, taps = 2 ceil(radius footprint) + 2
//   w_j  = K(|i_j + 0.5 - u| / footprint)                footprint = max(1, ratio): the kernel widened when the composite shrinks
//   out  = sum(w_j texel(clamp(i_j, 0, last))) / sum(w_j)
// Texels are fetched at their centres through a POINT / CLAMP sampler with tex2Dlod (exact), never filtered by the sampler: the arithmetic is the
// program's, the same on every device, and the tests' double precision reference repeats it.  The values are the gamma-encoded ones the game writes.
//
// Constants (pixel programs only; c32 and up: above every register of the game's programs, whose shader level is at most 2.0):
//   c32  (ratio, 1 / footprint, last index along the axis, last index across)
//   c33  (shift, 1 / source width, 1 / source height, axis: 0 = x, 1 = y)
// The vertex program reads no constant.

sampler2D compositeSource : register(s0);
float4 compositePass : register(c32);
float4 compositeAxis : register(c33);

// Mitchell and Netravali's cubic, equation 8, for B = 0, C = 1/2
static const float kCubicB = 0.0;
static const float kCubicC = 0.5;
static const float kA3 = (12.0 - 9.0 * kCubicB - 6.0 * kCubicC) / 6.0;
static const float kA2 = (-18.0 + 12.0 * kCubicB + 6.0 * kCubicC) / 6.0;
static const float kA0 = (6.0 - 2.0 * kCubicB) / 6.0;
static const float kB3 = (-kCubicB - 6.0 * kCubicC) / 6.0;
static const float kB2 = (6.0 * kCubicB + 30.0 * kCubicC) / 6.0;
static const float kB1 = (-12.0 * kCubicB - 48.0 * kCubicC) / 6.0;
static const float kB0 = (8.0 * kCubicB + 24.0 * kCubicC) / 6.0;

float4 compositeVs(float4 corner : POSITION) : POSITION
{
    return corner;
}

// filter: 0 box, 1 triangle ("bilinear"), 2 the cubic ("bicubic"); d = distance in source texels / footprint, d >= 0
float kernelWeight(int filter, float d)
{
    if (filter == 0)
        return d < 0.5 ? 1.0 : (d == 0.5 ? 0.5 : 0.0);
    if (filter == 1)
        return max(1.0 - d, 0.0);
    float d2 = d * d;
    float d3 = d2 * d;
    float inner = kA3 * d3 + kA2 * d2 + kA0;
    float outer = kB3 * d3 + kB2 * d2 + kB1 * d + kB0;
    return d < 1.0 ? inner : (d < 2.0 ? outer : 0.0);
}

float4 filterPass(float2 pixel, int filter, int taps)
{
    float2 along = float2(1.0 - compositeAxis.w, compositeAxis.w);
    float2 across = float2(compositeAxis.w, 1.0 - compositeAxis.w);
    float u = (dot(pixel, along) + 0.5) * compositePass.x + compositeAxis.x;
    float o = clamp(floor(dot(pixel, across)), 0.0, compositePass.w);
    float base = floor(u - 0.5) - (taps / 2 - 1);
    float4 sum = 0.0;
    float wsum = 0.0;
    [unroll] for (int j = 0; j < taps; ++j)
    {
        float i = base + j;
        float w = kernelWeight(filter, abs(i + 0.5 - u) * compositePass.y);
        float2 texel = along * clamp(i, 0.0, compositePass.z) + across * o;
        sum += tex2Dlod(compositeSource, float4((texel + 0.5) * compositeAxis.yz, 0.0, 0.0)) * w;
        wsum += w;
    }
    return sum / wsum;
}

// the 1:1 copy (a scene of the back buffer's size when StretchRect from a texture is not offered, or a scene of another format): the texel of the pixel
float4 compositeCopyPs(float2 pixel : VPOS) : COLOR0
{
    return tex2Dlod(compositeSource, float4((floor(pixel) + 0.5) * compositeAxis.yz, 0.0, 0.0));
}

float4 compositeBox4Ps(float2 pixel : VPOS) : COLOR0 { return filterPass(pixel, 0, 4); }
float4 compositeBox6Ps(float2 pixel : VPOS) : COLOR0 { return filterPass(pixel, 0, 6); }
float4 compositeBilinear4Ps(float2 pixel : VPOS) : COLOR0 { return filterPass(pixel, 1, 4); }
float4 compositeBilinear6Ps(float2 pixel : VPOS) : COLOR0 { return filterPass(pixel, 1, 6); }
float4 compositeBilinear8Ps(float2 pixel : VPOS) : COLOR0 { return filterPass(pixel, 1, 8); }
float4 compositeBilinear10Ps(float2 pixel : VPOS) : COLOR0 { return filterPass(pixel, 1, 10); }
float4 compositeBicubic6Ps(float2 pixel : VPOS) : COLOR0 { return filterPass(pixel, 2, 6); }
float4 compositeBicubic8Ps(float2 pixel : VPOS) : COLOR0 { return filterPass(pixel, 2, 8); }
float4 compositeBicubic10Ps(float2 pixel : VPOS) : COLOR0 { return filterPass(pixel, 2, 10); }
float4 compositeBicubic12Ps(float2 pixel : VPOS) : COLOR0 { return filterPass(pixel, 2, 12); }
float4 compositeBicubic14Ps(float2 pixel : VPOS) : COLOR0 { return filterPass(pixel, 2, 14); }
float4 compositeBicubic16Ps(float2 pixel : VPOS) : COLOR0 { return filterPass(pixel, 2, 16); }
float4 compositeBicubic18Ps(float2 pixel : VPOS) : COLOR0 { return filterPass(pixel, 2, 18); }
