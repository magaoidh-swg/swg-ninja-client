// dxv_hdr3a_census_test.cpp -- the HDR measurement's pixel program census of
// src/client/graphics/Direct3d9/HdrShaderCensus.h on hand-made token streams, no device.  Exit 0 pass, 1 fail.
//
// The streams are written here token by token from the D3D9 shader token format (the Direct3D 9 documentation): version 0xFFFF<major><minor>,
// instruction tokens (opcode, from ps_2_0 on the parameter count in bits 24..27), destination parameters (register type, number, write mask, result
// modifier _sat in bit 20, shift in bits 24..27), source parameters (swizzle, source modifier), def with four literals, comments, the end token.
#include "HdrShaderCensus.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

using namespace Direct3d9::HdrShaderCensus;

namespace
{
    int g_failures = 0, g_checks = 0;

    void check(bool ok, const std::string &what)
    {
        ++g_checks;
        if (!ok)
        {
            ++g_failures;
            std::printf("  FAIL: %s\n", what.c_str());
        }
    }

    enum : unsigned { TEMP = 0, INPUT = 1, CONST = 2, TEXTURE = 3, CONSTBOOL = 14, COLOROUT = 8, SAMPLER = 10 };

    uint32_t regBits(unsigned type) { return ((type & 7u) << 28) | ((type & 0x18u) << 8); }
    uint32_t dst(unsigned type, unsigned number, unsigned mask = 0xf, bool sat = false, unsigned shift = 0)
    {
        return 0x80000000u | regBits(type) | (mask << 16) | (sat ? (1u << 20) : 0u) | (shift << 24) | number;
    }
    uint32_t src(unsigned type, unsigned number, unsigned swizzle = 0xe4, unsigned modifier = 0)
    {
        return 0x80000000u | regBits(type) | (swizzle << 16) | (modifier << 24) | number;
    }
    uint32_t f2u(float f)
    {
        uint32_t u;
        std::memcpy(&u, &f, 4);
        return u;
    }

    struct Stream
    {
        std::vector<uint32_t> t;
        bool sm2;
        explicit Stream(uint32_t version) : t{ version }, sm2(((version >> 8) & 0xff) >= 2) {}
        Stream &op(uint32_t opcode, std::initializer_list<uint32_t> params)
        {
            t.push_back(opcode | (sm2 ? (static_cast<uint32_t>(params.size()) << 24) : 0u));
            t.insert(t.end(), params.begin(), params.end());
            return *this;
        }
        Stream &def(unsigned number, float x, float y, float z, float w)
        {
            t.push_back(0x51u | (sm2 ? (5u << 24) : 0u));
            t.push_back(dst(CONST, number));
            for (float f : { x, y, z, w })
                t.push_back(f2u(f));
            return *this;
        }
        Stream &comment(std::initializer_list<uint32_t> words)
        {
            t.push_back(0xfffeu | (static_cast<uint32_t>(words.size()) << 16));
            t.insert(t.end(), words.begin(), words.end());
            return *this;
        }
        Stream &dcl(uint32_t usage, uint32_t reg) { return op(0x1f, { usage, reg }); }
        std::vector<uint32_t> end()
        {
            std::vector<uint32_t> out = t;
            out.push_back(0x0000ffffu);
            return out;
        }
    };

    const uint32_t MOV = 0x01, ADD = 0x02, MUL = 0x05, MAD = 0x04, TEX = 0x42, IF = 0x28, ENDIF = 0x2b, LRP = 0x12;
    const double kInf = std::numeric_limits<double>::infinity();

    Info run(const char *name, const std::vector<uint32_t> &tokens)
    {
        const Info info = analyse(tokens.data(), tokens.size());
        std::printf("  %-44s %s\n", name, describe(info).c_str());
        return info;
    }

