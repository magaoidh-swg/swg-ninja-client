// no original counterpart: the programs of SMAA 1x on the Direct3D 9 plugin (vs_3_0 / ps_3_0), the
// source of the checked-in bytecode Direct3d9SmaaShaders.h.
// Direct3d9Smaa.hlsl
//
// Implements a published algorithm: J. Jimenez, J. I. Echevarria, T. Sousa, D. Gutierrez, "SMAA: Enhanced Subpixel
// Morphological Antialiasing", Computer Graphics Forum 31(2) (Eurographics 2012), and the morphological antialiasing it builds on (A. Reshetov,
// "Morphological Antialiasing", HPG 2009; J. Jimenez et al., "Practical Morphological Antialiasing", GPU Pro 2, 2011).  Written in HLSL from
// the paper, not from any distributed SMAA shader.  Not implemented: the paper's diagonal patterns,
// corner rounding and its S2x / T2x / 4x modes.  No code from any other project.
//
// Build: compiled offline with the Windows SDK's fxc (scripts/build/Regen-SmaaShaders.ps1) into Direct3d9SmaaShaders.h; the test dxv_sm_shaders compiles
// it again through the plugin's in-process D3DCompiler path and checks the header is not stale.  Neither compiler rewrites anything here: the file has no
// input register annotations and no "#pragma def" (HlslInProcess.cpp changes those), and nothing is named "point".
//
// Each pass is one full-screen quad into a render target of the scene's size w x h.  The vertex stream (32 bytes a vertex):
//   POSITION   float4 (x, y, u, v): the corner in clip space, already shifted by Direct3D 9's half pixel (x = -1 - 1/w .. 1 - 1/w, y = 1 + 1/h ..
//              -1 + 1/h), and its uv 0 .. 1 (so a pixel centre gets uv = ((x + 0.5) / w, (y + 0.5) / h))
//   TEXCOORD0  float4 (w, h, 1 / w, 1 / h), the same at every corner
// No shader constant is read: the parameters ride in TEXCOORD0 and the literals become def constants inside the programs, so the passes leave the
// device's constant registers alone.  VPOS is not used.  Texels are read with tex2Dlod at their centres ((i + 0.5) / size) through POINT samplers, which
// is exact; the one filtered read is the search's (below).  Full precision throughout.
//
// The samplers of each pass (the plugin sets MIPFILTER NONE, MAXMIPLEVEL 0, SRGBTEXTURE 0 on all of them):
//   smaaEdgesPs    s0 the scene colour, POINT / CLAMP
//   smaaWeightsPs  s0 the edge texture, POINT / CLAMP;  s1 the same edge texture, LINEAR / BORDER with border colour 0 (transparent black: past the image
//                  there is no edge);  s2 the area texture, POINT / CLAMP;  s3 the search texture, POINT / CLAMP
//   smaaBlendPs    s0 the scene colour, POINT / CLAMP;  s1 the weight texture, POINT / CLAMP
//   smaaCopyPs     s0 any texture of the scene's size, POINT / CLAMP (a test output: the edge or the weight texture as it is)
#include "Direct3d9SmaaParameters.h"

sampler2D smaaSampler0 : register(s0);
sampler2D smaaSampler1 : register(s1);
sampler2D smaaSampler2 : register(s2);
sampler2D smaaSampler3 : register(s3);

struct SmaaVertex
{
    float4 corner : POSITION;        // (x, y) in clip space, (u, v) 0 .. 1
    float4 parameters : TEXCOORD0;   // (w, h, 1 / w, 1 / h)
};

struct SmaaInterpolants
{
    float4 position : POSITION;
    float4 parameters : TEXCOORD0;
    float2 uv : TEXCOORD1;
};

struct SmaaPixel
{
    float4 parameters : TEXCOORD0;
    float2 uv : TEXCOORD1;
};

SmaaInterpolants smaaVs(SmaaVertex v)
{
    SmaaInterpolants o;
    o.position = float4(v.corner.xy, 0.0, 1.0);
    o.parameters = v.parameters;
    o.uv = v.corner.zw;
    return o;
}

// ---- pixel addressing ---------------------------------------------------------------------------------------------------------------------------------
// the pixel's integer coordinates (x, y) and the target's size (w, h) as whole numbers
float2 smaaPixel(SmaaPixel i) { return floor(i.uv * floor(i.parameters.xy + 0.5)); }
float2 smaaSize(SmaaPixel i) { return floor(i.parameters.xy + 0.5); }

// texel (x, y) of a texture of the scene's size (whole numbers inside the texture) through a POINT sampler
float4 smaaTexel(sampler2D s, float2 xy, float4 parameters) { return tex2Dlod(s, float4((xy + 0.5) * parameters.zw, 0.0, 0.0)); }

