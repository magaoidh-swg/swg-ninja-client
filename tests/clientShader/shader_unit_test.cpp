// shader_unit_test.cpp -- behaviour tests for the clientGraphics shader system on hand-built IFF images.
//
// Expected values come from the file formats, from the behaviour of the original and from literal numbers chosen here; they are
// never produced by running the code under test on itself.
#include "ShaderIffBuilders.h"

#include "GraphicsApi.h"
#include "clientGraphics/GraphicsOptionTags.h"
#include "Material.h"
#include "ShaderCapability.h"
#include "ShaderEffect.h"
#include "ShaderEffectList.h"
#include "ShaderImplementationList.h"
#include "ShaderTemplateList.h"
#include "StaticShaderTemplate.h"
#include "SwitchShader.h"
#include "SwitchTextureShader.h"
#include "Switcher.h"
#include "ExitChain.h"
#include "Random.h"
#include "CrcStrings.h"

#include "MemoryBlockManager.h"
#include "PerThreadData.h"

#include <algorithm>
#include <cmath>
#include <memory>

using namespace shd;

namespace
{
    const Tag MAIN = TAG_STR("MAIN"), ALPH = TAG_STR("ALPH");

    void freshWorld(int capability)
    {
        bindFakeGl(capability, true);
        GraphicsOptionTags::remove();
        ShaderImplementationList::install();
        ShaderEffectList::install();
        ShaderTemplateList::install();
    }

    void teardownWorld()
    {
        CHECK_EQ(ShaderTemplateList::size(), 0);
        CHECK_EQ(ShaderEffectList::size(), 0);
        CHECK_EQ(ShaderImplementationList::size(), 0);
        CHECK_EQ(ShaderImplementationPassVertexShader::liveCount(), 0);
        CHECK_EQ(ShaderImplementationPassPixelShaderProgram::liveCount(), 0);
        CHECK_EQ(ShaderImplementation::liveCount(), 0);
        CHECK_EQ(ShaderHost::placeholderTextureLiveCount(), 0);
        CHECK_EQ(gl().implementationsCreated, gl().implementationsDestroyed);
        CHECK_EQ(gl().staticShadersCreated, gl().staticShadersDestroyed);
        CHECK_EQ(gl().vertexShadersCreated, gl().vertexShadersDestroyed);
        CHECK_EQ(gl().programsCreated, gl().programsDestroyed);
        ShaderTemplateList::remove();
        ShaderEffectList::remove();
        ShaderImplementationList::remove();
    }

    // =================================================================================================================================
    void testCapability()
    {
        // only the valid combinations
        CHECK_EQ(ShaderCapability(2, 0), 0x200);
        CHECK_EQ(ShaderCapability(1, 1), 0x101);
        CHECK_EQ(ShaderCapability(1, 4), 0x104);
        CHECK_EQ(ShaderCapability(0, 2), 2);
        CHECK_EQ(ShaderCapability(0, 3), 3);
        CHECK_EQ(ShaderCapability(0, 0), 0);
        CHECK_EQ(ShaderCapability(1, 0), 0);
        CHECK_EQ(ShaderCapability(1, 0, true), 0x100);
        CHECK_EQ(ShaderCapability(3, 0), 0);
        CHECK_EQ(ShaderCapability(2, 5, true), 0x205);
        CHECK_EQ(remapOldInconsistentShaderCapabilityLevels(0x100), 2);
        CHECK_EQ(remapOldInconsistentShaderCapabilityLevels(0x105), 3);
        CHECK_EQ(remapOldInconsistentShaderCapabilityLevels(0x200), 0x101);
        CHECK_EQ(remapOldInconsistentShaderCapabilityLevels(0x205), 0x104);
        CHECK_EQ(remapOldInconsistentShaderCapabilityLevels(0x300), 0x200);
        CHECK_EQ(remapOldInconsistentShaderCapabilityLevels(0x104), 0);
        CHECK_EQ(remapOldInconsistentShaderCapabilityLevels(0), 0);
        CHECK_EQ(remapRecentInconsistentShaderCapabilityLevels(2), 2);
        CHECK_EQ(remapRecentInconsistentShaderCapabilityLevels(3), 3);
        CHECK_EQ(remapRecentInconsistentShaderCapabilityLevels(0x100), 0x101);
        CHECK_EQ(remapRecentInconsistentShaderCapabilityLevels(0x104), 0x104);
        CHECK_EQ(remapRecentInconsistentShaderCapabilityLevels(0x200), 0x200);
        CHECK_EQ(remapRecentInconsistentShaderCapabilityLevels(0x300), 0);
        CHECK_EQ(remapRecentInconsistentShaderCapabilityLevels(0x105), 0);
    }

    void testOptionTags()
    {
        GraphicsOptionTags::remove();
        CHECK(GraphicsOptionTags::get(TAG_STR("DOT3")));          // unknown tags are inserted enabled
        GraphicsOptionTags::set(TAG_STR("DOT3"), false);
        CHECK(!GraphicsOptionTags::get(TAG_STR("DOT3")));
        GraphicsOptionTags::toggle(TAG_STR("DOT3"));
        CHECK(GraphicsOptionTags::get(TAG_STR("DOT3")));
        GraphicsOptionTags::toggle(TAG_STR("HIQL"));              // new tag: inserted enabled, then flipped
        CHECK(!GraphicsOptionTags::get(TAG_STR("HIQL")));
        GraphicsOptionTags::remove();
    }

