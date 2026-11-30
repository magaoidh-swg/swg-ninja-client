// ShaderIffBuilders.h -- writers for the shader / effect / implementation IFF images used by shader_unit_test.cpp.
// The byte layouts follow the shipped files themselves, not the code under test.
#ifndef SWG_TESTS_CLIENTSHADER_BUILDERS_H
#define SWG_TESTS_CLIENTSHADER_BUILDERS_H

#include "ShaderTestSupport.h"

namespace shd
{
    typedef std::vector<uint8_t> Bytes;

    struct FfpSpec
    {
        bool lighting = true, specular = false, colorVertex = true;
        uint32_t materialTag = TAG_STR("MATL");     // stored by the old inline record and by PFFP 0000 only
        int ambient = 1, diffuse = 2, specularSource = 0, emissive = 1;
    };
    struct StageSpec { uint32_t texture = TAG_STR("MAIN"), tcs = TAG_STR("CS00"); int colorOp = 4, alphaOp = 1, gen = 2; };
    struct PassSpec
    {
        int version = 9;
        int shade = 1, fog = 2; bool dither = true, zEnable = true, zWrite = false; int zCompare = 5;
        bool blend = true; int blendOp = 1, blendSrc = 4, blendDst = 5;
        bool alphaTest = true; uint32_t alphaRef = TAG_STR("A128"); int alphaFunc = 6;
        uint8_t writeEnable = 7;
        uint32_t tf = TAG_STR("TF00"), tf2 = TAG_STR("TF01"), scroll = TAG_STR("SCR0");
        bool stencil = true, stencilTwoSided = true; uint32_t stencilRef = TAG_STR("SRF0");
        int sCmp = 2, sPass = 3, sZFail = 4, sFail = 5, cCmp = 6, cPass = 7, cZFail = 1, cFail = 2;
        uint32_t stencilWriteMask = 0x12345678u, stencilMask = 0x0f0f0f0fu;
        uint32_t material = TAG_STR("MAT0");
        FfpSpec ffp;
        bool useVertexShader = false; std::string vertexShader = "vertex_program/test.vsh";
        std::string pixelProgram; std::vector<std::pair<int, uint32_t>> samplers;   // pixelProgram set (0005+): FORM PPSH instead of stages
        std::vector<StageSpec> stages;
        bool oldPixelShaderFlag = false;        // PASS 0002..0004 leading flag byte (set: the retail loader creates no stages)
        int stageVersion = 1;                   // STAG 0000 or 0001
    };

    inline Bytes stageForm(const StageSpec &s, int version)
    {
        IffWriter x;
        x.put8(static_cast<uint32_t>(s.colorOp));
        x.put8(3).put8(0).put8(1);          // color arg0 = temp, complement 0, alpha replicate 1
        x.put8(0).put8(1).put8(0);          // color arg1 = current, complement 1
        x.put8(4).put8(0).put8(1);          // color arg2 = texture, replicate 1
        x.put8(static_cast<uint32_t>(s.alphaOp));
        x.put8(3).put8(1);                  // alpha arg0 = temp, complement 1
        x.put8(0).put8(0);                  // alpha arg1 = current
        x.put8(4).put8(1);                  // alpha arg2 = texture, complement 1
        x.put8(1);                          // result argument = diffuse
        x.put32(s.texture).put32(s.tcs);
        if (version == 0)
            x.put8(1).put8(2).put8(0).put8(3).put8(4).put8(2);    // address U, V, W; mip, min, mag filter
        x.put8(static_cast<uint32_t>(s.gen));
        return form("STAG", { chunk(version == 0 ? "0000" : "0001", x) });
    }

    inline Bytes oldFfpBytes(const FfpSpec &f)
    {
        IffWriter w;
        w.put8(f.lighting).put8(f.specular).put8(f.colorVertex).put32(f.materialTag)
         .put8(static_cast<uint32_t>(f.ambient)).put8(static_cast<uint32_t>(f.diffuse)).put8(static_cast<uint32_t>(f.specularSource)).put8(static_cast<uint32_t>(f.emissive));
        return w.bytes();
    }

