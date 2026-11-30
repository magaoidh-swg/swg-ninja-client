// ShaderTemplate.cpp -- see ShaderTemplate.h.
#include "ShaderTemplate.h"

namespace swg_empirical {

using namespace ApprIff;

namespace
{
    const Tag TAG_NAME = TAG(N, A, M, E);
    const Tag TAG_DATA = TAG(D, A, T, A);
    const Tag TAG_EFCT = TAG(E, F, C, T);
    const Tag TAG_IMPL = TAG(I, M, P, L);
    const Tag TAG_PASS = TAG(P, A, S, S);
    const Tag TAG_STAG = TAG(S, T, A, G);
    const Tag TAG_PFFP = TAG(P, F, F, P);
    const Tag TAG_PVSH = TAG(P, V, S, H);
    const Tag TAG_PPSH = TAG(P, P, S, H);
    const Tag TAG_PTXM = TAG(P, T, X, M);
    const Tag TAG_SCAP = TAG(S, C, A, P);
    const Tag TAG_OPTN = TAG(O, P, T, N);
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_0001 = TAG_STR("0001");
    const Tag TAG_0002 = TAG_STR("0002");

    bool nextIsForm(Iff &iff, Tag t) { return !iff.atEndOfForm() && iff.isCurrentForm() && iff.getCurrentName() == t; }
    bool nextIsChunk(Iff &iff, Tag t) { return !iff.atEndOfForm() && !iff.isCurrentForm() && iff.getCurrentName() == t; }

    std::string readNameChunk(Iff &iff)
    {
        enterChunk(iff, TAG_NAME);
        std::string s = readString(iff);
        exitChunk(iff);
        return s;
    }

    // ------------------------------------------------------------------ pass pieces
    ShaderImplementationPassFixedFunctionPipeline loadPffp(Iff &iff)
    {
        ShaderImplementationPassFixedFunctionPipeline f;
        enterForm(iff, TAG_PFFP);
        if (iff.enterChunk(TAG_0000)) f.version = 0;
        else if (iff.enterChunk(TAG_0001)) f.version = 1;
        else throw AppearanceError("PFFP: unknown version chunk");
        f.lighting = iff.read_uint8() != 0;
        f.lightingSpecularEnable = iff.read_uint8() != 0;
        f.lightingColorVertex = iff.read_uint8() != 0;
        if (f.version == 0) f.deprecatedLightingMaterialTag = readTag(iff);
        f.ambientSource = iff.read_uint8();
        f.diffuseSource = iff.read_uint8();
        f.specularSource = iff.read_uint8();
        f.emissiveSource = iff.read_uint8();
        exitChunk(iff);
        exitForm(iff);
        return f;
    }

    ShaderImplementationPassStage loadStage(Iff &iff)
    {
        ShaderImplementationPassStage s;
        enterForm(iff, TAG_STAG);
        if (!iff.enterChunk(TAG_0000)) throw AppearanceError("STAG: only version 0000 occurs");
        s.version = 0;
        s.colorOperation = iff.read_uint8();
        for (int i = 0; i < 3; ++i)
        {
            s.colorArg[i].argument = iff.read_uint8();
            s.colorArg[i].complement = iff.read_uint8() != 0;
            s.colorArg[i].alphaReplicate = iff.read_uint8() != 0;
        }
        s.alphaOperation = iff.read_uint8();
        for (int i = 0; i < 3; ++i)
        {
            s.alphaArg[i].argument = iff.read_uint8();
            s.alphaArg[i].complement = iff.read_uint8() != 0;
        }
        s.resultArgument = iff.read_uint8();
        s.textureTag = readTag(iff);
        s.textureCoordinateSetTag = readTag(iff);
        s.addressU = iff.read_uint8();
        s.addressV = iff.read_uint8();
        s.addressW = iff.read_uint8();
        s.mipFilter = iff.read_uint8();
        s.minFilter = iff.read_uint8();
        s.magFilter = iff.read_uint8();
        s.coordinateGeneration = iff.read_uint8();
        exitChunk(iff);
        exitForm(iff);
        return s;
    }