    void testMaterial()
    {
        bindFakeGl(0x200, false);
        Material m;
        CHECK(m.getAmbientColor().a == 1.f && m.getAmbientColor().r == 1.f && m.getAmbientColor().g == 1.f && m.getAmbientColor().b == 1.f);
        CHECK(m.getDiffuseColor().a == 1.f && m.getDiffuseColor().r == 1.f);
        CHECK(m.getEmissiveColor().a == 1.f && m.getEmissiveColor().r == 0.f && m.getEmissiveColor().g == 0.f && m.getEmissiveColor().b == 0.f);
        CHECK(m.getSpecularColor().a == 1.f && m.getSpecularColor().r == 0.f);
        CHECK(m.getSpecularPower() == 0.f);
        CHECK(Material::defaultMaterial == m);

        IffWriter w;
        for (int i = 0; i < 17; ++i) w.putFloat(0.25f * static_cast<float>(i));
        Iff iff(form("TEST", { chunk("MATL", w) }));
        iff.enterForm();
        Material l(iff);
        CHECK(l.getAmbientColor().a == 0.f && l.getAmbientColor().r == 0.25f && l.getAmbientColor().g == 0.5f && l.getAmbientColor().b == 0.75f);
        CHECK(l.getDiffuseColor().a == 1.f && l.getDiffuseColor().b == 1.75f);
        CHECK(l.getEmissiveColor().a == 2.f && l.getEmissiveColor().g == 2.5f);
        CHECK(l.getSpecularColor().a == 3.f && l.getSpecularColor().b == 3.75f);
        CHECK(l.getSpecularPower() == 4.f);
        CHECK_EQ(sizeof(Material), 0x44);
    }

    // =================================================================================================================================
    void checkStage(const ShaderImplementationPassStage &s, const StageSpec &spec, int stageVersion, const std::string &what)
    {
        typedef ShaderImplementationPassStage S;
        const char *w = what.c_str();
        (void)w;
        CHECK_EQ(s.m_colorOperation, spec.colorOp);
        CHECK_EQ(s.m_colorArgument0, S::TA_temp);   CHECK(!s.m_colorArgument0Complement);  CHECK(s.m_colorArgument0AlphaReplicate);
        CHECK_EQ(s.m_colorArgument1, S::TA_current); CHECK(s.m_colorArgument1Complement);  CHECK(!s.m_colorArgument1AlphaReplicate);
        CHECK_EQ(s.m_colorArgument2, S::TA_texture); CHECK(!s.m_colorArgument2Complement); CHECK(s.m_colorArgument2AlphaReplicate);
        CHECK_EQ(s.m_alphaOperation, spec.alphaOp);
        CHECK_EQ(s.m_alphaArgument0, S::TA_temp);    CHECK(s.m_alphaArgument0Complement);
        CHECK_EQ(s.m_alphaArgument1, S::TA_current); CHECK(!s.m_alphaArgument1Complement);
        CHECK_EQ(s.m_alphaArgument2, S::TA_texture); CHECK(s.m_alphaArgument2Complement);
        CHECK_EQ(s.m_resultArgument, S::TA_diffuse);
        CHECK_EQ(s.m_textureTag, spec.texture);
        CHECK_EQ(s.m_textureCoordinateSetTag, spec.tcs);
        CHECK_EQ(s.m_textureCoordinateGeneration, spec.gen);
        if (stageVersion == 0)
        {
            CHECK_EQ(s.m_textureAddressU, S::TA_mirror); CHECK_EQ(s.m_textureAddressV, S::TA_clamp); CHECK_EQ(s.m_textureAddressW, S::TA_wrap);
            CHECK_EQ(s.m_textureMipFilter, S::TF_anisotropic); CHECK_EQ(s.m_textureMinificationFilter, S::TF_flatCubic); CHECK_EQ(s.m_textureMagnificationFilter, S::TF_linear);
        }
        else
        {
            // defaults for the fields STAG 0001 does not store
            CHECK_EQ(s.m_textureAddressU, S::TA_invalid); CHECK_EQ(s.m_textureAddressV, S::TA_invalid); CHECK_EQ(s.m_textureAddressW, S::TA_invalid);
            CHECK_EQ(s.m_textureMipFilter, S::TF_invalid); CHECK_EQ(s.m_textureMinificationFilter, S::TF_invalid); CHECK_EQ(s.m_textureMagnificationFilter, S::TF_invalid);
        }
    }

