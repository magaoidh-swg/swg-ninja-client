// AppearanceSummary.cpp -- see AppearanceSummary.h.
#include "AppearanceSummary.h"
#include "DetailAppearanceTemplate.h"
#include "MeshAppearanceTemplate.h"
#include "ShaderTemplate.h"
#include "TextureAndProgram.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <set>

namespace swg_empirical {

namespace
{
    std::string f9(float f)
    {
        char b[64];
        snprintf(b, sizeof b, "%.9g", (double)f);
        return b;
    }

    std::string join(const std::vector<std::string> &v, const char *sep = ",")
    {
        std::string r;
        for (size_t i = 0; i < v.size(); ++i)
        {
            if (i) r += sep;
            r += v[i];
        }
        return r;
    }

    std::string refsOf(const ShaderTemplate &s)
    {
        std::vector<std::string> tex, shd, eff;
        s.collectReferences(tex, shd, eff);
        std::set<std::string> all;
        for (const auto &t : tex) all.insert("texture:" + t);
        for (const auto &t : shd) all.insert("shader:" + t);
        for (const auto &t : eff) all.insert("effect:" + t);
        return join(std::vector<std::string>(all.begin(), all.end()));
    }

    std::string shaderSummary(const std::vector<uint8_t> &b)
    {
        auto s = ShaderTemplate::loadFile(b);
        static const char *names[] = {"static", "customizable", "switch", "textureSwitch", "opst"};
        return std::string("sht kind=") + names[s->kind] + " v=" + std::to_string(s->version) + " refs=" + refsOf(*s);
    }

    bool rootIs(const std::vector<uint8_t> &b, const char *tag) { return b.size() >= 12 && std::memcmp(&b[8], tag, 4) == 0; }
}

std::string canonicalSummary(const std::string &ext, const std::vector<uint8_t> &bytes)
{
    if (ext == ".apt")
        return "apt target=" + loadAppearanceRedirectorFile(bytes).targetName;
    if (ext == ".msh")
    {
        if (rootIs(bytes, "SSHT")) return "shader-as-msh " + shaderSummary(bytes);
        MeshAppearanceTemplate m = MeshAppearanceTemplate::loadFile(bytes);
        int prims = 0;
        long long verts = 0, indices = 0;
        std::set<std::string> fmts, refs;
        for (const auto &sh : m.shaderPrimitiveSet.shaders)
        {
            std::vector<std::string> tex, shd, eff;
            if (sh.shader.isInline()) sh.shader.inlineTemplate->collectReferences(tex, shd, eff);
            else shd.push_back(ApprIff::normalizePath(sh.shader.name));
            for (const auto &t : tex) refs.insert("texture:" + t);
            for (const auto &t : shd) refs.insert("shader:" + t);
            for (const auto &t : eff) refs.insert("effect:" + t);
            for (const auto &p : sh.primitives)
            {
                ++prims;
                verts += p.vertexBuffer.numberOfVertices;
                indices += (long long)p.indices.size();
                char b[16];
                snprintf(b, sizeof b, "%08x", p.vertexBuffer.format.flags);
                fmts.insert(b);
            }
        }
        AxialBox box;
        std::string bb = "none";
        if (m.computeVertexBounds(box))
            bb = f9(box.getMin().x) + "," + f9(box.getMin().y) + "," + f9(box.getMin().z) + "," + f9(box.getMax().x) + "," + f9(box.getMax().y) + "," + f9(box.getMax().z);
        return "mesh v=" + std::to_string(m.version) + " shaders=" + std::to_string(m.shaderPrimitiveSet.shaders.size()) + " prims=" + std::to_string(prims) +
               " verts=" + std::to_string(verts) + " indices=" + std::to_string(indices) + " bbox=" + bb +
               " refs=" + join(std::vector<std::string>(refs.begin(), refs.end())) + " fmts=" + join(std::vector<std::string>(fmts.begin(), fmts.end()));
    }
    if (ext == ".lod")
    {
        DetailAppearanceTemplate d = DetailAppearanceTemplate::loadFile(bytes);
        std::vector<std::string> c;
        for (const auto &ch : d.children) c.push_back(ch.appearanceName + ":" + f9(ch.nearDistance) + ":" + f9(ch.farDistance));
        return "lod v=" + std::to_string(d.version) + " children=" + join(c, ";");
    }
    if (ext == ".cmp")
    {
        ComponentAppearanceTemplate d = ComponentAppearanceTemplate::loadFile(bytes);
        std::vector<std::string> c;
        for (const auto &p : d.components) c.push_back(p.appearanceName);
        return "cmp v=" + std::to_string(d.version) + " parts=" + join(c, ";");
    }
    if (ext == ".sht")
        return shaderSummary(bytes);
    if (ext == ".eft")
    {
        ShaderEffect e = loadEffectFile(bytes);
        std::vector<std::string> passes;
        std::set<std::string> progs;
        for (const auto &im : e.implementations)
        {
            passes.push_back(std::to_string(im.passes.size()));
            for (const auto &p : im.passes)
            {
                if (!p.vertexShaderName.empty()) progs.insert(p.vertexShaderName);
                if (p.hasPixelShader) progs.insert(p.pixelShader.programName);
            }
        }
        return "eft v=" + std::to_string(e.version) + " impls=" + std::to_string(e.implementations.size()) + " passes=" + join(passes) +
               " programs=" + join(std::vector<std::string>(progs.begin(), progs.end()));
    }
    if (ext == ".dds")
    {
        if (!(bytes.size() >= 4 && std::memcmp(bytes.data(), "DDS ", 4) == 0))
            return "shader-as-dds " + shaderSummary(bytes);
        DdsInfo i = DdsInfo::parse(bytes.data(), bytes.size());
        std::string fmt = (i.pixelFormatFlags & 0x4) ? std::string(i.formatName()) : "RGB" + std::to_string(i.bitsPerPixel);
        return "dds " + std::to_string(i.width) + "x" + std::to_string(i.height) + "x" + std::to_string(i.depth) + " mips=" + std::to_string(i.mipLevels) +
               " fmt=" + fmt + " cube=" + (i.isCubeMap ? "1" : "0") + " vol=" + (i.isVolume ? "1" : "0") +
               " data=" + std::to_string(i.dataSize) + " expected=" + std::to_string(i.expectedDataSize);
    }
    if (ext == ".psh")
    {
        PixelShaderProgram p = PixelShaderProgram::loadFile(bytes);
        return "psh src=" + std::to_string(p.source.size()) + " exe=" + std::to_string(p.executable.size()) + " hlsl=" + (p.sourceIsHlsl() ? "1" : "0");
    }
    if (ext == ".vsh")
    {
        VertexShaderProgram v = VertexShaderProgram::loadFile(bytes);
        return "vsh first=" + v.firstLine() + " bytes=" + std::to_string(bytes.size());
    }
    throw AppearanceError("no appearance parser for extension " + ext);
}

} // namespace swg_empirical