    ShaderImplementationPassPixelShader loadPixelShader(Iff &iff)
    {
        ShaderImplementationPassPixelShader p;
        enterForm(iff, TAG_PPSH);
        int ver = enterVersionForm(iff);
        if (ver != 1) throw AppearanceError("PPSH version " + std::to_string(ver));
        enterChunk(iff, TAG_DATA);
        int n = iff.read_int8();
        p.programName = readString(iff);
        exitChunk(iff);
        for (int i = 0; i < n; ++i)
        {
            ShaderImplementationPassPixelShader::TextureSampler s;
            enterForm(iff, TAG_PTXM);
            if (iff.enterChunk(TAG_0000))
            {
                s.version = 0;
                s.textureIndex = iff.read_int8();
                s.textureTag = readTag(iff);
                readTag(iff);
                for (int k = 0; k < 7; ++k) iff.read_uint8();
            }
            else if (iff.enterChunk(TAG_0001))
            {
                s.version = 1;
                s.textureIndex = iff.read_int8();
                s.textureTag = readTag(iff);
                readTag(iff);
                iff.read_uint8();
            }
            else if (iff.enterChunk(TAG_0002))
            {
                s.version = 2;
                s.textureIndex = iff.read_int8();
                s.textureTag = readTag(iff);
            }
            else throw AppearanceError("PTXM: unknown version");
            exitChunk(iff);
            exitForm(iff);
            p.samplers.push_back(s);
        }
        exitForm(iff);
        exitForm(iff);
        return p;
    }
}

ShaderImplementationPass ShaderImplementationPass::load(Iff &iff)
{
    ShaderImplementationPass p;
    enterForm(iff, TAG_PASS);
    p.version = enterVersionForm(iff);
    const int ver = p.version;
    if (ver != 0 && ver != 2 && ver != 5 && ver != 7 && ver != 8 && ver != 9 && ver != 10)
        throw AppearanceError("PASS version " + std::to_string(ver));
    enterChunk(iff, TAG_DATA);
    if (ver == 2)
    {
        if (iff.read_uint8()) throw AppearanceError("PASS 0002 with the obsolete pixel shader flag");
    }
    p.declaredStages = iff.read_int8();
    p.shadeMode = iff.read_uint8();
    if (ver >= 2) p.fogMode = iff.read_uint8();
    p.ditherEnable = iff.read_uint8() != 0;
    if (ver == 10) p.heat = iff.read_uint8() != 0;
    p.zEnable = iff.read_uint8() != 0;
    p.zWrite = iff.read_uint8() != 0;
    p.zCompare = iff.read_uint8();
    p.alphaBlendEnable = iff.read_uint8() != 0;
    p.alphaBlendOperation = iff.read_uint8();
    p.alphaBlendSource = iff.read_uint8();
    p.alphaBlendDestination = iff.read_uint8();
    p.alphaTestEnable = iff.read_uint8() != 0;
    p.alphaTestReferenceValueTag = readTag(iff);
    p.alphaTestFunction = iff.read_uint8();
    p.writeEnable = iff.read_uint8();
    p.textureFactorTag = readTag(iff);
    if (ver >= 7) p.textureFactorTag2 = readTag(iff);
    if (ver >= 8) p.textureScrollTag = readTag(iff);
    if (ver == 0 || ver == 2)
    {
        // old FixedFunctionPipeline record embedded in DATA
        ShaderImplementationPassFixedFunctionPipeline &f = p.fixedFunctionPipeline;
        p.hasFixedFunctionPipeline = true;
        f.version = 0;
        f.lighting = iff.read_uint8() != 0;
        f.lightingSpecularEnable = iff.read_uint8() != 0;
        f.lightingColorVertex = iff.read_uint8() != 0;
        f.deprecatedLightingMaterialTag = readTag(iff);
        f.ambientSource = iff.read_uint8();
        f.diffuseSource = iff.read_uint8();
        f.specularSource = iff.read_uint8();
        f.emissiveSource = iff.read_uint8();
        p.materialTag = f.deprecatedLightingMaterialTag;
    }
    p.stencilEnable = iff.read_uint8() != 0;
    if (ver >= 9) p.stencilTwoSidedMode = iff.read_uint8() != 0;
    p.stencilReferenceValueTag = readTag(iff);
    p.stencilCompareFunction = iff.read_uint8();
    p.stencilPassOperation = iff.read_uint8();
    p.stencilZFailOperation = iff.read_uint8();
    p.stencilFailOperation = iff.read_uint8();
    if (ver >= 9)
    {
        p.stencilCcwCompareFunction = iff.read_uint8();
        p.stencilCcwPassOperation = iff.read_uint8();
        p.stencilCcwZFailOperation = iff.read_uint8();
        p.stencilCcwFailOperation = iff.read_uint8();
    }
    p.stencilWriteMask = iff.read_uint32();
    p.stencilMask = iff.read_uint32();
    if (ver >= 7) p.materialTag = readTag(iff);
    exitChunk(iff);

    if (ver == 0 || ver == 2)
    {
        for (int i = 0; i < p.declaredStages; ++i) p.stages.push_back(loadStage(iff));
    }
    else
    {
        if (nextIsForm(iff, TAG_PFFP))
        {
            p.hasFixedFunctionPipeline = true;
            p.fixedFunctionPipeline = loadPffp(iff);
            if (!p.materialTag) p.materialTag = p.fixedFunctionPipeline.deprecatedLightingMaterialTag;
        }
        else if (nextIsForm(iff, TAG_PVSH))
        {
            enterForm(iff, TAG_PVSH);
            enterChunk(iff, TAG_0000);
            p.vertexShaderName = readString(iff);
            exitChunk(iff);
            exitForm(iff);
        }
        else throw AppearanceError("PASS: unknown transform unit");

        if (p.declaredStages == 0 && nextIsForm(iff, TAG_PPSH))
        {
            p.hasPixelShader = true;
            p.pixelShader = loadPixelShader(iff);
        }
        else
            for (int i = 0; i < p.declaredStages; ++i) p.stages.push_back(loadStage(iff));
    }
    exitForm(iff);   // version
    exitForm(iff);   // PASS
    return p;
}

ShaderImplementation ShaderImplementation::load(Iff &iff)
{
    ShaderImplementation m;
    enterForm(iff, TAG_IMPL);
    m.version = enterVersionForm(iff);
    const int ver = m.version;
    if (ver != 0 && ver != 2 && ver != 3 && ver != 4 && ver != 5 && ver != 6 && ver != 7 && ver != 9)
        throw AppearanceError("IMPL version " + std::to_string(ver));
    if (ver >= 4)
    {
        enterChunk(iff, TAG_SCAP);
        while (iff.getChunkLengthLeft()) m.shaderCapabilities.push_back(iff.read_int32());
        exitChunk(iff);
    }
    if (ver >= 3 && enterOptionalChunk(iff, TAG_OPTN))
    {
        while (iff.getChunkLengthLeft()) m.optionTags.push_back(readTag(iff));
        exitChunk(iff);
    }
    enterChunk(iff, TAG_DATA);
    int numberOfPasses = iff.read_int8();
    if (ver >= 2) m.phase = readTag(iff);
    if (ver >= 5)
    {
        m.hasCastsCollidable = true;
        m.castsShadows = iff.read_uint8() != 0;
        m.isCollidable = iff.read_uint8() != 0;
    }
    exitChunk(iff);
    for (int i = 0; i < numberOfPasses; ++i) m.passes.push_back(ShaderImplementationPass::load(iff));
    exitForm(iff);
    exitForm(iff);
    return m;
}

ShaderEffect ShaderEffect::load(Iff &iff)
{
    ShaderEffect e;
    enterForm(iff, TAG_EFCT);
    e.version = enterVersionForm(iff);
    if (e.version != 0 && e.version != 1) throw AppearanceError("EFCT version " + std::to_string(e.version));
    enterChunk(iff, TAG_DATA);
    int n = iff.read_int8();
    if (e.version == 1) e.containsPrecalculatedVertexLighting = iff.read_uint8() != 0;
    exitChunk(iff);
    for (int i = 0; i < n; ++i) e.implementations.push_back(ShaderImplementation::load(iff));
    exitForm(iff);
    exitForm(iff);
    return e;
}

ShaderEffect loadEffectFile(const std::vector<uint8_t> &bytes)
{
    Iff iff(bytes);
    if (!iff.isIff()) throw AppearanceError("not an IFF");
    ShaderEffect e = ShaderEffect::load(iff);
    if (!iff.atEndOfForm()) throw AppearanceError("trailing data after FORM EFCT");
    return e;
}

ShaderEffectRef ShaderEffectRef::load(Iff &iff)
{
    ShaderEffectRef r;
    if (nextIsChunk(iff, TAG_NAME)) r.name = readNameChunk(iff);
    else r.inlineEffect = std::make_shared<ShaderEffect>(ShaderEffect::load(iff));
    return r;
}

ShaderTemplateRef ShaderTemplateRef::load(Iff &iff)
{
    ShaderTemplateRef r;
    if (nextIsChunk(iff, TAG_NAME)) r.name = readNameChunk(iff);
    else r.inlineTemplate = ShaderTemplate::load(iff);
    return r;
}

// ------------------------------------------------------------------------------------------ shader templates
namespace
{
    SwitcherData loadSwitcher(Iff &iff)
    {
        SwitcherData d;
        if (iff.atEndOfForm() || !iff.isCurrentForm()) throw AppearanceError("expected switcher FORM");
        d.type = iff.getCurrentName();
        int nfloat;
        if (d.type == TAG(D, F, S, T) || d.type == TAG(D, R, F, S)) nfloat = 0;
        else if (d.type == TAG(D, T, S, T)) nfloat = 1;
        else if (d.type == TAG(D, R, T, S) || d.type == TAG(D, P, P, T) || d.type == TAG(D, R, F, T)) nfloat = 2;
        else throw AppearanceError("unknown switcher " + tagToString(d.type));
        enterForm(iff, d.type);
        enterChunk(iff, TAG_0000);
        d.numberOfStates = iff.read_int32();
        for (int i = 0; i < nfloat; ++i) d.times.push_back(iff.read_float());
        exitChunk(iff);
        exitForm(iff);
        return d;
    }