    // PASS 0000..0009: every stored field lands in the right member; fields a version does not store keep the defaults
    void testPassVersions()
    {
        typedef ShaderImplementationPass P;
        freshWorld(0x200);
        for (int v = 0; v <= 9; ++v)
        {
            for (int stageVersion = 0; stageVersion <= 1; ++stageVersion)
            {
                PassSpec spec = simplePass(v);
                spec.stageVersion = stageVersion;
                Bytes bytes = passForm(spec);
                Iff iff(bytes);
                ShaderImplementationPass pass(iff);
                CHECK(iff.atEndOfForm());       // full consumption
                const int expFog = v >= 2 ? spec.fog : 0;
                CHECK_EQ(pass.m_shadeMode, spec.shade);
                CHECK_EQ(pass.m_fogMode, expFog);
                CHECK_EQ(pass.m_ditherEnable, spec.dither);
                CHECK_EQ(pass.m_zEnable, spec.zEnable);
                CHECK_EQ(pass.m_zWrite, spec.zWrite);
                CHECK_EQ(pass.m_zCompare, spec.zCompare);
                CHECK_EQ(pass.m_alphaBlendEnable, spec.blend);
                CHECK_EQ(pass.m_alphaBlendOperation, spec.blendOp);
                CHECK_EQ(pass.m_alphaBlendSource, spec.blendSrc);
                CHECK_EQ(pass.m_alphaBlendDestination, spec.blendDst);
                CHECK_EQ(pass.m_alphaTestEnable, spec.alphaTest);
                CHECK_EQ(pass.m_alphaTestReferenceValueTag, spec.alphaRef);
                CHECK_EQ(pass.m_alphaTestFunction, spec.alphaFunc);
                CHECK_EQ(pass.m_writeEnable, spec.writeEnable);
                CHECK_EQ(pass.m_textureFactorTag, spec.tf);
                CHECK_EQ(pass.m_textureFactorTag2, v >= 7 ? spec.tf2 : 0u);
                CHECK_EQ(pass.m_textureScrollTag, v >= 8 ? spec.scroll : 0u);
                CHECK_EQ(pass.m_stencilEnable, spec.stencil);
                CHECK_EQ(pass.m_stencilTwoSidedMode, v >= 9 ? spec.stencilTwoSided : false);
                CHECK_EQ(pass.m_stencilReferenceValueTag, spec.stencilRef);
                CHECK_EQ(pass.m_stencilCompareFunction, spec.sCmp);
                CHECK_EQ(pass.m_stencilPassOperation, spec.sPass);
                CHECK_EQ(pass.m_stencilZFailOperation, spec.sZFail);
                CHECK_EQ(pass.m_stencilFailOperation, spec.sFail);
                CHECK_EQ(pass.m_stencilCounterClockwiseCompareFunction, v >= 9 ? spec.cCmp : static_cast<int>(P::C_Greater));
                CHECK_EQ(pass.m_stencilCounterClockwisePassOperation, v >= 9 ? spec.cPass : static_cast<int>(P::SO_Keep));
                CHECK_EQ(pass.m_stencilCounterClockwiseZFailOperation, v >= 9 ? spec.cZFail : static_cast<int>(P::SO_Keep));
                CHECK_EQ(pass.m_stencilCounterClockwiseFailOperation, v >= 9 ? spec.cFail : static_cast<int>(P::SO_Keep));
                CHECK_EQ(pass.m_stencilWriteMask, spec.stencilWriteMask);
                CHECK_EQ(pass.m_stencilMask, spec.stencilMask);
                // material tag: from the old/PFFP-0000 fixed function record up to 0005, from DATA from 0006
                CHECK_EQ(pass.m_materialTag, v >= 6 ? spec.material : spec.ffp.materialTag);
                // the fixed function record
                CHECK(pass.m_fixedFunctionPipeline != nullptr);
                CHECK(pass.m_vertexShader == nullptr);
                CHECK(pass.m_pixelShader == nullptr);
                if (pass.m_fixedFunctionPipeline)
                {
                    const ShaderImplementationPassFixedFunctionPipeline &f = *pass.m_fixedFunctionPipeline;
                    CHECK_EQ(f.m_lighting, spec.ffp.lighting);
                    CHECK_EQ(f.m_lightingSpecularEnable, spec.ffp.specular);
                    CHECK_EQ(f.m_lightingColorVertex, spec.ffp.colorVertex);
                    CHECK_EQ(f.m_lightingAmbientColorSource, spec.ffp.ambient);
                    CHECK_EQ(f.m_lightingDiffuseColorSource, spec.ffp.diffuse);
                    CHECK_EQ(f.m_lightingSpecularColorSource, spec.ffp.specularSource);
                    CHECK_EQ(f.m_lightingEmissiveColorSource, spec.ffp.emissive);
                    CHECK_EQ(f.m_deprecated_lightingMaterialTag, v >= 6 ? 0u : spec.ffp.materialTag);
                }
                CHECK(pass.m_stage != nullptr);
                if (pass.m_stage)
                {
                    CHECK_EQ(pass.m_stage->size(), 1);
                    if (!pass.m_stage->empty()) checkStage(*(*pass.m_stage)[0], spec.stages[0], stageVersion, "pass stage");
                }
                // uses* helpers
                CHECK(pass.usesMaterial(v >= 6 ? spec.material : spec.ffp.materialTag));
                CHECK(!pass.usesMaterial(TAG_STR("NOPE")));
                CHECK(pass.usesTexture(TAG_STR("MAIN")));
                CHECK(!pass.usesTexture(TAG_STR("NOPE")));
                CHECK(pass.usesTextureCoordinateSet(TAG_STR("CS00")));
                CHECK(!pass.usesTextureCoordinateSet(TAG_STR("CS01")));
                CHECK(pass.usesTextureFactor(spec.tf));
                CHECK_EQ(pass.usesTextureFactor(spec.tf2), v >= 7);
                CHECK_EQ(pass.usesTextureScroll(spec.scroll), v >= 8);
                CHECK(pass.usesAlphaReference(spec.alphaRef));
                CHECK(pass.usesStencilReference(spec.stencilRef));
                CHECK(pass.hasAlphaBlending() && pass.hasAlphaTesting());
                CHECK(!pass.usesVertexShader());
            }
        }
        // unknown PASS version: skipped silently, defaults stay (default branch)
        {
            const int before = ShaderImplementation::unknownVersionCount();
            Bytes b = form("PASS", { form("0010", { chunk("DATA", IffWriter().put8(0)) }) });
            Iff iff(b);
            ShaderImplementationPass pass(iff);
            CHECK_EQ(ShaderImplementation::unknownVersionCount(), before + 1);
            CHECK_EQ(pass.m_shadeMode, P::SM_Gouraud); CHECK_EQ(pass.m_fogMode, P::FM_Normal); CHECK(pass.m_zEnable); CHECK(pass.m_zWrite);
            CHECK_EQ(pass.m_zCompare, P::C_LessOrEqual); CHECK(pass.m_alphaBlendEnable); CHECK_EQ(pass.m_alphaBlendSource, P::B_SourceAlpha);
            CHECK_EQ(pass.m_alphaBlendDestination, P::B_InverseSourceAlpha); CHECK(!pass.m_alphaTestEnable); CHECK_EQ(pass.m_alphaTestFunction, P::C_Greater);
            CHECK_EQ(pass.m_writeEnable, 0xf); CHECK_EQ(pass.m_stencilCompareFunction, P::C_Greater);
            CHECK(pass.m_stage == nullptr && pass.m_fixedFunctionPipeline == nullptr && pass.m_vertexShader == nullptr && pass.m_pixelShader == nullptr);
        }
        // old pixel shader flag (PASS 0002..0004): no stages are created
        for (int v = 2; v <= 4; ++v)
        {
            PassSpec spec = simplePass(v);
            spec.oldPixelShaderFlag = true;
            Bytes b = passForm(spec);
            Iff iff(b);
            ShaderImplementationPass pass(iff);
            CHECK(pass.m_stage == nullptr);
            CHECK(!pass.usesTexture(TAG_STR("MAIN")));     // guarded; the original would dereference the null vector
        }
        teardownWorld();
    }