// ---- pass 1: edges ------------------------------------------------------------------------------------------------------------------------------------
// luma (Rec. 709 weights on the stored, encoded values, clamped to 0 .. 1) of the pixel (x, y), clamped to the image
float smaaLuma(float2 xy, float2 size, float4 parameters)
{
    const float3 c = smaaTexel(smaaSampler0, clamp(xy, 0.0, size - 1.0), parameters).rgb;
    return saturate(dot(c, float3(SMAA_LUMA_R, SMAA_LUMA_G, SMAA_LUMA_B)));
}

// out = (the pixel's left edge, its top edge, 0, 0): an edge where the luma step is at least SMAA_THRESHOLD, kept only when no edge around the pixel
// (left, top, right, bottom, left-left, top-top) has more than SMAA_LOCAL_CONTRAST times its contrast (the paper's local contrast adaptation)
float4 smaaEdgesPs(SmaaPixel i) : COLOR0
{
    const float2 p = smaaPixel(i), size = smaaSize(i);
    const float4 par = i.parameters;
    const float lc = smaaLuma(p, size, par);
    const float ll = smaaLuma(p + float2(-1.0, 0.0), size, par), lt = smaaLuma(p + float2(0.0, -1.0), size, par);
    const float lr = smaaLuma(p + float2(1.0, 0.0), size, par), lb = smaaLuma(p + float2(0.0, 1.0), size, par);
    const float lll = smaaLuma(p + float2(-2.0, 0.0), size, par), ltt = smaaLuma(p + float2(0.0, -2.0), size, par);
    const float dl = abs(lc - ll), dt = abs(lc - lt), dr = abs(lc - lr), db = abs(lc - lb);
    const float dll = abs(ll - lll), dtt = abs(lt - ltt);
    const float m = max(max(max(dl, dt), max(dr, db)), max(dll, dtt));
    const float left = (dl >= SMAA_THRESHOLD && SMAA_LOCAL_CONTRAST * dl >= m) ? 1.0 : 0.0;
    const float top = (dt >= SMAA_THRESHOLD && SMAA_LOCAL_CONTRAST * dt >= m) ? 1.0 : 0.0;
    return float4(left, top, 0.0, 0.0);
}

// ---- pass 2: weights ----------------------------------------------------------------------------------------------------------------------------------
// One step of the search is ONE bilinear fetch of the edge texture (s1) at 1.25 texels past pixel k along the line (weights 1/4 on k, 3/4 on k + 1) and
// 0.375 texels into the pixel's own row / column across it (1/8 on the row above / the column left, 7/8 on the line's own): the four texels' weights are
// 1/32, 3/32, 7/32, 21/32, so each channel comes back as code / 32 with every subset of the four texels a distinct code.  The search texture (s3,
// row = the continuation code, column = the crossing code) holds what the step finds: R / G the result and crossing code of a step towards the near end,
// B / A of a step towards the far end (Direct3d9SmaaTables.h, searchStep).
float4 smaaSearchFetch(float along, float across, bool horizontal)
{
    const float2 coordinate = horizontal ? float2(along, across) : float2(across, along);
    const float4 s = tex2Dlod(smaaSampler1, float4(coordinate, 0.0, 0.0));
    // (crossing code, continuation code): the crossing edges are left edges (R) for a horizontal line, top edges (G) for a vertical one
    const float2 codes = clamp(floor((horizontal ? s.rg : s.gr) * 32.0 + 0.5), 0.0, 32.0);
    return tex2Dlod(smaaSampler3, float4((codes + 0.5) * (1.0 / SMAA_CODES), 0.0, 0.0));
}

// the near end (left / top) of the line through `pos`: float2(the end pixel's position along the line, its crossing code).  `inverseAlong`: 1 / w for a
// horizontal line, 1 / h for a vertical one
float2 smaaSearchNear(float pos, float across, float inverseAlong, bool horizontal)
{
    float2 found = float2(pos - (2.0 * SMAA_SEARCH_STEPS - 1.0), 0.0);
    [loop] for (int n = 0; n < SMAA_SEARCH_STEPS; ++n)
    {
        const float pp = pos - 2.0 * n;                         // the step reads k = pp - 1 and pp
        const float4 t = smaaSearchFetch((pp - 1.0 + 1.25) * inverseAlong, across, horizontal);
        const float result = floor(t.r * 255.0 + 0.5);         // 0 on past k, 1 the end is pp + 1, 2 pp, 3 k
        if (result > 0.5)
        {
            found = float2(pp + 2.0 - result, floor(t.g * 255.0 + 0.5));
            break;
        }
    }
    return found;
}