    void expect(const char *name, const Info &info, bool sat, double maxUnknown, double maxUnit, const char *klass)
    {
        check(info.valid, std::string(name) + ": parsed");
        check(info.rgbSaturated == sat, std::string(name) + ": rgb _sat " + (sat ? "expected" : "not expected"));
        check(info.rgbMaxUnknownConstants == maxUnknown, std::string(name) + ": largest rgb " + std::to_string(info.rgbMaxUnknownConstants) + ", expected " +
                                                             std::to_string(maxUnknown));
        check(info.rgbMaxUnitConstants == maxUnit, std::string(name) + ": largest rgb with constants in 0..1 " + std::to_string(info.rgbMaxUnitConstants) +
                                                       ", expected " + std::to_string(maxUnit));
        check(std::strcmp(bound(info), klass) == 0, std::string(name) + ": class '" + bound(info) + "', expected '" + klass + "'");
    }
}

int main()
{
    std::printf("dxv_hdr3a census: HdrShaderCensus on hand-made token streams\n");
    const uint32_t PS20 = 0xffff0200u, PS11 = 0xffff0101u, PS30 = 0xffff0300u;
    const uint32_t T0 = src(TEXTURE, 0), V0 = src(INPUT, 0);

    // 1. ps_2_0 writes a constant of 1.5: nothing clamps it
    {
        auto s = Stream(PS20).def(0, 1.5f, 1.5f, 1.5f, 1.0f).op(MOV, { dst(COLOROUT, 0), src(CONST, 0) }).end();
        expect("ps_2_0 mov oC0, c0 (1.5)", run("ps_2_0 mov oC0, c0 (1.5)", s), false, 1.5, 1.5, "can exceed");
    }
    // 2. the same with _sat
    {
        auto s = Stream(PS20).def(0, 1.5f, 1.5f, 1.5f, 1.0f).op(MOV, { dst(COLOROUT, 0, 0xf, true), src(CONST, 0) }).end();
        const Info i = run("ps_2_0 mov_sat oC0, c0", s);
        expect("ps_2_0 mov_sat oC0, c0", i, true, 1.0, 1.0, "sat");
        check(i.outputWrites == 1 && i.saturatedWrites == 1, "mov_sat: one write, saturated");
    }
    // 3. texture x vertex colour: bounded by its arithmetic
    {
        auto s = Stream(PS20)
                     .dcl(0x80000000u, dst(INPUT, 0))
                     .dcl(0x80000000u, dst(TEXTURE, 0))
                     .dcl(0x90000000u, dst(SAMPLER, 0))
                     .op(TEX, { dst(TEMP, 0), T0, src(SAMPLER, 0) })
                     .op(MUL, { dst(TEMP, 0), src(TEMP, 0), V0 })
                     .op(MOV, { dst(COLOROUT, 0), src(TEMP, 0) })
                     .end();
        expect("ps_2_0 texld * v0", run("ps_2_0 texld * v0", s), false, 1.0, 1.0, "bounded");
    }
    // 4. a texture added to itself: can reach 2
    {
        auto s = Stream(PS20)
                     .op(TEX, { dst(TEMP, 0), T0, src(SAMPLER, 0) })
                     .op(ADD, { dst(TEMP, 1), src(TEMP, 0), src(TEMP, 0) })
                     .op(MOV, { dst(COLOROUT, 0), src(TEMP, 1) })
                     .end();
        expect("ps_2_0 texld + texld", run("ps_2_0 texld + texld", s), false, 2.0, 2.0, "can exceed");
    }
    // 5. a texture times an undefined constant: unknown, bounded if the constant is in 0..1
    {
        auto s = Stream(PS20)
                     .op(TEX, { dst(TEMP, 0), T0, src(SAMPLER, 0) })
                     .op(MUL, { dst(TEMP, 0), src(TEMP, 0), src(CONST, 1) })
                     .op(MOV, { dst(COLOROUT, 0), src(TEMP, 0) })
                     .end();
        expect("ps_2_0 texld * c1 (not defined)", run("ps_2_0 texld * c1 (not defined)", s), false, kInf, 1.0, "bounded if constants <= 1");
    }
    // 6. ps_1_1 modulate2x: the shift doubles it
    {
        auto s = Stream(PS11).op(TEX, { dst(TEXTURE, 0) }).op(MUL, { dst(TEMP, 0, 0xf, false, 1), T0, V0 }).end();
        const Info i = run("ps_1_1 mul_x2 r0, t0, v0", s);
        expect("ps_1_1 mul_x2 r0, t0, v0", i, false, 2.0, 2.0, "can exceed");
        check(i.shiftOnOutput, "mul_x2: the shift on the output is seen");
    }
    // 7. ps_1_1 texture times an undefined constant: ps_1_x constants are within -1..1
    {
        auto s = Stream(PS11).op(TEX, { dst(TEXTURE, 0) }).op(MUL, { dst(TEMP, 0), T0, src(CONST, 0) }).end();
        expect("ps_1_1 mul r0, t0, c0", run("ps_1_1 mul r0, t0, c0", s), false, 1.0, 1.0, "bounded");
    }
    // 8. ps_1_1 add with a co-issued alpha write
    {
        auto s = Stream(PS11).op(TEX, { dst(TEXTURE, 0) }).op(ADD, { dst(TEMP, 0, 0x7), T0, V0 }).op(0x40000000u | MOV, { dst(TEMP, 0, 0x8), T0 }).end();
        const Info i = run("ps_1_1 add r0.rgb, t0, v0 + mov r0.a, t0", s);
        expect("ps_1_1 add r0.rgb + mov r0.a", i, false, 2.0, 2.0, "can exceed");
        check(i.outputWrites == 2 && i.rgbWritten, "co-issue: two writes of r0, rgb written");
    }
    // 9. ps_1_1 add_sat
    {
        auto s = Stream(PS11).op(TEX, { dst(TEXTURE, 0) }).op(ADD, { dst(TEMP, 0, 0xf, true), T0, V0 }).end();
        expect("ps_1_1 add_sat r0, t0, v0", run("ps_1_1 add_sat r0, t0, v0", s), true, 1.0, 1.0, "sat");
    }
    // 10. a _sat on an earlier temporary, then mov to the output: bounded through the move (not "sat": the output write has no _sat)
    {
        auto s = Stream(PS20)
                     .op(TEX, { dst(TEMP, 0), T0, src(SAMPLER, 0) })
                     .op(ADD, { dst(TEMP, 0, 0xf, true), src(TEMP, 0), src(TEMP, 0) })
                     .op(MOV, { dst(COLOROUT, 0), src(TEMP, 0) })
                     .end();
        expect("ps_2_0 add_sat r0; mov oC0, r0", run("ps_2_0 add_sat r0; mov oC0, r0", s), false, 1.0, 1.0, "bounded");
    }
    // 11. source modifiers: -c0 with c0 = -2; t0_bx2 (from a texture: -1..1)
    {
        auto s = Stream(PS20).def(0, -2.0f, -2.0f, -2.0f, 1.0f).op(MOV, { dst(COLOROUT, 0), src(CONST, 0, 0xe4, 1) }).end();
        expect("ps_2_0 mov oC0, -c0 (c0 = -2)", run("ps_2_0 mov oC0, -c0 (c0 = -2)", s), false, 2.0, 2.0, "can exceed");
        auto b = Stream(PS20).op(TEX, { dst(TEMP, 0), T0, src(SAMPLER, 0) }).op(MOV, { dst(COLOROUT, 0), src(TEMP, 0, 0xe4, 4) }).end();
        expect("ps_2_0 mov oC0, r0_bx2", run("ps_2_0 mov oC0, r0_bx2", b), false, 1.0, 1.0, "bounded");
    }
    // 12. lerp between two textures by a vertex colour: inside their hull; mad of texture * texture + v0: up to 2
    {
        auto s = Stream(PS11).op(TEX, { dst(TEXTURE, 0) }).op(TEX, { dst(TEXTURE, 1) }).op(LRP, { dst(TEMP, 0), V0, T0, src(TEXTURE, 1) }).end();
        expect("ps_1_1 lrp r0, v0, t0, t1", run("ps_1_1 lrp r0, v0, t0, t1", s), false, 1.0, 1.0, "bounded");
        auto m = Stream(PS11).op(TEX, { dst(TEXTURE, 0) }).op(TEX, { dst(TEXTURE, 1) }).op(MAD, { dst(TEMP, 0), T0, src(TEXTURE, 1), V0 }).end();
        expect("ps_1_1 mad r0, t0, t1, v0", run("ps_1_1 mad r0, t0, t1, v0", m), false, 2.0, 2.0, "can exceed");
    }
    // 13. ps_3_0 flow control: a write inside if/endif may or may not happen; only every write saturated counts
    {
        auto s = Stream(PS30)
                     .def(0, 0.5f, 0.5f, 0.5f, 1.0f)
                     .def(1, 3.0f, 3.0f, 3.0f, 1.0f)
                     .op(MOV, { dst(COLOROUT, 0, 0xf, true), src(CONST, 0) })
                     .op(IF, { src(CONSTBOOL, 0) })
                     .op(MOV, { dst(COLOROUT, 0), src(CONST, 1) })
                     .op(ENDIF, {})
                     .end();
        const Info i = run("ps_3_0 mov_sat oC0; if b0 mov oC0, 3; endif", s);
        expect("ps_3_0 flow control", i, false, 3.0, 3.0, "can exceed");
        check(i.flowControl, "ps_3_0: flow control seen");
        auto t = Stream(PS30)
                     .def(1, 3.0f, 3.0f, 3.0f, 1.0f)
                     .op(IF, { src(CONSTBOOL, 0) })
                     .op(MOV, { dst(COLOROUT, 0, 0xf, true), src(CONST, 1) })
                     .op(ENDIF, {})
                     .op(MOV, { dst(COLOROUT, 0, 0xf, true), src(CONST, 1) })
                     .end();
        expect("ps_3_0 every write _sat", run("ps_3_0 if mov_sat; endif; mov_sat", t), true, 1.0, 1.0, "sat");
    }
    // 14. comments are skipped; streams that are not pixel shaders or lack the end token are refused
    {
        auto s = Stream(PS20).comment({ 0x12345678u, 0x80000000u, 0xffffffffu }).def(0, 0.25f, 0.25f, 0.25f, 1.0f).op(MOV, { dst(COLOROUT, 0), src(CONST, 0) }).end();
        expect("ps_2_0 with a comment", run("ps_2_0 with a comment", s), false, 0.25, 0.25, "bounded");
        std::vector<uint32_t> vs = { 0xfffe0200u, 0x0000ffffu };
        check(!analyse(vs.data(), vs.size()).valid, "a vertex shader is not parsed");
        std::vector<uint32_t> cut = Stream(PS20).op(MOV, { dst(COLOROUT, 0), src(CONST, 0) }).t;
        check(!analyse(cut.data(), cut.size()).valid, "a stream without its end token is not parsed");
        check(std::strcmp(bound(Info()), "not parsed") == 0, "the class of an unparsed stream");
    }
    // 15. half floats
    {
        struct H { uint16_t h; float f; } cases[] = { { 0x0000, 0.0f }, { 0x3c00, 1.0f }, { 0xc000, -2.0f }, { 0x7bff, 65504.0f }, { 0x0001, 5.9604645e-8f },
                                                      { 0x0400, 6.1035156e-5f }, { 0x3555, 0.33325195f }, { 0x3e00, 1.5f } };
        for (const H &c : cases)
            check(halfToFloat(c.h) == c.f, "half " + std::to_string(c.h) + " -> " + std::to_string(halfToFloat(c.h)));
        check(std::isinf(halfToFloat(0x7c00)) && halfToFloat(0x7c00) > 0, "half +infinity");
        check(std::isnan(halfToFloat(0x7e00)), "half NaN");
    }
    std::printf("dxv_hdr3a census: %d of %d checks passed: %s\n", g_checks - g_failures, g_checks, g_failures ? "FAIL" : "PASS");
    return g_failures ? 1 : 0;
}
