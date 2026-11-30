// dxv_hdr23_saturate_test.cpp -- the highlights' saturated variants (src/client/graphics/Direct3d9/PixelSaturateRewriter.h) on hand-made
// Direct3D 9 token streams, and the per-draw rule.  No device.
//   ps_2_0 / ps_3_0   every write of oC0 gets _sat (one, two, inside if / else); the rest of the stream is unchanged token for token; an already saturated
//                     output is left alone (AlreadySaturated); comments and def literals pass through
//   ps_1_x            the last write of each channel of r0 gets _sat (an intermediate write of r0 stays unsaturated; a co-issued alpha write too); a
//                     texture instruction as the last writer (ps_1_4 texld r0) gets "mov_sat r0, r0" appended before the end token; def literals with bit 31
//                     set are parsed as literals
//   refused           a vertex shader, no end token, a parameter where an instruction belongs, a program that writes no output
//   census            every rewritten stream reads back through HdrShaderCensus (the HDR measurement's census) as "sat", with its largest output within 1
//   rule              saturateDraw over the fact table (fixed function, bounded programs, the UI phase, the scene with and without SWG_HDR_SCENE_CLAMP, the
//                     additive blends, the bloom's composite); isBloomComposite by file name
// New test code.  Not part of the product.
#include "HdrShaderCensus.h"
#include "PixelSaturateRewriter.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    int g_checks = 0, g_failures = 0;
    void check(bool ok, const std::string &what)
    {
        ++g_checks;
        if (ok) return;
        ++g_failures;
        std::printf("FAIL: %s\n", what.c_str());
    }

    // token helpers (the D3D9 shader token format)
    const uint32_t kSat = 1u << 20;
    uint32_t reg(unsigned type, unsigned number) { return 0x80000000u | ((type & 7u) << 28) | ((type & 0x18u) << 8) | (number & 0x7ffu); }
    uint32_t dst(unsigned type, unsigned number, unsigned mask = 0xf) { return reg(type, number) | (mask << 16); }
    uint32_t src(unsigned type, unsigned number) { return reg(type, number) | (0xe4u << 16); }
    const unsigned R = 0, V = 1, C = 2, T = 3, S = 10, OC = 8;
    uint32_t op2(uint32_t op, unsigned params) { return op | (params << 24); }   // ps_2_0 and above: the parameter count
    uint32_t bits(float f) { uint32_t u; std::memcpy(&u, &f, 4); return u; }

    using Stream = std::vector<uint32_t>;
    using namespace Direct3d9::PixelSaturate;

    Output run(const Stream &s) { return rewrite(s.data(), s.size()); }

    // the rewritten stream equals the original except at the listed indexes, where the _sat bit was added
    bool onlySatAdded(const Stream &before, const Output &o, const std::vector<size_t> &at)
    {
        if (o.tokens.size() != before.size())
            return false;
        for (size_t i = 0; i < before.size(); ++i)
        {
            bool listed = false;
            for (size_t k : at)
                listed = listed || k == i;
            const uint32_t want = listed ? (before[i] | kSat) : before[i];
            if (o.tokens[i] != want)
                return false;
        }
        return true;
    }

    bool censusSaturated(const Output &o, const char *name)
    {
        const Direct3d9::HdrShaderCensus::Info info = Direct3d9::HdrShaderCensus::analyse(o.tokens.data(), o.tokens.size());
        const std::string bound = Direct3d9::HdrShaderCensus::bound(info);
        const bool ok = info.valid && info.rgbSaturated && bound == "sat" && (info.flowControl || info.rgbMaxUnknownConstants <= 1.0);
        if (!ok)
            std::printf("  %s: census of the variant: %s\n", name, Direct3d9::HdrShaderCensus::describe(info).c_str());
        return ok;
    }
}