    void loadStaticBody(Iff &iff, ShaderTemplate &s)
    {
        bool seen[16] = {false};
        enum { S_EFFECT, S_MATS, S_TXMS, S_TCSS, S_TFNS, S_TSNS, S_ARVS, S_SRVS };
        auto once = [&](int k, const char *n)
        {
            if (seen[k]) throw AppearanceError(std::string("duplicate ") + n + " in SSHT");
            seen[k] = true;
        };
        while (!iff.atEndOfForm())
        {
            const Tag t = iff.getCurrentName();
            const bool form = iff.isCurrentForm();
            if ((!form && t == TAG_NAME) || (form && t == TAG_EFCT))
            {
                once(S_EFFECT, "effect");
                s.effect = ShaderEffectRef::load(iff);
            }
            else if (form && t == TAG(M, A, T, S))
            {
                once(S_MATS, "MATS");
                enterForm(iff, t);
                int mv = enterVersionForm(iff);
                if (mv != 0) throw AppearanceError("MATS version");
                while (!iff.atEndOfForm())
                {
                    ShaderMaterial m;
                    enterChunk(iff, TAG_STR("TAG "));
                    m.tag = readTag(iff);
                    exitChunk(iff);
                    enterChunk(iff, TAG(M, A, T, L));
                    for (int i = 0; i < 4; ++i) m.ambient[i] = iff.read_float();
                    for (int i = 0; i < 4; ++i) m.diffuse[i] = iff.read_float();
                    for (int i = 0; i < 4; ++i) m.emissive[i] = iff.read_float();
                    for (int i = 0; i < 4; ++i) m.specular[i] = iff.read_float();
                    m.specularPower = iff.read_float();
                    exitChunk(iff);
                    s.materials.push_back(m);
                }
                exitForm(iff);
                exitForm(iff);
            }
            else if (form && t == TAG(T, X, M, S))
            {
                once(S_TXMS, "TXMS");
                enterForm(iff, t);
                while (!iff.atEndOfForm())
                {
                    ShaderTextureData d;
                    enterForm(iff, TAG_STR("TXM "));
                    d.version = enterVersionForm(iff);
                    enterChunk(iff, TAG_DATA);
                    if (d.version == 0)
                    {
                        d.placeholder = iff.read_uint8() != 0;
                        d.tag = readTag(iff);
                    }
                    else if (d.version == 1 || d.version == 2)
                    {
                        d.tag = readTag(iff);
                        d.placeholder = iff.read_uint8() != 0;
                        d.addressU = iff.read_uint8();
                        d.addressV = iff.read_uint8();
                        d.addressW = iff.read_uint8();
                        d.mipFilter = iff.read_uint8();
                        d.minFilter = iff.read_uint8();
                        d.magFilter = iff.read_uint8();
                        if (d.version == 2) d.maxAnisotropy = iff.read_uint8();
                    }
                    else throw AppearanceError("TXM version " + std::to_string(d.version));
                    exitChunk(iff);
                    if (nextIsChunk(iff, TAG_NAME)) d.name = readNameChunk(iff);
                    exitForm(iff);
                    exitForm(iff);
                    s.textures.push_back(d);
                }
                exitForm(iff);
            }
            else if (form && t == TAG(T, C, S, S))
            {
                once(S_TCSS, "TCSS");
                enterForm(iff, t);
                enterChunk(iff, TAG_0000);
                while (iff.getChunkLengthLeft())
                {
                    Tag g = readTag(iff);
                    uint8_t v = iff.read_uint8();
                    s.textureCoordinateSets.push_back({g, v});
                }
                exitChunk(iff);
                exitForm(iff);
            }
            else if (form && t == TAG(T, F, N, S))
            {
                once(S_TFNS, "TFNS");
                enterForm(iff, t);
                enterChunk(iff, TAG_0000);
                while (iff.getChunkLengthLeft())
                {
                    Tag g = readTag(iff);
                    uint32_t v = iff.read_uint32();
                    s.textureFactors.push_back({g, v});
                }
                exitChunk(iff);
                exitForm(iff);
            }
            else if (form && t == TAG(T, S, N, S))
            {
                once(S_TSNS, "TSNS");
                enterForm(iff, t);
                enterChunk(iff, TAG_0000);
                while (iff.getChunkLengthLeft())
                {
                    Tag g = readTag(iff);
                    std::vector<float> v;
                    for (int i = 0; i < 4; ++i) v.push_back(iff.read_float());
                    s.textureScrolls.push_back({g, v});
                }
                exitChunk(iff);
                exitForm(iff);
            }
            else if (form && t == TAG(A, R, V, S))
            {
                once(S_ARVS, "ARVS");
                enterForm(iff, t);
                enterChunk(iff, TAG_0000);
                while (iff.getChunkLengthLeft())
                {
                    Tag g = readTag(iff);
                    uint8_t v = iff.read_uint8();
                    s.alphaReferenceValues.push_back({g, v});
                }
                exitChunk(iff);
                exitForm(iff);
            }
            else if (form && t == TAG(S, R, V, S))
            {
                once(S_SRVS, "SRVS");
                enterForm(iff, t);
                enterChunk(iff, TAG_0000);
                while (iff.getChunkLengthLeft())
                {
                    Tag g = readTag(iff);
                    uint32_t v = iff.read_uint32();
                    s.stencilReferenceValues.push_back({g, v});
                }
                exitChunk(iff);
                exitForm(iff);
            }
            else throw AppearanceError("unexpected " + tagToString(t) + " in SSHT");
        }
        if (!seen[S_EFFECT]) throw AppearanceError("SSHT without an effect");
    }

