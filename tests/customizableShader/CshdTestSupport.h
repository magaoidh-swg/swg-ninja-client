// CshdTestSupport.h -- byte builders for CSHD / SSHT images and the palette files used by the customizable shader and texture renderer tests.
// The layouts are written from the file formats themselves (CSHD, SSHT, .pal), NOT from the code under test.
#ifndef SWG_TESTS_CUSTOMIZABLESHADER_SUPPORT_H
#define SWG_TESTS_CUSTOMIZABLESHADER_SUPPORT_H

#include "../clientShader/ShaderIffBuilders.h"

#include "Colors.h"
#include "StaticShader.h"

#include <cmath>

namespace cshdtest
{
    using namespace shd;

    const Tag MAIN = TAG_STR("MAIN");

    // ---- builders ---------------------------------------------------------------------------------------------------------------------
    inline Bytes paletteFile(const std::vector<std::vector<uint8_t>> &rgb)
    {
        // RIFF 'PAL ' file: 'RIFF' u32 (chunk + 12) 'PAL ' 'data' u32 (entries * 4 + 4) u8 0 u8 3 u16 count, then R,G,B,flags per entry
        const uint32_t count = static_cast<uint32_t>(rgb.size());
        IffWriter w;
        w.putBytes(Bytes{ 'R', 'I', 'F', 'F' }).put32(count * 4 + 4 + 12).putBytes(Bytes{ 'P', 'A', 'L', ' ', 'd', 'a', 't', 'a' }).put32(count * 4 + 4);
        w.put8(0).put8(3).put8(count & 0xff).put8(count >> 8);
        for (size_t i = 0; i < rgb.size(); ++i)
            w.put8(rgb[i][0]).put8(rgb[i][1]).put8(rgb[i][2]).put8(0);
        return w.bytes();
    }

    inline Bytes materialsForm(const std::vector<std::pair<uint32_t, float>> &mats)
    {
        std::vector<Bytes> kids;
        for (size_t i = 0; i < mats.size(); ++i)
        {
            IffWriter t; t.put32(mats[i].first);
            kids.push_back(chunk("TAG ", t));
            IffWriter m;
            for (int c = 0; c < 16; ++c) m.putFloat(mats[i].second + 0.01f * static_cast<float>(c));
            m.putFloat(mats[i].second * 10.f);
            kids.push_back(chunk("MATL", m));
        }
        return form("MATS", { form("0000", kids) });
    }
    inline Bytes textureForm(uint32_t tag, const char *name)
    {
        IffWriter d;
        d.put32(tag).put8(0);
        d.put8(1).put8(2).put8(3).put8(2).put8(3).put8(1);
        std::vector<Bytes> kids = { chunk("DATA", d), nameChunk(name) };
        return form("TXM ", { form("0001", kids) });
    }
    inline Bytes tfnsForm(const std::vector<std::pair<uint32_t, uint32_t>> &v)
    {
        IffWriter w; for (size_t i = 0; i < v.size(); ++i) w.put32(v[i].first).put32(v[i].second);
        return form("TFNS", { chunk("0000", w) });
    }
    inline Bytes baseEffect()
    {
        PassSpec p = simplePass(9);
        p.material = TAG_STR("MT00"); p.tf = TAG_STR("TF00"); p.tf2 = TAG_STR("TF01"); p.scroll = TAG_STR("SCR0"); p.alphaRef = TAG_STR("A128"); p.stencilRef = TAG_STR("SRF0");
        p.stages[0].texture = TAG_STR("TXA0"); p.stages[0].tcs = TAG_STR("TCA0");
        StageSpec s2; s2.texture = TAG_STR("TXB0"); s2.tcs = TAG_STR("TCA0");
        p.stages.push_back(s2);
        return effectForm(1, { implForm(7, { passForm(p) }, MAIN, { 0x200 }, {}) });
    }
    // SSHT 0001: effect, material MT00, textures TXA0 / TXB0, texture factor TF00 / TF01
    inline Bytes baseSsht()
    {
        return form("SSHT", { form("0001", { baseEffect(), materialsForm({ { TAG_STR("MT00"), 0.5f } }),
                                              form("TXMS", { textureForm(TAG_STR("TXA0"), "texture/base_a.dds"), textureForm(TAG_STR("TXB0"), "texture/base_b.dds") }),
                                              tfnsForm({ { TAG_STR("TF00"), 0x80ff8040u }, { TAG_STR("TF01"), 0x01020304u } }) }) });
    }

