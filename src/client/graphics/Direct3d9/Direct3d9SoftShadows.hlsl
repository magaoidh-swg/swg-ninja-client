// Direct3d9SoftShadows.hlsl -- [ClientImprovements] shadowSoftness: the programs of the soft stencil shadows (improvement, no counterpart in the original).
// Compiled offline by scripts/build/Regen-SoftShadowShaders.ps1 (the Windows SDK's fxc, vs_3_0 /
// ps_3_0) into the checked-in Direct3d9SoftShadowsShaders.h; the plugin never compiles them at run time.
//
// The blur is a Gaussian
// (sigma = radius / 2) whose taps are weighted by a depth test: the joint / cross bilateral filter idea of C. Tomasi, R. Manduchi, "Bilateral Filtering for
// Gray and Color Images" (ICCV 1998) and G. Petschnigg et al., "Digital Photography with Flash and No-Flash Image Pairs" (SIGGRAPH 2004) -- the range
// weight taken from another image, here the scene's depth.  No code from any other project.
//
// No shader constant register is used (the game's constants stay untouched): the Gaussian weights are literals of each blur variant, the sizes ride in the
// vertex (TEXCOORD0: x, y = the last texel index, z, w = 1 / size of the scene depth), and the shadow colour travels as a vertex colour handed on through
// TEXCOORD1 (not a COLOR interpolator, which some parts carry at reduced precision).  Every pixel is addressed from VPOS (the integer pixel index on both
// renderers) at its texel centre, sampled with tex2Dlod through POINT / CLAMP samplers.
//
// Sampler stages: s0 = the coverage (the mask), s1 = the scene depth (INTZ, depth in every channel) in the blur, the blurred coverage in the composite.
//
// Variants (fxc /D): SOFT_AXIS 0 (x) or 1 (y) and SOFT_RADIUS 1 .. 8 for softBlurPs.

struct SoftVertexIn
{
    float2 position : POSITION;    // clip space x, y
    float4 parameters : TEXCOORD0; // last texel x, y; 1 / width, 1 / height of the scene depth
    float4 colour : COLOR0;        // the quad's colour (D3DCOLOR: the hardware's byte -> float conversion, as the game's quad)
};

struct SoftVertexOut
{
    float4 position : POSITION;
    float4 parameters : TEXCOORD0;
    float4 colour : TEXCOORD1;
};

SoftVertexOut softVs(SoftVertexIn i)
{
    SoftVertexOut o;
    o.position = float4(i.position, 0.0, 1.0);
    o.parameters = i.parameters;
    o.colour = i.colour;
    return o;
}

// the mask: 1 wherever the quad's own stencil test passes (the render states decide)
float4 softMaskPs() : COLOR0
{
    return float4(1.0, 1.0, 1.0, 1.0);
}

sampler2D softSampler0 : register(s0);
sampler2D softSampler1 : register(s1);

float fetch(sampler2D s, float2 pixel, float2 inverseSize)
{
    return tex2Dlod(s, float4((pixel + 0.5) * inverseSize, 0.0, 0.0)).r;
}

#ifdef SOFT_RADIUS
// the relative depth step per pixel of distance at which a tap's weight is exp(-1): beyond it the tap is another surface
#define SOFT_DEPTH_STEP 0.02

// The depth-aware blur along SOFT_AXIS with taps -SOFT_RADIUS .. SOFT_RADIUS (the taps clamped to the image).  Per pixel p:
//   zc = depth(p), invDen = 1 / max(1 - zc, 1e-7)     (1 - z of Direct3D 9's [0, 1] window depth is about near / distance: |zi - zc| * invDen is the
//                                                        relative distance step)
//   w_i = g_i * exp(-(|z_i - zc| * invDen / (SOFT_DEPTH_STEP |i|))^2),   g_i = exp(-i^2 / (2 sigma^2)), sigma = max(0.5, radius / 2), w_0 = 1
//   out = sum(w_i cov_i) / sum(w_i)
float4 softBlurPs(float2 vpos : VPOS, float4 parameters : TEXCOORD0) : COLOR0
{
    const float2 inverseSize = parameters.zw;
    const float2 pixel = floor(vpos);
    const float zc = fetch(softSampler1, pixel, inverseSize);
    const float invDen = 1.0 / max(1.0 - zc, 1e-7);
    float sum = fetch(softSampler0, pixel, inverseSize);
    float wsum = 1.0;
    const float sigma = max(0.5, SOFT_RADIUS * 0.5);
    [unroll] for (int i = -SOFT_RADIUS; i <= SOFT_RADIUS; ++i)
    {
        if (i != 0)
        {
            float2 tap = pixel;
#if SOFT_AXIS == 0
            tap.x = clamp(pixel.x + i, 0.0, parameters.x);
#else
            tap.y = clamp(pixel.y + i, 0.0, parameters.y);
#endif
            const float zi = fetch(softSampler1, tap, inverseSize);
            const float ci = fetch(softSampler0, tap, inverseSize);
            const float t = abs(zi - zc) * invDen * (1.0 / (SOFT_DEPTH_STEP * abs(i)));
            const float w = exp2(t * t * -1.4426950409) * exp(-(i * i) / (2.0 * sigma * sigma));
            sum += w * ci;
            wsum += w;
        }
    }
    // a neighbourhood of full coverage gives exactly 1: sum == wsum bit for bit then (the same additions, every ci 1), but sum * rcp(wsum) can
    // fall just below 1, and a GPU that converts to the R16F target by rounding toward zero (an AMD integrated GPU through DXVK) stored 1 - 2^-11: the
    // shadow's interior a level lighter in places, far from its edge.  ci <= 1, so sum >= wsum only there.
    const float v = sum >= wsum ? 1.0 : sum / wsum;
    return float4(v, v, v, v);
}
#endif

// The composite, drawn twice over the quad's rectangle with the quad's own blend: "inside" with the quad's stencil test (m = 1), "outside" with its inverse
// (m = 0).  v = saturate(m + (soft - cov)): the brackets matter -- with the blur left out (soft = cov) the difference is exactly 0 and v exactly m, so the
// inside draw is the original quad and the outside draw discards every pixel.  alpha = colour.a * v; a pixel with alpha <= 0 is discarded.
float4 composite(float2 vpos, float4 parameters, float4 colour, float m)
{
    const float2 pixel = floor(vpos);
    const float cov = fetch(softSampler0, pixel, parameters.zw);
    const float soft = fetch(softSampler1, pixel, parameters.zw);
    const float v = saturate(m + (soft - cov));
    const float alpha = colour.a * v;
    if (alpha <= 0.0)
        discard;
    return float4(colour.rgb, alpha);
}

float4 softCompositeInsidePs(float2 vpos : VPOS, float4 parameters : TEXCOORD0, float4 colour : TEXCOORD1) : COLOR0
{
    return composite(vpos, parameters, colour, 1.0);
}

float4 softCompositeOutsidePs(float2 vpos : VPOS, float4 parameters : TEXCOORD0, float4 colour : TEXCOORD1) : COLOR0
{
    return composite(vpos, parameters, colour, 0.0);
}