    void testVertexAndPixelShaders()
    {
        freshWorld(0x200);
        gl().files["vertex_program/test.vsh"] = Bytes{'/', '/', 'a', 's', 'm', '\r', '\n', 'v', 's', '.', '1', '.', '1'};
        IffWriter pexe; pexe.put32(0xFFFF0200u).put32(1).put32(2);
        gl().files["pixel_program/test.psh"] = form("PSHP", { form("0000", { chunk("PSRC", IffWriter().putString("src")), chunk("PEXE", pexe) }) });
        for (int v = 5; v <= 9; ++v)
        {
            // vertex shader + pixel program
            PassSpec spec = simplePass(v);
            spec.useVertexShader = true;
            spec.stages.clear();
            spec.pixelProgram = "Pixel_Program/Test.psh";
            spec.samplers.push_back(std::make_pair(2, TAG_STR("MAIN")));
            spec.samplers.push_back(std::make_pair(5, TAG_STR("NRML")));
            Bytes b = passForm(spec);
            Iff iff(b);
            ShaderImplementationPass pass(iff);
            CHECK(iff.atEndOfForm());
            CHECK(pass.m_vertexShader != nullptr);
            CHECK(pass.m_fixedFunctionPipeline == nullptr);
            CHECK(pass.m_stage == nullptr);
            CHECK(pass.m_pixelShader != nullptr);
            CHECK(pass.usesVertexShader());
            if (pass.m_vertexShader)
            {
                CHECK_STR(pass.m_vertexShader->getFilename(), "vertex_program/test.vsh");      // CrcString normalisation lower-cases and uses '/'
                CHECK_EQ(pass.m_vertexShader->m_textLength, 13);
                CHECK(std::strcmp(pass.m_vertexShader->m_text, "//asm\r\nvs.1.1") == 0);
                CHECK(pass.m_vertexShader->m_graphicsData != nullptr);
                CHECK(pass.usesTextureCoordinateSet(TAG_STR("ANYT")));       // a vertex shader answers yes to every set
            }
            if (pass.m_pixelShader)
            {
                CHECK_EQ(pass.m_pixelShader->m_maxTextureSampler, 5);
                CHECK_EQ(pass.m_pixelShader->m_textureSamplers->size(), 2);
                CHECK(pass.m_pixelShader->m_program != nullptr);
                if (pass.m_pixelShader->m_program)
                {
                    const ShaderImplementationPassPixelShaderProgram &prog = *pass.m_pixelShader->m_program;
                    CHECK_STR(prog.getFileName(), "pixel_program/test.psh");
                    CHECK_EQ(prog.m_exeLength, 3);
                    CHECK_EQ(prog.getVersionMajor(), 2);
                    CHECK_EQ(prog.getVersionMinor(), 0);
                    CHECK(prog.m_graphicsData != nullptr);
                }
                CHECK(pass.usesTexture(TAG_STR("NRML")));
                CHECK(!pass.usesTexture(TAG_STR("SPEC")));
                const ShaderImplementationPassPixelShaderTextureSampler &s0 = *(*pass.m_pixelShader->m_textureSamplers)[0];
                CHECK_EQ(s0.m_textureIndex, 2);
                CHECK_EQ(s0.m_textureTag, TAG_STR("MAIN"));
                CHECK_EQ(s0.m_textureAddressU, ShaderImplementationPassStage::TA_invalid);       // PTXM 0002 stores only index + tag
            }
        }
        // the same vertex shader / program is shared by name (map keyed by normalised CrcString) and counted
        CHECK_EQ(ShaderImplementationPassVertexShader::liveCount(), 0);      // all passes above are gone
        {
            PassSpec spec = simplePass(7); spec.useVertexShader = true;
            Bytes b1 = passForm(spec), b2 = passForm(spec);
            Iff i1(b1), i2(b2);
            ShaderImplementationPass p1(i1), p2(i2);
            CHECK(p1.m_vertexShader == p2.m_vertexShader);
            CHECK_EQ(p1.m_vertexShader->m_referenceCount, 2);
            CHECK_EQ(ShaderImplementationPassVertexShader::liveCount(), 1);
            CHECK_EQ(gl().vertexShadersCreated, 6);           // 5 loop iterations + this shared one
        }
        // capability <= 1.0: the program text is not loaded and no graphics data is created
        bindFakeGl(0x100, true);
        gl().files["vertex_program/test.vsh"] = Bytes{'x'};
        {
            PassSpec spec = simplePass(7); spec.useVertexShader = true;
            Bytes b = passForm(spec);
            Iff iff(b);
            ShaderImplementationPass pass(iff);
            CHECK(pass.m_vertexShader != nullptr);
            CHECK(pass.m_vertexShader->m_text == nullptr);
            CHECK(pass.m_vertexShader->m_graphicsData == nullptr);
        }
        teardownWorld();
    }