    inline Bytes colorOp(const char *chunkTag, int version, const char *variable, bool isPrivate, const char *palette, int defaultIndex)
    {
        IffWriter w;
        w.putString(variable);
        if (version == 1) w.put8(isPrivate ? 1 : 0);
        w.putString(palette).put32(static_cast<uint32_t>(defaultIndex));
        return chunk(chunkTag, w);
    }
    inline Bytes entr(uint32_t materialTag, const std::vector<Bytes> &ops)
    {
        IffWriter info; info.put32(materialTag);
        std::vector<Bytes> kids = { chunk("INFO", info) };
        kids.insert(kids.end(), ops.begin(), ops.end());
        return form("ENTR", kids);
    }
    inline Bytes tx1d(uint32_t tag, int base, int count, const char *variable, bool isPrivate, int defaultIndex)
    {
        IffWriter w;
        w.put32(tag).put8(static_cast<uint32_t>(base)).put8(static_cast<uint32_t>(base) >> 8).put8(static_cast<uint32_t>(count)).put8(static_cast<uint32_t>(count) >> 8);
        w.putString(variable).put8(isPrivate ? 1 : 0).put8(static_cast<uint32_t>(defaultIndex)).put8(static_cast<uint32_t>(defaultIndex) >> 8);
        return chunk("TX1D", w);
    }
    inline Bytes txtr(const std::vector<std::string> &names, const std::vector<Bytes> &ops)
    {
        IffWriter d;
        d.put8(static_cast<uint32_t>(names.size())).put8(static_cast<uint32_t>(names.size()) >> 8);
        for (size_t i = 0; i < names.size(); ++i) d.putString(names[i].c_str());
        return form("TXTR", { chunk("DATA", d), form("CUST", ops) });
    }
    inline Bytes tfacOp(const char *variable, bool isPrivate, uint32_t tag, const char *palette, int defaultIndex)
    {
        IffWriter w;
        w.putString(variable).put8(isPrivate ? 1 : 0).put32(tag).putString(palette).put32(static_cast<uint32_t>(defaultIndex));
        return chunk("PAL ", w);
    }

    // The shader used by most tests (CSHD 0001):
    //   variables in submission order: 0 ambient_var private palette(body.pal) def 1 | 1 diffuse_var shared palette def 2 | 2 diffuse_var private palette def 0
    //   | 3 tex_var shared ranged [0,3) def 1 | 4 tex2_var private ranged [0,2) def 0 | 5 unused_var shared ranged [0,4) def 3 | 6 tf_var shared palette(tf.pal) def 1
    inline Bytes standardCshd(int version = 1)
    {
        std::vector<Bytes> kids;
        kids.push_back(baseSsht());
        if (version == 1)
        {
            kids.push_back(form("MATR", { entr(TAG_STR("MT00"), { colorOp("AMCL", 1, "ambient_var", true, "palette/body.pal", 1), colorOp("DFCL", 1, "diffuse_var", false, "palette/body.pal", 2) }),
                                          entr(TAG_STR("MTUN"), { colorOp("AMCL", 1, "ambient_var", true, "palette/body.pal", 1), colorOp("DFCL", 1, "diffuse_var", true, "palette/body.pal", 0) }) }));
            kids.push_back(txtr({ "texture/p0.dds", "texture/p1.dds", "texture/p2.dds", "texture/q0.dds", "texture/q1.dds" },
                                { tx1d(TAG_STR("TXA0"), 0, 3, "tex_var", false, 1), tx1d(TAG_STR("TXB0"), 3, 2, "tex2_var", true, 0), tx1d(TAG_STR("TXNO"), 0, 4, "unused_var", false, 3) }));
            kids.push_back(form("TFAC", { tfacOp("tf_var", false, TAG_STR("TF00"), "palette/tf.pal", 1) }));
        }
        else
        {
            kids.push_back(form("MATR", { entr(TAG_STR("MT00"), { colorOp("AMCL", 0, "ambient_var", true, "palette/body.pal", 1), colorOp("DFCL", 0, "diffuse_var", true, "palette/body.pal", 2) }) }));
            kids.push_back(txtr({ "texture/p0.dds", "texture/p1.dds", "texture/p2.dds" }, { tx1d(TAG_STR("TXA0"), 0, 3, "tex_var", false, 1) }));
            kids.push_back(form("TFAC", { tfacOp("ignored_var", false, TAG_STR("TF00"), "palette/tf.pal", 1) }));      // 0000 skips the contents
        }
        return form("CSHD", { form(version == 1 ? "0001" : "0000", kids) });
    }

    const std::vector<std::vector<uint8_t>> bodyPalette = { { 10, 20, 30 }, { 40, 50, 60 }, { 70, 80, 90 }, { 200, 100, 50 } };
    const std::vector<std::vector<uint8_t>> tfPalette = { { 255, 0, 0 }, { 0, 255, 0 }, { 0, 0, 255 } };

    inline bool nearFloat(float a, float b) { return std::fabs(a - b) < 1e-5f; }
    inline bool colorIs(const VectorArgb &c, const std::vector<uint8_t> &rgb)
    {
        return nearFloat(c.a, 1.0f) && nearFloat(c.r, static_cast<float>(rgb[0]) / 255.0f) && nearFloat(c.g, static_cast<float>(rgb[1]) / 255.0f) && nearFloat(c.b, static_cast<float>(rgb[2]) / 255.0f);
    }
    inline uint32_t argbOf(const std::vector<uint8_t> &rgb) { return 0xff000000u | (static_cast<uint32_t>(rgb[0]) << 16) | (static_cast<uint32_t>(rgb[1]) << 8) | rgb[2]; }

    inline std::string textureNameOf(const StaticShader &s, Tag tag)
    {
        const Texture *t = nullptr;
        if (!s.getTexture(tag, t) || !t) return "-";
        const char *n = ShaderHost::placeholderTextureName(t);
        return n ? n : "?";
    }

}

#endif