    void loadCustomizable(Iff &iff, ShaderTemplate &s)
    {
        s.base = ShaderTemplateRef::load(iff);
        if (enterOptionalForm(iff, TAG(M, A, T, R)))
        {
            while (!iff.atEndOfForm())
            {
                enterForm(iff, TAG(E, N, T, R));
                enterChunk(iff, TAG(I, N, F, O));
                Tag material = readTag(iff);
                exitChunk(iff);
                while (!iff.atEndOfForm())
                {
                    if (iff.isCurrentForm()) throw AppearanceError("CSHD ENTR: unexpected form");
                    Tag op = iff.getCurrentName();
                    if (op != TAG(A, M, C, L) && op != TAG(D, F, C, L) && op != TAG(E, M, C, L)) throw AppearanceError("CSHD material op " + tagToString(op));
                    ShaderTemplate::CustomizationVariable v;
                    v.op = tagToString(op);
                    v.tag = material;
                    enterChunk(iff, op);
                    v.name = readString(iff);
                    v.isPrivate = iff.read_int8() != 0;
                    v.palette = readString(iff);
                    v.defaultIndex = iff.read_int32();
                    exitChunk(iff);
                    s.variables.push_back(v);
                }
                exitForm(iff);
            }
            exitForm(iff);
        }
        if (enterOptionalForm(iff, TAG(T, X, T, R)))
        {
            enterChunk(iff, TAG_DATA);
            int n = iff.read_int16();
            for (int i = 0; i < n; ++i) s.customTextures.push_back(readString(iff));
            exitChunk(iff);
            enterForm(iff, TAG(C, U, S, T));
            while (!iff.atEndOfForm())
            {
                ShaderTemplate::TextureOperation o;
                enterChunk(iff, TAG(T, X, 1, D));
                o.tag = readTag(iff);
                o.baseIndex = iff.read_int16();
                o.count = iff.read_int16();
                o.variableName = readString(iff);
                o.isPrivate = iff.read_int8() != 0;
                o.defaultIndex = iff.read_int16();
                exitChunk(iff);
                s.textureOperations.push_back(o);
            }
            exitForm(iff);
            exitForm(iff);
        }
        if (enterOptionalForm(iff, TAG(T, F, A, C)))
        {
            while (!iff.atEndOfForm())
            {
                ShaderTemplate::CustomizationVariable v;
                v.op = "PAL";
                enterChunk(iff, TAG_STR("PAL "));
                v.name = readString(iff);
                v.isPrivate = iff.read_int8() != 0;
                v.tag = readTag(iff);
                v.palette = readString(iff);
                v.defaultIndex = iff.read_int32();
                exitChunk(iff);
                s.variables.push_back(v);
            }
            exitForm(iff);
        }
    }
}

std::shared_ptr<ShaderTemplate> ShaderTemplate::load(Iff &iff)
{
    if (iff.atEndOfForm() || !iff.isCurrentForm()) throw AppearanceError("expected a shader template FORM");
    auto s = std::make_shared<ShaderTemplate>();
    s->rootTag = iff.getCurrentName();
    iff.enterForm();
    s->version = enterVersionForm(iff);
    if (s->rootTag == TAG(S, S, H, T))
    {
        s->kind = K_static;
        if (s->version != 0 && s->version != 1) throw AppearanceError("SSHT version " + std::to_string(s->version));
        loadStaticBody(iff, *s);
    }
    else if (s->rootTag == TAG(C, S, H, D))
    {
        s->kind = K_customizable;
        if (s->version != 1) throw AppearanceError("CSHD version " + std::to_string(s->version) + " (only 0001 occurs)");
        loadCustomizable(iff, *s);
    }
    else if (s->rootTag == TAG(S, W, S, H))
    {
        s->kind = K_switch;
        if (s->version != 0) throw AppearanceError("SWSH version");
        s->switcher = loadSwitcher(iff);
        while (!iff.atEndOfForm()) s->children.push_back(ShaderTemplateRef::load(iff));
    }
    else if (s->rootTag == TAG(S, W, T, S))
    {
        s->kind = K_textureSwitch;
        if (s->version != 0) throw AppearanceError("SWTS version");
        s->base = ShaderTemplateRef::load(iff);
        s->switcher = loadSwitcher(iff);
        while (!iff.atEndOfForm())
        {
            enterChunk(iff, TAG(T, E, X, T));
            Tag g = readTag(iff);
            s->switchTextures.push_back({g, readString(iff)});
            exitChunk(iff);
        }
    }
    else if (s->rootTag == TAG(O, P, S, T))
    {
        s->kind = K_optional;
        if (s->version != 0) throw AppearanceError("OPST version");
        enterChunk(iff, TAG(I, N, F, O));
        s->optionalText = readString(iff);
        exitChunk(iff);
    }
    else throw AppearanceError("unknown shader template " + tagToString(s->rootTag));
    exitForm(iff);   // version
    exitForm(iff);   // root
    return s;
}

std::shared_ptr<ShaderTemplate> ShaderTemplate::loadFile(const std::vector<uint8_t> &bytes)
{
    Iff iff(bytes);
    if (!iff.isIff()) throw AppearanceError("not an IFF");
    auto s = load(iff);
    if (!iff.atEndOfForm()) throw AppearanceError("trailing data after the shader template form");
    return s;
}

void ShaderTemplate::collectReferences(std::vector<std::string> &tex, std::vector<std::string> &shd, std::vector<std::string> &eff) const
{
    auto addRef = [&](const ShaderTemplateRef &r)
    {
        if (r.isInline()) r.inlineTemplate->collectReferences(tex, shd, eff);
        else shd.push_back(normalizePath(r.name));
    };
    switch (kind)
    {
    case K_static:
        for (const ShaderTextureData &t : textures) if (!t.name.empty()) tex.push_back(normalizePath(t.name));
        if (!effect.isInline()) eff.push_back(normalizePath(effect.name));
        break;
    case K_customizable:
        addRef(base);
        for (const std::string &t : customTextures) tex.push_back(normalizePath(t));
        break;
    case K_switch:
        for (const ShaderTemplateRef &c : children) addRef(c);
        break;
    case K_textureSwitch:
        addRef(base);
        for (const auto &t : switchTextures) tex.push_back(normalizePath(t.second));
        break;
    case K_optional:
        break;
    }
}

} // namespace swg_empirical