// the far end (right / bottom) of the line through `pos`, as smaaSearchNear
float2 smaaSearchFar(float pos, float across, float inverseAlong, bool horizontal)
{
    float2 found = float2(pos + 2.0 * SMAA_SEARCH_STEPS, 0.0);
    [loop] for (int n = 0; n < SMAA_SEARCH_STEPS; ++n)
    {
        const float pp = pos + 1.0 + 2.0 * n;                   // the step reads k = pp and pp + 1
        const float4 t = smaaSearchFetch((pp + 1.25) * inverseAlong, across, horizontal);
        const float result = floor(t.b * 255.0 + 0.5);         // 0 on past pp + 1, 1 the end is pp - 1, 2 pp
        if (result > 0.5)
        {
            found = float2(pp - 2.0 + result, floor(t.a * 255.0 + 0.5));
            break;
        }
    }
    return found;
}

// the area texture (s2) at (near code * SMAA_AREA_SIDE + d1, far code * SMAA_AREA_SIDE + d2): (the area on the above / left side, on the below / right side)
float2 smaaArea(float pos, float2 nearEnd, float2 farEnd)
{
    const float d1 = clamp(pos - nearEnd.x, 0.0, SMAA_MAX_DISTANCE), d2 = clamp(farEnd.x - pos, 0.0, SMAA_MAX_DISTANCE);
    const float2 texel = float2(nearEnd.y * SMAA_AREA_SIDE + d1, farEnd.y * SMAA_AREA_SIDE + d2);
    return tex2Dlod(smaaSampler2, float4((texel + 0.5) * (1.0 / SMAA_AREA_SIZE), 0.0, 0.0)).rg;
}

// out = (area above the pixel's top edge, below it, area left of its left edge, right of it)
float4 smaaWeightsPs(SmaaPixel i) : COLOR0
{
    const float2 p = smaaPixel(i);
    const float4 par = i.parameters;
    const float4 e = smaaTexel(smaaSampler0, p, par);
    float4 result = float4(0.0, 0.0, 0.0, 0.0);
    [branch] if (e.g > 0.5)
    {
        // a top edge: the horizontal line along the top of row y; across it the row above (1/8) and the row itself (7/8)
        const float across = (p.y + 0.375) * par.w;
        const float2 nearEnd = smaaSearchNear(p.x, across, par.z, true), farEnd = smaaSearchFar(p.x, across, par.z, true);
        result.rg = smaaArea(p.x, nearEnd, farEnd);
    }
    [branch] if (e.r > 0.5)
    {
        // a left edge: the vertical line along the left of column x; across it the column left (1/8) and the column itself (7/8)
        const float across = (p.x + 0.375) * par.z;
        const float2 nearEnd = smaaSearchNear(p.y, across, par.w, false), farEnd = smaaSearchFar(p.y, across, par.w, false);
        result.ba = smaaArea(p.y, nearEnd, farEnd);
    }
    return result;
}

// ---- pass 3: blend ------------------------------------------------------------------------------------------------------------------------------------
// The pixel mixes with its neighbour across each of its edges by the weight that edge's line gives it, in the dominant direction (horizontal when
// max(left, right) > max(top, bottom)): c' = (1 - wa - wb) c + wa ca + wb cb.  A pixel without weights returns c unchanged (bit equal); alpha is c's.
float4 smaaBlendPs(SmaaPixel i) : COLOR0
{
    const float2 p = smaaPixel(i), size = smaaSize(i);
    const float4 par = i.parameters;
    const float4 c = smaaTexel(smaaSampler0, p, par);
    const float4 own = smaaTexel(smaaSampler1, p, par);
    const float xr = p.x + 1.0, yb = p.y + 1.0;
    const float wTop = own.g, wLeft = own.a;
    // the weights of the pixel's bottom and right edges are stored at the pixel below / right of it (its top / left edge); none past the image
    const float wBottom = yb < size.y ? smaaTexel(smaaSampler1, float2(p.x, min(yb, size.y - 1.0)), par).r : 0.0;
    const float wRight = xr < size.x ? smaaTexel(smaaSampler1, float2(min(xr, size.x - 1.0), p.y), par).b : 0.0;
    const bool horizontal = max(wLeft, wRight) > max(wTop, wBottom);
    const float wa = horizontal ? wLeft : wTop, wb = horizontal ? wRight : wBottom;
    const float2 towardsA = horizontal ? float2(-1.0, 0.0) : float2(0.0, -1.0);
    const float4 ca = smaaTexel(smaaSampler0, clamp(p + towardsA, 0.0, size - 1.0), par);
    const float4 cb = smaaTexel(smaaSampler0, clamp(p - towardsA, 0.0, size - 1.0), par);
    const float3 mixed = c.rgb * (1.0 - wa - wb) + ca.rgb * wa + cb.rgb * wb;
    return (wa + wb == 0.0) ? c : float4(mixed, c.a);
}

// ---- test output --------------------------------------------------------------------------------------------------------------------------------------
// s0 copied texel for texel (the edge or the weight texture read back through the destination)
float4 smaaCopyPs(SmaaPixel i) : COLOR0
{
    return smaaTexel(smaaSampler0, smaaPixel(i), i.parameters);
}