    // =================================================================================================================================
    ShaderImplementation *makeImpl(const char *name, const Bytes &bytes)
    {
        Iff iff(bytes);
        return new ShaderImplementation(name, iff);
    }

    void testImplementationVersions()
    {
        // IMPL 0000/0001: phase inferred from the first pass' alpha blending; support decided by checkOldVersionForSupport
        freshWorld(0x100);
        {
            PassSpec blend = simplePass(0); blend.blend = true; blend.alphaTest = false;
            PassSpec solid = simplePass(0); solid.blend = false; solid.alphaTest = false;
            std::unique_ptr<ShaderImplementation> a(makeImpl("a", implForm(0, { passForm(blend) }, 0, {}, {})));
            CHECK(a->isSupported());                      // no vertex shader and capability <= 1.0 -> graphics data created
            CHECK_EQ(a->getPhase(), 5);                   // ALPH
            CHECK(!a->isOpaqueSolid());
            CHECK(!a->castsShadows() && !a->isCollidable());
            CHECK_EQ(a->getNumberOfPasses(), 1);
            std::unique_ptr<ShaderImplementation> b(makeImpl("b", implForm(1, { passForm(solid), passForm(solid) }, 0, {}, {})));
            CHECK(b->isSupported());
            CHECK_EQ(b->getPhase(), 2);                   // MAIN
            CHECK(b->isOpaqueSolid());
            CHECK(b->castsShadows() && b->isCollidable());
            CHECK_EQ(b->getNumberOfPasses(), 2);
            PassSpec solid5 = simplePass(5); solid5.blend = false; solid5.alphaTest = false; solid5.useVertexShader = true; solid5.stages.clear();
            gl().files["vertex_program/test.vsh"] = Bytes{'x'};
            std::unique_ptr<ShaderImplementation> c(makeImpl("c", implForm(2, { passForm(solid5) }, TAG_STR("WATR"), {}, {})));
            CHECK(!c->isSupported());                     // a vertex shader pass on a capability <= 1.0 device
            CHECK_EQ(c->getPhase(), 7);                   // WATR (explicit phase tag)
            CHECK(c->usesVertexShader());
        }
        teardownWorld();

        // ---- the same old versions on a vertex shader capable device: vertex shader passes are supported, fixed function ones are not
        freshWorld(0x101);
        {
            PassSpec ff = simplePass(0); ff.blend = false; ff.alphaTest = false;
            PassSpec vs = simplePass(5); vs.useVertexShader = true; vs.stages.clear();
            gl().files["vertex_program/test.vsh"] = Bytes{'x'};
            std::unique_ptr<ShaderImplementation> a(makeImpl("a", implForm(0, { passForm(ff) }, 0, {}, {})));
            CHECK(!a->isSupported());
            std::unique_ptr<ShaderImplementation> b(makeImpl("b", implForm(3, { passForm(vs) }, MAIN, {}, {})));
            CHECK(b->isSupported());
            std::unique_ptr<ShaderImplementation> e(makeImpl("e", implForm(3, {}, MAIN, {}, {})));     // zero passes: always creates graphics data
            CHECK(e->isSupported());
            CHECK(!e->isOpaqueSolid());
        }
        teardownWorld();

        // ---- IMPL 0003: option tags must all be enabled, else the implementation is dropped (no passes, no graphics data)
        freshWorld(0x100);
        {
            PassSpec p = simplePass(0);
            GraphicsOptionTags::set(TAG_STR("DOT3"), true);
            GraphicsOptionTags::set(TAG_STR("HIQL"), false);
            std::unique_ptr<ShaderImplementation> a(makeImpl("a", implForm(3, { passForm(p) }, MAIN, {}, { TAG_STR("DOT3") })));
            CHECK(a->isSupported()); CHECK_EQ(a->getNumberOfPasses(), 1);
            std::unique_ptr<ShaderImplementation> b(makeImpl("b", implForm(3, { passForm(p) }, MAIN, {}, { TAG_STR("DOT3"), TAG_STR("HIQL") })));
            CHECK(!b->isSupported()); CHECK_EQ(b->getNumberOfPasses(), 0);
        }
        teardownWorld();

        // ---- IMPL 0004 (old remap), 0005 (old remap), 0006 (recent remap), 0007 (direct)
        struct Row { int version; int graphics; std::vector<int> scap; bool supported; };
        const Row rows[] = {
            { 4, 0x101, { 0x200 }, true },     { 4, 0x200, { 0x200 }, false },    { 4, 0x200, { 0x300 }, true },     { 4, 0x104, { 0x205 }, true },
            { 4, 2, { 0x100 }, true },         { 4, 3, { 0x105 }, true },         { 4, 0x101, { 0x300, 0x200 }, true },   { 4, 0x101, { 0x101 }, false },
            { 5, 0x101, { 0x200 }, true },     { 5, 0x200, { 0x100, 0x300 }, true }, { 5, 0x200, { 0x200 }, false },
            { 6, 0x101, { 0x100 }, true },     { 6, 0x104, { 0x104 }, true },     { 6, 0x200, { 0x200 }, true },     { 6, 0x101, { 0x200 }, false },   { 6, 2, { 2 }, true },
            { 7, 0x101, { 0x101 }, true },     { 7, 0x101, { 0x100 }, false },    { 7, 0x200, { 0x200, 0x104 }, true },   { 7, 0x104, { 0x200, 0x104 }, true }, { 7, 0x104, { 0x200 }, false },
            { 7, 0x200, {}, false },
        };
        for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); ++i)
        {
            const Row &r = rows[i];
            for (int loadAll = 0; loadAll <= 1; ++loadAll)
            {
                freshWorld(r.graphics);
                ShaderHost::services().loadAllAssetsRegardlessOfShaderCapability = loadAll != 0;
                PassSpec p = simplePass(9);
                std::unique_ptr<ShaderImplementation> impl(makeImpl("x", implForm(r.version, { passForm(p), passForm(p) }, TAG_STR("PREA"), r.scap, {}, false, true)));
                CHECK_EQ(impl->isSupported(), r.supported);
                const bool loaded = r.supported || loadAll;
                CHECK_EQ(impl->getNumberOfPasses(), loaded ? 2 : 0);
                if (loaded)
                {
                    CHECK_EQ(impl->getPhase(), 4);                                // PREA
                    if (r.version >= 5) { CHECK(!impl->castsShadows()); CHECK(impl->isCollidable()); }       // explicit flags from DATA
                    else CHECK_EQ(impl->castsShadows(), impl->isOpaqueSolid());                              // 0004: derived
                }
                else CHECK_EQ(impl->getPhase(), -1);
                CHECK_EQ(gl().implementationsCreated, r.supported ? 1 : 0);
                impl.reset();
                teardownWorld();
            }
        }

        // ---- unknown IMPL version (0008, 0009): silently skipped, nothing supported (this exe predates them)
        freshWorld(0x200);
        {
            const int before = ShaderImplementation::unknownVersionCount();
            Bytes b = form("IMPL", { form("0009", { chunk("DATA", IffWriter().put8(0)) }) });
            std::unique_ptr<ShaderImplementation> a(makeImpl("a", b));
            CHECK(!a->isSupported());
            CHECK_EQ(a->getPhase(), -1);
            CHECK_EQ(ShaderImplementation::unknownVersionCount(), before + 1);
        }
        teardownWorld();
    }

    void testImplementationQueries()
    {
        freshWorld(0x200);
        PassSpec p0 = simplePass(9); p0.tf = TAG_STR("TFA0"); p0.alphaRef = TAG_STR("ARA0"); p0.material = TAG_STR("MTA0"); p0.stages[0].texture = TAG_STR("TXA0"); p0.stages[0].tcs = TAG_STR("TCA0");
        p0.blend = false; p0.alphaTest = false;
        PassSpec p1 = simplePass(9); p1.tf = TAG_STR("TFB0"); p1.tf2 = TAG_STR("TFB1"); p1.scroll = TAG_STR("SCB0"); p1.stencilRef = TAG_STR("SRB0"); p1.material = TAG_STR("MTB0");
        p1.stages[0].texture = TAG_STR("TXB0"); p1.stages[0].tcs = TAG_STR("TCB0");
        std::unique_ptr<ShaderImplementation> impl(makeImpl("q", implForm(7, { passForm(p0), passForm(p1) }, MAIN, { 0x200 }, {})));
        CHECK(impl->isSupported());
        CHECK(impl->usesMaterial(TAG_STR("MTA0")) && impl->usesMaterial(TAG_STR("MTB0")) && !impl->usesMaterial(TAG_STR("MTC0")));
        CHECK(impl->usesTexture(TAG_STR("TXA0")) && impl->usesTexture(TAG_STR("TXB0")) && !impl->usesTexture(TAG_STR("TXC0")));
        CHECK(impl->usesTextureCoordinateSet(TAG_STR("TCB0")) && !impl->usesTextureCoordinateSet(TAG_STR("TCC0")));
        CHECK(impl->usesTextureFactor(TAG_STR("TFA0")) && impl->usesTextureFactor(TAG_STR("TFB1")) && !impl->usesTextureFactor(TAG_STR("TFC0")));
        CHECK(impl->usesTextureScroll(TAG_STR("SCB0")) && !impl->usesTextureScroll(TAG_STR("SCA0")));
        CHECK(impl->usesAlphaReference(TAG_STR("ARA0")) && !impl->usesAlphaReference(TAG_STR("ARZ0")));
        CHECK(impl->usesStencilReference(TAG_STR("SRB0")) && !impl->usesStencilReference(TAG_STR("SRZ0")));
        CHECK(!impl->usesVertexShader());
        CHECK(impl->isOpaqueSolid());           // isOpaqueSolid looks at the FIRST pass only: p0 has neither blending nor alpha testing
        impl.reset();
        teardownWorld();
    }

    // =================================================================================================================================
    void testImplementationListAndEffects()
    {
        freshWorld(0x101);
        // implementation files; "impl/vs.imp" is vertex shader based IMPL 0007 for capability 1.1; "impl/ps.imp" requires 2.0
        PassSpec vs = simplePass(9); vs.useVertexShader = true; vs.stages.clear();
        gl().files["vertex_program/test.vsh"] = Bytes{'x'};
        gl().files["impl/vs.imp"] = implForm(7, { passForm(vs) }, MAIN, { 0x101 }, {});
        gl().files["impl/hi.imp"] = implForm(7, { passForm(vs) }, MAIN, { 0x200 }, {});
        gl().files["effect/e1.eft"] = effectForm(1, { nameChunk("impl/hi.imp"), nameChunk("impl/vs.imp"), nameChunk("impl/vs.imp") }, true);

        // ShaderImplementationList: an unsupported implementation is NOT cached and returns NULL
        CHECK(ShaderImplementationList::fetch("impl/hi.imp") == nullptr);
        CHECK_EQ(ShaderImplementationList::size(), 0);
        CHECK_EQ(ShaderImplementation::liveCount(), 0);
        const ShaderImplementation *a = ShaderImplementationList::fetch("impl/vs.imp");
        CHECK(a != nullptr);
        CHECK_EQ(ShaderImplementationList::size(), 1);
        const ShaderImplementation *b = ShaderImplementationList::fetch("impl/vs.imp");
        CHECK(a == b);
        CHECK_EQ(a->m_users, 2);
        b->release();
        CHECK_EQ(a->m_users, 1);
        a->release();
        CHECK_EQ(ShaderImplementationList::size(), 0);

        // ShaderEffectList: first supported implementation wins; the others are only loaded when loadAll is set
        auto fileLoaded = [](const char *f) { for (size_t i = 0; i < gl().loadedFiles.size(); ++i) if (gl().loadedFiles[i] == f) return true; return false; };
        gl().loadedFiles.clear();
        const int created0 = gl().implementationsCreated;
        const ShaderEffect *e = ShaderEffectList::fetch("Effect\\E1.eft");
        CHECK(e != nullptr);
        CHECK_STR(e->getName(), "effect/e1.eft");
        CHECK(e->getActiveShaderImplementation() != nullptr);
        CHECK(e->containsPrecalculatedVertexLighting());
        CHECK_EQ(e->getActiveShaderImplementation()->getNumberOfPasses(), 1);
        CHECK_EQ(gl().implementationsCreated, created0 + 1);     // vs.imp only
        CHECK(fileLoaded("impl/hi.imp"));                        // the first alternative is parsed (and found unsupported: no graphics data) ...
        CHECK_EQ(gl().loadedFiles.size(), 4);                    // effect, hi.imp (SCAP mismatch: bails before its passes), vs.imp, test.vsh; the third alternative is never fetched
        const ShaderEffect *e2 = ShaderEffectList::fetch("effect/e1.eft");
        CHECK(e == e2);
        CHECK_EQ(e->m_users, 2);
        CHECK_EQ(ShaderEffectList::size(), 1);
        CHECK_EQ(e->getShaderImplementationSortKey(), static_cast<int>(reinterpret_cast<intptr_t>(e->getActiveShaderImplementation())));
        e2->release();
        e->release();
        CHECK_EQ(ShaderEffectList::size(), 0);

        // loadAll: every remaining alternative is fetched too (and released again)
        ShaderHost::services().loadAllAssetsRegardlessOfShaderCapability = true;
        gl().loadedFiles.clear();
        e = ShaderEffectList::fetch("effect/e1.eft");
        CHECK_EQ(gl().loadedFiles.size(), 5);                    // effect, hi.imp + its vertex program (passes are parsed, then dropped as unsupported), vs.imp + the vertex program again; the third alternative is a cache hit
        e->release();
        ShaderHost::services().loadAllAssetsRegardlessOfShaderCapability = false;

        // a missing effect falls back to effect/defaulteffect.eft with a Warning
        gl().files["effect/defaulteffect.eft"] = effectForm(0, { nameChunk("impl/vs.imp") });
        const int warningsBefore = FoundationDebug::getWarningCount();
        e = ShaderEffectList::fetch("effect/missing.eft");
        CHECK(e != nullptr);
        CHECK_EQ(FoundationDebug::getWarningCount(), warningsBefore + 1);
        CHECK(!e->containsPrecalculatedVertexLighting());     // EFCT 0000 has no flag
        e->release();

        // inline effects are not entered in the map; a NAME chunk with a bad full path is stripped to effect\<file>
        {
            Bytes inlineEffect = effectForm(0, { nameChunk("impl/vs.imp") });
            Iff iff(inlineEffect);
            const ShaderEffect *ie = ShaderEffectList::fetch(iff);
            CHECK(ie != nullptr);
            CHECK_EQ(ShaderEffectList::size(), 0);
            ie->release();
            Bytes viaName = nameChunk("D:\\build\\art\\effect\\e1.eft");
            Iff n(viaName);
            const int w2 = FoundationDebug::getWarningCount();
            const ShaderEffect *ne = ShaderEffectList::fetch(n);
            CHECK(ne != nullptr);
            CHECK_EQ(FoundationDebug::getWarningCount(), w2 + 1);
            CHECK_STR(ne->getName(), "effect/e1.eft");
            ne->release();
        }
        teardownWorld();
    }

    // =================================================================================================================================
    Bytes materialsForm(const std::vector<std::pair<uint32_t, float>> &mats)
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
    Bytes textureForm(int version, uint32_t tag, bool placeholder, const char *name, int aniso = 4)
    {
        IffWriter d;
        if (version == 0) d.put8(placeholder).put32(tag);
        else
        {
            d.put32(tag).put8(placeholder);
            d.put8(1).put8(2).put8(3).put8(2).put8(3).put8(1);   // address U,V,W; filters
            if (version == 2) d.put8(static_cast<uint32_t>(aniso));
        }
        std::vector<Bytes> kids = { chunk("DATA", d) };
        if (name) kids.push_back(nameChunk(name));
        return form("TXM ", { form(version == 0 ? "0000" : version == 1 ? "0001" : "0002", kids) });
    }
    Bytes tcssForm(const std::vector<std::pair<uint32_t, int>> &sets)
    {
        IffWriter w; for (size_t i = 0; i < sets.size(); ++i) w.put32(sets[i].first).put8(static_cast<uint32_t>(sets[i].second));
        return form("TCSS", { chunk("0000", w) });
    }
    Bytes tfnsForm(const std::vector<std::pair<uint32_t, uint32_t>> &v)
    {
        IffWriter w; for (size_t i = 0; i < v.size(); ++i) w.put32(v[i].first).put32(v[i].second);
        return form("TFNS", { chunk("0000", w) });
    }
    Bytes tsnsForm(const std::vector<std::pair<uint32_t, float>> &v)
    {
        IffWriter w; for (size_t i = 0; i < v.size(); ++i) w.put32(v[i].first).putFloat(v[i].second).putFloat(v[i].second + 1).putFloat(v[i].second + 2).putFloat(v[i].second + 3);
        return form("TSNS", { chunk("0000", w) });
    }
    Bytes arvsForm(const std::vector<std::pair<uint32_t, int>> &v)
    {
        IffWriter w; for (size_t i = 0; i < v.size(); ++i) w.put32(v[i].first).put8(static_cast<uint32_t>(v[i].second));
        return form("ARVS", { chunk("0000", w) });
    }
    Bytes srvsForm(const std::vector<std::pair<uint32_t, uint32_t>> &v)
    {
        IffWriter w; for (size_t i = 0; i < v.size(); ++i) w.put32(v[i].first).put32(v[i].second);
        return form("SRVS", { chunk("0000", w) });
    }

    // an implementation using: material MT00, textures TXA0 TXB0, tcs TCA0 + DOT3-less, tf TF00 TF01, scroll SCR0, alpha ref A128, stencil ref SRF0
    Bytes standardEffect()
    {
        PassSpec p = simplePass(9);
        p.material = TAG_STR("MT00"); p.tf = TAG_STR("TF00"); p.tf2 = TAG_STR("TF01"); p.scroll = TAG_STR("SCR0"); p.alphaRef = TAG_STR("A128"); p.stencilRef = TAG_STR("SRF0");
        p.stages[0].texture = TAG_STR("TXA0"); p.stages[0].tcs = TAG_STR("TCA0");
        StageSpec s2; s2.texture = TAG_STR("TXB0"); s2.tcs = TAG_STR("NRML");
        p.stages.push_back(s2);
        return effectForm(1, { implForm(7, { passForm(p) }, MAIN, { 0x200 }, {}) });
    }

    Bytes standardShader(int version)
    {
        std::vector<Bytes> kids;
        kids.push_back(standardEffect());      // 0001 puts the effect first
        std::vector<Bytes> body;
        body.push_back(materialsForm({ { TAG_STR("MT00"), 0.5f }, { TAG_STR("MTUN"), 0.25f } }));      // MTUN is not used by the implementation
        body.push_back(form("TXMS", { textureForm(2, TAG_STR("TXA0"), false, "texture/a.dds", 8), textureForm(1, TAG_STR("TXB0"), false, "texture/b.dds"),
                                      textureForm(0, TAG_STR("ENVM"), false, "texture/env.dds"),      // ENVM is forced to a placeholder; and unused anyway
                                      textureForm(2, TAG_STR("TXUN"), false, "texture/unused.dds") }));
        body.push_back(tcssForm({ { TAG_STR("TCA0"), 0 }, { TAG_STR("NRML"), 2 }, { TAG_STR("TCUN"), 3 } }));
        body.push_back(tfnsForm({ { TAG_STR("TF00"), 0x80ff8040u }, { TAG_STR("TF01"), 0x01020304u }, { TAG_STR("TFUN"), 5 } }));
        body.push_back(tsnsForm({ { TAG_STR("SCR0"), 1.f }, { TAG_STR("SCUN"), 9.f } }));
        body.push_back(arvsForm({ { TAG_STR("A128"), 128 }, { TAG_STR("AUNU"), 7 } }));
        body.push_back(srvsForm({ { TAG_STR("SRF0"), 0xdeadbeefu }, { TAG_STR("SRUN"), 1 } }));
        if (version == 0)
        {
            // SSHT 0000: optional forms first (no TSNS), effect LAST
            std::vector<Bytes> old;
            for (size_t i = 0; i < body.size(); ++i)
            {
                if (i == 4) continue;             // TSNS does not exist in 0000
                old.push_back(body[i]);
            }
            old.push_back(standardEffect());
            return form("SSHT", { form("0000", old) });
        }
        kids.insert(kids.end(), body.begin(), body.end());
        return form("SSHT", { form("0001", kids) });
    }


#include "shader_unit_test_part2.inc"