int main()
{
    std::printf("dxv_hdr23_saturate: the saturated variants of pixel programs (PixelSaturateRewriter.h) and the per-draw rule\n");

    // ---- ps_2_0: texld r0, t0, s0 / mul r0, r0, c0 / mov oC0, r0 ----
    {
        const Stream s = { 0xffff0200, op2(0x1f, 2), 0x80000000, dst(T, 0, 0x3), op2(0x1f, 2), 0x90000000, dst(S, 0),
                           op2(0x42, 3), dst(R, 0), src(T, 0), src(S, 0),
                           op2(0x05, 3), dst(R, 0), src(R, 0), src(C, 0),
                           op2(0x01, 2), dst(OC, 0), src(R, 0), 0x0000ffff };
        const Output o = run(s);
        check(o.result == Result::Rewritten && o.saturatedWrites == 1 && !o.appended, "ps_2_0: one write of oC0 saturated (" + o.why + ")");
        check(onlySatAdded(s, o, { 16 }), "ps_2_0: only the oC0 destination changed (the temporaries' writes stay)");
        check(censusSaturated(o, "ps_2_0"), "ps_2_0: the census reads the variant as saturated");
        const Direct3d9::HdrShaderCensus::Info original = Direct3d9::HdrShaderCensus::analyse(s.data(), s.size());
        check(original.valid && !original.rgbSaturated, "ps_2_0: the original is not saturated");
    }
    // ---- ps_2_0 with two writes of oC0, a comment and a def ----
    {
        const Stream s = { 0xffff0200, 0x0002fffe, 0x12345678, 0x9abcdef0,
                           op2(0x51, 5), dst(C, 4), bits(1.5f), bits(-2.0f), bits(0.0f), bits(1.0f),
                           op2(0x01, 2), dst(OC, 0, 0x7), src(C, 4),
                           op2(0x01, 2), dst(OC, 0, 0x8), src(C, 0), 0x0000ffff };
        const Output o = run(s);
        check(o.result == Result::Rewritten && o.saturatedWrites == 2, "ps_2_0: both writes of oC0 (rgb, a) saturated");
        check(onlySatAdded(s, o, { 11, 14 }), "ps_2_0: the comment and the def literals pass through");
        check(censusSaturated(o, "ps_2_0 two writes"), "ps_2_0 two writes: the census reads the variant as saturated");
    }
    // ---- already saturated ----
    {
        const Stream s = { 0xffff0200, op2(0x01, 2), dst(OC, 0) | kSat, src(V, 0), 0x0000ffff };
        const Output o = run(s);
        check(o.result == Result::AlreadySaturated && o.tokens.empty(), "ps_2_0 mov_sat oC0: already saturated, no variant");
        const Stream s1 = { 0xffff0101, 0x00000005, dst(R, 0) | kSat, src(T, 0), src(V, 0), 0x0000ffff };
        check(run(s1).result == Result::AlreadySaturated, "ps_1_1 mul_sat r0: already saturated");
    }
    // ---- ps_3_0 with if / else ----
    {
        const Stream s = { 0xffff0300, op2(0x28, 1), src(14 /* bool constant b */, 0),
                           op2(0x01, 2), dst(OC, 0), src(C, 0),
                           op2(0x2a, 0),
                           op2(0x01, 2), dst(OC, 0), src(C, 1),
                           op2(0x2b, 0), 0x0000ffff };
        const Output o = run(s);
        check(o.result == Result::Rewritten && o.saturatedWrites == 2, "ps_3_0: the writes of oC0 in both branches saturated");
        check(onlySatAdded(s, o, { 4, 8 }), "ps_3_0: only the two oC0 destinations changed");
        check(censusSaturated(o, "ps_3_0 if/else"), "ps_3_0 if/else: the census reads the variant as saturated");
    }
    // ---- ps_1_1: tex t0 / mul r0, t0, v0 / add r0.rgb, r0, c0 + mov r0.a, t0 (co-issued) ----
    {
        const Stream s = { 0xffff0101, 0x00000042, dst(T, 0),
                           0x00000005, dst(R, 0), src(T, 0), src(V, 0),
                           0x00000002, dst(R, 0, 0x7), src(R, 0), src(C, 0),
                           0x40000001, dst(R, 0, 0x8), src(T, 0), 0x0000ffff };
        const Output o = run(s);
        check(o.result == Result::Rewritten && o.saturatedWrites == 2 && !o.appended, "ps_1_1: the last writes of rgb and of a saturated (" + o.why + ")");
        check(onlySatAdded(s, o, { 8, 12 }), "ps_1_1: the intermediate mul r0 stays unsaturated");
        check(censusSaturated(o, "ps_1_1"), "ps_1_1: the census reads the variant as saturated");
    }
    // ---- ps_1_1: mul_x2 r0, t0, v0 (writes up to 2) ----
    {
        const Stream s = { 0xffff0101, 0x00000042, dst(T, 0), 0x00000005, dst(R, 0) | (1u << 24), src(T, 0), src(V, 0), 0x0000ffff };
        const Direct3d9::HdrShaderCensus::Info before = Direct3d9::HdrShaderCensus::analyse(s.data(), s.size());
        check(before.valid && before.rgbMaxUnknownConstants > 1.0, "ps_1_1 mul_x2: the census says above 1 before");
        const Output o = run(s);
        check(o.result == Result::Rewritten && onlySatAdded(s, o, { 4 }), "ps_1_1 mul_x2: _sat added to the shifted write");
        check(censusSaturated(o, "ps_1_1 mul_x2"), "ps_1_1 mul_x2: within 1 after");
    }
    // ---- ps_1_4: texld r0, t0 as the last writer: mov_sat r0, r0 appended ----
    {
        const Stream s = { 0xffff0104, 0x00000005, dst(R, 1), src(V, 0), src(C, 0),
                           0x0000fffd,                                          // phase
                           0x00000042, dst(R, 0), src(T, 0), 0x0000ffff };
        const Output o = run(s);
        check(o.result == Result::Rewritten && o.appended && o.tokens.size() == s.size() + 3, "ps_1_4 texld r0 last: mov_sat r0, r0 appended");
        bool prefix = o.tokens.size() == s.size() + 3;
        for (size_t i = 0; prefix && i + 1 < s.size(); ++i)
            prefix = o.tokens[i] == s[i];
        check(prefix, "ps_1_4: the original instructions unchanged before the appended one");
        check(o.tokens.size() >= 4 && o.tokens[o.tokens.size() - 4] == 0x00000001 && o.tokens[o.tokens.size() - 3] == (dst(R, 0) | kSat) &&
                  o.tokens[o.tokens.size() - 2] == src(R, 0) && o.tokens.back() == 0x0000ffff,
              "ps_1_4: the appended tokens are mov_sat r0, r0 and the end token follows");
        check(censusSaturated(o, "ps_1_4 appended"), "ps_1_4 appended: the census reads the variant as saturated");
    }
    // ---- ps_1_1 def with negative literals (bit 31 set) ----
    {
        const Stream s = { 0xffff0101, 0x00000051, dst(C, 0), bits(-1.0f), bits(-0.5f), bits(2.0f), bits(-3.0f),
                           0x00000002, dst(R, 0), src(V, 0), src(C, 0), 0x0000ffff };
        const Output o = run(s);
        check(o.result == Result::Rewritten && onlySatAdded(s, o, { 8 }), "ps_1_1 def with negative literals: parsed, the add saturated");
    }
    // ---- refused ----
    {
        const Stream vs = { 0xfffe0200, op2(0x01, 2), dst(R, 0), src(V, 0), 0x0000ffff };
        check(run(vs).result == Result::NotAPixelShader, "a vertex shader: refused");
        const Stream noEnd = { 0xffff0200, op2(0x01, 2), dst(OC, 0), src(C, 0) };
        check(run(noEnd).result == Result::Unparsed, "no end token: refused");
        const Stream stray = { 0xffff0200, src(C, 0), 0x0000ffff };
        check(run(stray).result == Result::Unparsed, "a parameter where an instruction belongs: refused");
        const Stream noOutput = { 0xffff0200, op2(0x01, 2), dst(R, 0), src(C, 0), 0x0000ffff };
        check(run(noOutput).result == Result::Unparsed, "no write of the output: refused");
        const Stream past = { 0xffff0200, op2(0x01, 5), dst(OC, 0), 0x0000ffff };
        check(run(past).result == Result::Unparsed, "an instruction running past the stream: refused");
        check(rewrite(nullptr, 0).result == Result::NotAPixelShader, "no stream: refused");
    }

    // ---- the rule ----
    {
        DrawFacts f;
        f.hasProgram = false;
        f.phase = Phase::Ui;
        check(!saturateDraw(f), "fixed function: never");
        f.hasProgram = true;
        f.canExceed = false;
        check(!saturateDraw(f), "a bounded program: never");
        f.canExceed = true;
        check(saturateDraw(f), "the UI phase: saturated");
        f.alphaBlend = true;
        f.destBlend = 2;
        check(saturateDraw(f), "the UI phase, additive: saturated too");
        f = DrawFacts();
        f.hasProgram = true;
        check(!saturateDraw(f), "the scene, by default: kept (hdr-measure.md section 5)");
        f.sceneClamp = true;
        check(saturateDraw(f), "the scene with SWG_HDR_SCENE_CLAMP: an opaque draw saturated");
        f.alphaBlend = true;
        f.destBlend = 2;
        f.blendOp = 1;
        check(!saturateDraw(f) && addsLight(f), "SWG_HDR_SCENE_CLAMP: ALPHABLEND, DESTBLEND ONE, BLENDOP ADD adds light: kept");
        f.blendOp = 5;
        check(!saturateDraw(f), "SWG_HDR_SCENE_CLAMP: BLENDOP MAX adds light: kept");
        f.blendOp = 2;
        check(saturateDraw(f) && !addsLight(f), "SWG_HDR_SCENE_CLAMP: BLENDOP SUBTRACT: saturated");
        f.blendOp = 1;
        f.alphaBlend = false;
        check(saturateDraw(f), "SWG_HDR_SCENE_CLAMP: DESTBLEND ONE with blending off adds nothing: saturated");
        f.destBlend = 6;
        f.alphaBlend = true;
        check(saturateDraw(f), "SWG_HDR_SCENE_CLAMP: a translucent blend (INVSRCALPHA): saturated");
        f.bloomComposite = true;
        check(!saturateDraw(f), "SWG_HDR_SCENE_CLAMP: the bloom's composite: kept");
        check(isBloomComposite("shader/2d_bloom.psh") && isBloomComposite("2D_BLOOM.PSH") && isBloomComposite("a\\b\\2d_bloom.psh"),
              "isBloomComposite by file name, any directory and case");
        check(!isBloomComposite("x2d_bloom.psh") && !isBloomComposite("2d_bloom.psh.bak") && !isBloomComposite(nullptr) && !isBloomComposite(""),
              "isBloomComposite: other names");
    }

    std::printf("dxv_hdr23_saturate: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