    inline Bytes passForm(const PassSpec &p)
    {
        const int v = p.version;
        IffWriter d;
        if (v >= 2 && v <= 4) d.put8(p.oldPixelShaderFlag);
        d.put8(static_cast<uint32_t>(p.pixelProgram.empty() ? p.stages.size() : 0));
        if (v == 1) d.put32(0);                                  // old pixel shader tag
        d.put8(static_cast<uint32_t>(p.shade));
        if (v >= 2) d.put8(static_cast<uint32_t>(p.fog));
        d.put8(p.dither).put8(p.zEnable).put8(p.zWrite).put8(static_cast<uint32_t>(p.zCompare));
        d.put8(p.blend).put8(static_cast<uint32_t>(p.blendOp)).put8(static_cast<uint32_t>(p.blendSrc)).put8(static_cast<uint32_t>(p.blendDst));
        d.put8(p.alphaTest).put32(p.alphaRef).put8(static_cast<uint32_t>(p.alphaFunc)).put8(p.writeEnable).put32(p.tf);
        if (v >= 7) d.put32(p.tf2);
        if (v >= 8) d.put32(p.scroll);
        if (v <= 3) d.putBytes(oldFfpBytes(p.ffp));
        d.put8(p.stencil);
        if (v >= 9) d.put8(p.stencilTwoSided);
        d.put32(p.stencilRef).put8(static_cast<uint32_t>(p.sCmp)).put8(static_cast<uint32_t>(p.sPass)).put8(static_cast<uint32_t>(p.sZFail)).put8(static_cast<uint32_t>(p.sFail));
        if (v >= 9) d.put8(static_cast<uint32_t>(p.cCmp)).put8(static_cast<uint32_t>(p.cPass)).put8(static_cast<uint32_t>(p.cZFail)).put8(static_cast<uint32_t>(p.cFail));
        d.put32(p.stencilWriteMask).put32(p.stencilMask);
        if (v >= 6) d.put32(p.material);
        if (v == 3) d.put32(0);                                  // unused vertex shader tag
        std::vector<Bytes> inner;
        inner.push_back(chunk("DATA", d));
        if (v >= 4)
        {
            if (p.useVertexShader)
            {
                IffWriter n; n.putString(p.vertexShader.c_str());
                inner.push_back(form("PVSH", { chunk("0000", n) }));
            }
            else if (v <= 5)
            {
                IffWriter f; f.putBytes(oldFfpBytes(p.ffp));
                inner.push_back(form("PFFP", { chunk("0000", f) }));
            }
            else
            {
                IffWriter f;
                f.put8(p.ffp.lighting).put8(p.ffp.specular).put8(p.ffp.colorVertex).put8(static_cast<uint32_t>(p.ffp.ambient)).put8(static_cast<uint32_t>(p.ffp.diffuse))
                 .put8(static_cast<uint32_t>(p.ffp.specularSource)).put8(static_cast<uint32_t>(p.ffp.emissive));
                inner.push_back(form("PFFP", { chunk("0001", f) }));
            }
        }
        if (!p.pixelProgram.empty() && v >= 5)
        {
            IffWriter dd; dd.put8(static_cast<uint32_t>(p.samplers.size())).putString(p.pixelProgram.c_str());
            std::vector<Bytes> ppsh = { chunk("DATA", dd) };
            for (size_t i = 0; i < p.samplers.size(); ++i)
            {
                IffWriter s; s.put8(static_cast<uint32_t>(p.samplers[i].first)).put32(p.samplers[i].second);
                ppsh.push_back(form("PTXM", { chunk("0002", s) }));
            }
            inner.push_back(form("PPSH", { form("0001", ppsh) }));
        }
        else if (!(p.oldPixelShaderFlag && v >= 2 && v <= 4))
        {
            for (size_t i = 0; i < p.stages.size(); ++i)
                inner.push_back(stageForm(p.stages[i], p.stageVersion));
        }
        static const char *const vt[] = {"0000", "0001", "0002", "0003", "0004", "0005", "0006", "0007", "0008", "0009"};
        return form("PASS", { form(vt[v], inner) });
    }

    inline Bytes implForm(int version, const std::vector<Bytes> &passes, uint32_t phase, const std::vector<int> &scap, const std::vector<uint32_t> &options,
                          bool casts = true, bool collidable = true)
    {
        std::vector<Bytes> inner;
        if (version >= 4)
        {
            IffWriter s; for (size_t i = 0; i < scap.size(); ++i) s.put32(static_cast<uint32_t>(scap[i]));
            inner.push_back(chunk("SCAP", s));
        }
        IffWriter o;
        for (size_t i = 0; i < options.size(); ++i) o.put32(options[i]);
        const bool hasOptions = version >= 3 && !options.empty();
        if (hasOptions && version >= 4)
            inner.push_back(chunk("OPTN", o));          // IMPL 0004+: SCAP, OPTN, DATA
        IffWriter d;
        d.put8(static_cast<uint32_t>(passes.size()));
        if (version == 1) d.put8(1);
        if (version >= 2) d.put32(phase);
        if (version >= 5) d.put8(casts).put8(collidable);
        inner.push_back(chunk("DATA", d));
        if (hasOptions && version == 3)
            inner.push_back(chunk("OPTN", o));          // IMPL 0003: DATA, OPTN
        for (size_t i = 0; i < passes.size(); ++i) inner.push_back(passes[i]);
        static const char *const vt[] = {"0000", "0001", "0002", "0003", "0004", "0005", "0006", "0007"};
        return form("IMPL", { form(vt[version], inner) });
    }

    inline Bytes effectForm(int version, const std::vector<Bytes> &impls, bool precalc = false)
    {
        IffWriter d; d.put8(static_cast<uint32_t>(impls.size()));
        if (version == 1) d.put8(precalc);
        std::vector<Bytes> inner = { chunk("DATA", d) };
        for (size_t i = 0; i < impls.size(); ++i) inner.push_back(impls[i]);
        return form("EFCT", { form(version == 0 ? "0000" : "0001", inner) });
    }

    inline PassSpec simplePass(int version)
    {
        PassSpec p;
        p.version = version;
        p.stages.push_back(StageSpec());
        return p;
    }
}

#endif
