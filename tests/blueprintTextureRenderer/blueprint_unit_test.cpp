// blueprint_unit_test.cpp -- behaviour tests of the blueprint texture renderer ('BTRT' / .trt) on hand-built images.
//
// Expected values come from the file format (the shipped .trt files) and literal numbers chosen here; they are never produced by running the code
// under test on itself.
#include "BlueprintTestSupport.h"
#include "../common/ContextRegs.h"   // SWG_CTX_* register names per architecture

#include "BasicRangedIntCustomizationVariable.h"
#include "BlueprintSharedTextureRenderer.h"
#include "BlueprintTextureRenderer.h"
#include "BlueprintTextureRendererTemplate.h"
#include "CellProperty.h"
#include "Colors.h"
#include "ConfigClientTextureRenderer.h"
#include "ConfigFile.h"
#include "CustomizationData.h"
#include "ExitChain.h"
#include "GraphicsDiffSupport.h"
#include "MemoryBlockManager.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "PaletteArgb.h"
#include "PaletteArgbList.h"
#include "PaletteColorCustomizationVariable.h"
#include "PerThreadData.h"
#include "RangedIntCustomizationVariable.h"
#include "ShaderEffectList.h"
#include "ShaderImplementationList.h"
#include "ShaderTemplateList.h"
#include "StaticShaderTemplate.h"
#include "TextureRenderer.h"
#include "BlueprintTextureRendererSetup.h"
#include "SetupClientTextureRenderer.h"
#include "TextureRendererList.h"
#include "TextureRendererShaderPrimitive.h"
#include "TextureRendererManager.h"
#include "Transform.h"
#include "clientGraphics/Camera.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/GraphicsOptionTags.h"
#include "clientGraphics/ShaderPrimitiveSorter.h"
#include "clientGraphics/TextureList.h"

#include <windows.h>
#include <cmath>

using namespace bptest;
using namespace cshdtest;

namespace
{
    Gl_api g_api;

    bool paletteExists(const std::string &name) { return gl().files.find(name) != gl().files.end(); }
    bool paletteOpen(const std::string &name, std::vector<uint8_t> &out)
    {
        std::map<std::string, std::vector<uint8_t>>::const_iterator i = gl().files.find(name);
        if (i == gl().files.end()) return false;
        out = i->second;
        return true;
    }

    const std::vector<std::vector<uint8_t>> skinPalette = { { 10, 20, 30 }, { 40, 50, 60 }, { 70, 80, 90 }, { 200, 100, 50 } };
    const std::vector<std::vector<uint8_t>> hairPalette = { { 255, 0, 0 }, { 0, 255, 0 }, { 0, 0, 255 } };

    void installProcess()
    {
        PerThreadData::install();
        Transform::install();
        Transform::useSseMultiply(false);
        MemoryBlockManager::install(false);
        ObjectExternals::resetHooks();
        ObjectExternals::hooks().alterSchedulerSchedule = [](Object *) {};
        ObjectExternals::hooks().alterSchedulerRemoveObject = [](Object *) {};
        ObjectExternals::hooks().cellPropertyGetOwner = [](const CellProperty *cell) { return &const_cast<CellProperty *>(cell)->getOwner(); };
        ObjectExternals::hooks().getWorldCellProperty = &CellProperty::getWorldCellProperty;
        Object::install(true);
        CellProperty::install();

        g_api = RecordingApi::make();
        g_api.createStaticVertexBufferData = &hookCreateStaticVertexBufferData;
        g_api.createStaticIndexBufferData = &hookCreateStaticIndexBufferData;
        g_api.createTextureData = &hookCreateTextureData;
        Graphics::installApi(&g_api);
        static unsigned char environment[0x100];
        ShaderPrimitiveSorter::install(12, reinterpret_cast<const Texture *>(environment));
        SystemVertexBuffer::install();
        StaticVertexBuffer::install();
        Texture::install();
        TextureList::install();
        BasicRangedIntCustomizationVariable::install();
        PaletteColorCustomizationVariable::install();
        CustomizationData::install();
        PaletteArgb::install();
        PaletteArgbList::install();
        PaletteArgb::FileSource source;
        source.exists = paletteExists;
        source.open = paletteOpen;
        PaletteArgb::setFileSource(source);
    }

    void freshWorld()
    {
        bindFakeGl(0x200, true);
        GraphicsOptionTags::remove();
        ShaderImplementationList::install();
        ShaderEffectList::install();
        ShaderTemplateList::install();
        StaticShaderTemplate::install(false);
        StaticShader::install();
        TextureRendererList::install();
        TextureRendererManager::install();
        BlueprintTextureRendererTemplate::install();
        gl().files["palette/pc_skin.pal"] = cshdtest::paletteFile(skinPalette);
        gl().files["palette/pc_hair.pal"] = cshdtest::paletteFile(hairPalette);
        gl().files["shader/bp_a.sht"] = cshdtest::baseSsht();
        gl().files["shader/bp_b.sht"] = cshdtest::baseSsht();
        RecordingApi::log().clear();
    }
    void teardownWorld()
    {
        BlueprintTextureRendererTemplate::remove();
        TextureRendererManager::remove();
        TextureRendererList::remove();
        StaticShader::remove();
        StaticShaderTemplate::remove();
        ShaderTemplateList::remove();
        ShaderEffectList::remove();
        ShaderImplementationList::remove();
    }

    // ---- a representative image: two shaders, nine textures, every command / operation kind -----------------------------------------------------
    //   variables (submission order): 0 index_color_skin (private palette, 4 entries) | 1 index_style (private int [0,3)) | 2 index_row (private int [0,2))
    //   | 3 raw_factor (private int, full range) | 4 alpha_var (private int [0,256)) | 5 index_color_hair (shared palette, 3 entries)
    const uint32_t TXA0 = TAG_STR("TXA0"), TXB0 = TAG_STR("TXB0"), TF00 = TAG_STR("TF00"), TF01 = TAG_STR("TF01");
    TrtSpec richSpec()
    {
        TrtSpec t;
        t.width = 128;
        t.height = 256;
        t.shaders = { "shader/bp_a.sht", "shader/bp_b.sht" };
        for (int i = 0; i < 9; ++i) t.textures.push_back("texture/t" + std::to_string(i) + ".dds");
        t.vertexBuffers = { vtxa(3, 11), vtxa(4, 22) };
        t.indexBuffers = { { 0, 1, 2, 2, 1, 3 }, { 3, 2, 1 } };
        t.cameraLength = 2.5f;
        t.renderCommands = { cfbc(true, 0xff102030u, false, 0.5f, true, 7u), srsc(0, { rtli(1, 0, 0, 4, 0, 2), rtfc(0) }), srsc(1, { rtfc(1) }) };

        const Bytes alwaysTrue = condTrue(), nested = condAnd({ condOr({ condFalse(), condTrue() }), condTrue() });
        const Bytes falseAnd = condAnd({ condTrue(), condFalse() }), falseOr = condOr({ condFalse(), condFalse() }), trueOr = condOr({ condFalse(), condAnd({ condTrue(), condTrue() }) });
        const std::vector<Bytes> ops0 = { opSstc(0, TXA0, 5), opNop(), opStfp(0, TF00, "palette/pc_skin.pal", "index_color_skin", true) };
        const std::vector<Bytes> ops1 = { opSst1(1, TXB0, 1, "index_style", 3), opSst2(1, TXA0, 3, "index_row", 2, "index_style", 3), opStf(1, TF01, "raw_factor"),
                                          opStfa(0, TF01, 0x11, 0x22, 0x33, "alpha_var"), opStfp(1, TF00, "palette/pc_hair.pal", "index_color_hair", false) };
        const std::vector<Bytes> neverOps = { opSstc(1, TXB0, 8) };
        const std::vector<Bytes> noOps;
        const std::vector<Bytes> okOps = { opSstc(0, TXB0, 7) };
        const std::vector<Bytes> stfOps = { opStf(1, TF01, "raw_factor") };
        t.prepareCommands = { pcmd(nullptr, &ops0, nullptr),                // 0: no condition -> true operations
                              pcmd(&alwaysTrue, &ops1, &neverOps),          // 1: TRUE -> ops1
                              pcmd(&nested, &okOps, &neverOps),             // 2: AND(OR(FALS,TRUE),TRUE) = true -> shader 0 TXB0 = texture 7
                              pcmd(&falseAnd, &neverOps, &ops0),            // 3: AND(TRUE,FALS) = false -> false operations (ops0 again)
                              pcmd(&falseOr, &neverOps, &noOps),            // 4: OR(FALS,FALS) = false -> an empty FOPS: nothing
                              pcmd(&trueOr, &stfOps, nullptr) };            // 5: OR(FALS,AND(TRUE,TRUE)) = true -> raw_factor into shader 1 TF01 again
        return t;
    }

    void registerImage(const char *name, const TrtSpec &spec) { gl().files[name] = trtImage(spec); }

    const BlueprintTextureRendererTemplate &fetchTemplate(const char *name)
    {
        const TextureRendererTemplate *const t = TextureRendererList::fetch(name);
        CHECK(t != nullptr);
        return *static_cast<const BlueprintTextureRendererTemplate *>(t);
    }

    std::string join(const std::vector<std::string> &lines)
    {
        std::string s;
        for (size_t i = 0; i < lines.size(); ++i) s += lines[i] + "\n";
        return s;
    }

    // =============================================================================================================================
    void testLoadStructure()
    {
        std::printf("== load / structure\n");
        freshWorld();
        registerImage("texturerenderer/rich.trt", richSpec());
        const BlueprintTextureRendererTemplate &t = fetchTemplate("texturerenderer/rich.trt");

        CHECK_EQ(t.getDestinationPreferredWidth(), 128);
        CHECK_EQ(t.getDestinationPreferredHeight(), 256);
        // ignores the formats the DEST chunk lists and records the single format TF_ARGB_8888
        CHECK_EQ(t.getDestinationRuntimeFormatCount(), 1);
        CHECK_EQ(t.getDestinationRuntimeFormat(0), TF_ARGB_8888);
        CHECK_STR(t.getCrcName().getString(), "texturerenderer/rich.trt");
        CHECK_EQ(t.getShaderTemplates().size(), 2u);
        CHECK_EQ(t.getTextureCount(), 9);
        CHECK_EQ(t.getVertexBufferCount(), 2);
        CHECK_EQ(t.getIndexBufferCount(), 2);
        CHECK_EQ(t.getRenderCommandCount(), 3);
        CHECK_EQ(t.getPrepareCommandCount(), 6);
        CHECK_EQ(t.getVertexBuffer(0).getNumberOfVertices(), 3);
        CHECK_EQ(t.getVertexBuffer(1).getNumberOfVertices(), 4);
        CHECK_EQ(t.getIndexBuffer(0).getNumberOfIndices(), 6);
        CHECK_EQ(t.getIndexBuffer(1).getNumberOfIndices(), 3);
        {
            const StaticIndexBuffer &ib = t.getIndexBuffer(0);
            ib.lockReadOnly();
            const Index expected[6] = { 0, 1, 2, 2, 1, 3 };
            for (int i = 0; i < 6; ++i) CHECK_EQ(ib.beginReadOnly()[i], expected[i]);
            ib.unlock();
        }

        CHECK_EQ(t.getCustomizationVariableCount(), 6);
        const char *const names[6] = { "index_color_skin", "index_style", "index_row", "raw_factor", "alpha_var", "index_color_hair" };
        const bool privates[6] = { true, true, true, true, true, false };
        for (int i = 0; i < 6; ++i)
        {
            CHECK_STR(t.getCustomizationVariableName(i), names[i]);
            CHECK_EQ(t.isCustomizationVariablePrivate(i), privates[i]);
        }

        std::vector<std::string> lines;
        t.describe(lines);
        const std::string text = join(lines);
        CHECK(text.find("dest 128x256\n") != std::string::npos);
        CHECK(text.find("shader[0] shader/bp_a.sht\n") != std::string::npos);
        CHECK(text.find("shader[1] shader/bp_b.sht\n") != std::string::npos);
        CHECK(text.find("texture[8] texture/t8.dds\n") != std::string::npos);
        CHECK(text.find("vb[1] vertices=4\n") != std::string::npos);
        CHECK(text.find("camera PCAM length=40200000\n") != std::string::npos);           // 2.5f
        CHECK(text.find("render[0] CFBC color=1/ff102030 depth=0/3f000000 stencil=1/00000007\n") != std::string::npos);
        CHECK(text.find("render[1] SRSC shader=0 { RTLI vb=1 ib=0 min=0 n=4 start=0 prim=2; RTFC vb=0 }\n") != std::string::npos);
        CHECK(text.find("render[2] SRSC shader=1 { RTFC vb=1 }\n") != std::string::npos);
        CHECK(text.find("prepare[1] PCMD cond=TRUE true={ SST1 shader=1 tag=54584230 base=1 var=1 n=3;") != std::string::npos);
        CHECK(text.find("prepare[2] PCMD cond=AND(OR(FALS,TRUE),TRUE) true={ SSTC shader=0 tag=54584230 tex=7 } false={ SSTC shader=1 tag=54584230 tex=8 }\n") != std::string::npos);
        CHECK(text.find("prepare[3] PCMD cond=AND(TRUE,FALS) ") != std::string::npos);
        CHECK(text.find("prepare[4] PCMD cond=OR(FALS,FALS) true={ SSTC shader=1 tag=54584230 tex=8 } false={ }\n") != std::string::npos);
        CHECK(text.find("prepare[0] PCMD cond=- true={ SSTC shader=0 tag=54584130 tex=5; NOP;") != std::string::npos);
        CHECK(text.find("0: var palette \"index_color_skin\" private=1 palette=palette/pc_skin.pal entries=4\n") != std::string::npos);
        CHECK(text.find("1: var int \"index_style\" private=1 min=0 max=3\n") != std::string::npos);
        CHECK(text.find("2: var int \"index_row\" private=1 min=0 max=2\n") != std::string::npos);
        CHECK(text.find("3: var int \"raw_factor\" private=1 min=-2147483648 max=2147483647\n") != std::string::npos);
        CHECK(text.find("4: var int \"alpha_var\" private=1 min=0 max=256\n") != std::string::npos);
        CHECK(text.find("5: var palette \"index_color_hair\" private=0 palette=palette/pc_hair.pal entries=3\n") != std::string::npos);

        // the template is cached by name
        CHECK(TextureRendererList::fetch("texturerenderer/rich.trt") == &t);
        t.release();
        t.release();
        CHECK_EQ(TextureRendererList::getNamedTemplateCount(), 0u);
        CHECK_EQ(fakes().vertexBuffers, fakes().vertexBuffersDestroyed);
        CHECK_EQ(fakes().indexBuffers, fakes().indexBuffersDestroyed);
        CHECK_EQ(ShaderHost::placeholderTextureLiveCount(), 0);
        teardownWorld();
    }

    // =============================================================================================================================
    const char *const *variableNames()
    {
        static const char *const names[6] = { "index_color_skin", "index_style", "index_row", "raw_factor", "alpha_var", "index_color_hair" };
        return names;
    }
    int clampEntry(int v, int n) { return (v < 0 || v >= n) ? n - 1 : v; }
    int clampTo(int v, int hi) { return v < 0 ? 0 : (v > hi ? hi : v); }

    std::string textureOf(const StaticShader &s, Tag tag) { return textureNameOf(s, tag); }
    uint32_t factorOf(const StaticShader &s, Tag tag, bool &present)
    {
        uint32_t f = 0;
        present = s.getTextureFactor(tag, f);
        return f;
    }

    void checkPrepared(const BlueprintTextureRendererTemplate &t, const std::vector<int> &values, const char *label)
    {
        std::vector<Shader *> shaders;
        for (size_t i = 0; i < t.getShaderTemplates().size(); ++i) shaders.push_back(t.getShaderTemplates()[i]->fetchModifiableShader());
        t.prepareShaders(values, shaders);
        const StaticShader &s0 = shaders[0]->prepareToView(), &s1 = shaders[1]->prepareToView();
        const std::string where = std::string(" [") + label + "]";
        const int c1 = clampTo(values[1], 2), c2 = clampTo(values[2], 1);
        bool present = false;
        // the final state of the six prepare commands, derived by hand from the image (see richSpec)
        CHECK_STR(textureOf(s0, TXA0) + where, "texture/t5.dds" + where);
        CHECK_STR(textureOf(s0, TXB0) + where, "texture/t7.dds" + where);
        CHECK_EQ(factorOf(s0, TF00, present), argbOf(skinPalette[static_cast<size_t>(clampEntry(values[0], 4))]));
        CHECK(present);
        CHECK_EQ(factorOf(s0, TF01, present), ((static_cast<uint32_t>(values[4]) & 0xffu) << 24) | 0x112233u);
        CHECK_STR(textureOf(s1, TXB0) + where, "texture/t" + std::to_string(1 + c1) + ".dds" + where);
        CHECK_STR(textureOf(s1, TXA0) + where, "texture/t" + std::to_string(3 + c2 * 3 + c1) + ".dds" + where);
        CHECK_EQ(factorOf(s1, TF01, present), static_cast<uint32_t>(values[3]));
        CHECK_EQ(factorOf(s1, TF00, present), argbOf(hairPalette[static_cast<size_t>(clampEntry(values[5], 3))]));
        shaders[0]->release();
        shaders[1]->release();
    }

    void testPrepare()
    {
        std::printf("== prepareShaders: conditions, texture selection, texture factors\n");
        freshWorld();
        registerImage("texturerenderer/rich.trt", richSpec());
        const BlueprintTextureRendererTemplate &t = fetchTemplate("texturerenderer/rich.trt");
        // defaults, in range, below range, above range, extreme values (clamps of the texture subscripts and of the palette entries)
        checkPrepared(t, { 0, 0, 0, 0, 0, 0 }, "zeros");
        checkPrepared(t, { 2, 1, 1, 12345, 255, 1 }, "in range");
        checkPrepared(t, { -1, -7, -3, -5, 300, -1 }, "negative");
        checkPrepared(t, { 4, 3, 2, 0x7fffffff, 256, 3 }, "just above");
        checkPrepared(t, { 100, 100, 100, static_cast<int>(0x80000000u), 0x1234, 100 }, "far above");
        t.release();
        CHECK_EQ(ShaderHost::placeholderTextureLiveCount(), 0);
        teardownWorld();
    }

    // =============================================================================================================================
    void testVariables()
    {
        std::printf("== customization variables\n");
        freshWorld();
        registerImage("texturerenderer/rich.trt", richSpec());
        const BlueprintTextureRendererTemplate &t = fetchTemplate("texturerenderer/rich.trt");

        // createCustomizationVariable: a ranged int starts at its minimum, a palette variable at entry 0
        const int expectedMin[6] = { 0, 0, 0, static_cast<int>(0x80000000u), 0, 0 }, expectedMax[6] = { 4, 3, 2, 0x7fffffff, 256, 3 };
        for (int i = 0; i < 6; ++i)
        {
            CustomizationVariable *const v = t.createCustomizationVariable(i);
            RangedIntCustomizationVariable *const r = static_cast<RangedIntCustomizationVariable *>(v);
            int lo = 0, hi = 0;
            r->getRange(lo, hi);
            CHECK_EQ(lo, expectedMin[i]);
            CHECK_EQ(hi, expectedMax[i]);
            CHECK_EQ(r->getValue(), i == 3 ? expectedMin[3] : 0);
            CHECK_EQ(dynamic_cast<PaletteColorCustomizationVariable *>(v) != nullptr, i == 0 || i == 5);
            CHECK_EQ(dynamic_cast<BasicRangedIntCustomizationVariable *>(v) != nullptr, !(i == 0 || i == 5));
            delete v;
        }

        // addCustomizationVariables (template) uses the SHORT names and leaves existing variables alone
        Object owner;
        CustomizationData *const cd = new CustomizationData(owner);
        cd->fetch();
        cd->addVariableTakeOwnership("index_style", new BasicRangedIntCustomizationVariable(-5, 4, 20));
        t.addCustomizationVariables(*cd);
        for (int i = 0; i < 6; ++i) CHECK(cd->findConstVariable(variableNames()[i]) != nullptr);
        {
            int lo = 0, hi = 0;
            const RangedIntCustomizationVariable *const style = static_cast<const RangedIntCustomizationVariable *>(cd->findConstVariable("index_style"));
            style->getRange(lo, hi);
            CHECK_EQ(lo, -5);
            CHECK_EQ(hi, 20);
            CHECK_EQ(style->getValue(), 4);
        }
        CHECK(cd->findConstVariable("/private/index_style") == nullptr);

        // BlueprintTextureRenderer::addCustomizationVariables uses "/private/" or "/shared_owner/" + the name
        TextureRenderer *const renderer = t.createTextureRenderer();
        CustomizationData *const cd2 = new CustomizationData(owner);
        cd2->fetch();
        cd2->addVariableTakeOwnership("/private/raw_factor", new BasicRangedIntCustomizationVariable(0, 9, 10));
        renderer->addCustomizationVariables(*cd2);
        CHECK(cd2->findConstVariable("/private/index_color_skin") != nullptr);
        CHECK(cd2->findConstVariable("/private/index_style") != nullptr);
        CHECK(cd2->findConstVariable("/shared_owner/index_color_hair") != nullptr);
        CHECK(cd2->findConstVariable("/private/index_color_hair") == nullptr);
        CHECK(cd2->findConstVariable("/shared_owner/raw_factor") == nullptr);
        CHECK_EQ(static_cast<const RangedIntCustomizationVariable *>(cd2->findConstVariable("/private/raw_factor"))->getValue(), 9);       // not replaced
        renderer->release();
        cd->release();
        cd2->release();
        t.release();
        teardownWorld();
    }

    // =============================================================================================================================
    // the plugin call stream of one bake: slot numbers of RecordingApi
    std::vector<RecordingApi::Call> slotsOf(const std::vector<RecordingApi::Call> &log, std::initializer_list<int> slots)
    {
        std::vector<RecordingApi::Call> out;
        for (size_t i = 0; i < log.size(); ++i)
            for (int s : slots)
                if (log[i].slot == s) out.push_back(log[i]);
        return out;
    }
    float asFloat(uint32_t bits) { float f; std::memcpy(&f, &bits, 4); return f; }

    void testRender()
    {
        std::printf("== render command stream\n");
        freshWorld();
        registerImage("texturerenderer/rich.trt", richSpec());
        const BlueprintTextureRendererTemplate &t = fetchTemplate("texturerenderer/rich.trt");

        // a 3 level destination: the loop runs once per mip level with the viewport halved each time (at least 1x1)
        const TextureFormat formats[1] = { TF_ARGB_8888 };
        Texture *const destination = TextureList::fetch(false, false, 8, 4, 3, formats, 1);
        std::vector<Shader *> shaders;
        for (size_t i = 0; i < t.getShaderTemplates().size(); ++i) shaders.push_back(t.getShaderTemplates()[i]->fetchModifiableShader());
        const std::vector<int> values = { 1, 2, 1, 5, 9, 2 };
        t.prepareShaders(values, shaders);
        RecordingApi::log().clear();
        RecordingApi::setReturn(38, 1);
        CHECK(t.render(destination, values, shaders));

        const std::vector<RecordingApi::Call> &log = RecordingApi::log();
        std::vector<int> sequence;
        for (size_t i = 0; i < log.size(); ++i) sequence.push_back(log[i].slot);
        // per mip level: beginScene, setRenderTarget, camera (world->camera, projection, viewport), object->world, cull mode, clear,
        //   SRSC 0: per pass (setStaticShader, [setVertexBuffer, setIndexBuffer, drawPartialIndexedTriangleList], [setVertexBuffer, drawTriangleFan]),
        //   SRSC 1: per pass (setStaticShader, setVertexBuffer, drawTriangleFan), endScene, copyRenderTarget, setRenderTarget(NULL)
        // (the shared test shader has one pass)
        const int level[] = { 33, 37, 48, 49, 46, 51, 24, 31, 43, 62, 66, 94, 62, 77, 43, 62, 77, 34, 38, 37 };
        std::vector<int> expected;
        for (int m = 0; m < 3; ++m) expected.insert(expected.end(), level, level + sizeof(level) / sizeof(level[0]));
        CHECK(sequence == expected);
        if (sequence == expected)
        {
            for (int m = 0; m < 3; ++m)
            {
                const size_t base = static_cast<size_t>(m) * (sizeof(level) / sizeof(level[0]));
                const RecordingApi::Call &target = log[base + 1], &projection = log[base + 3], &viewport = log[base + 4], &cull = log[base + 6], &clear = log[base + 7];
                CHECK(RecordingApi::argPtr(target, 0) == destination);
                CHECK_EQ(target.words[1], 6u);                                 // CF_none
                CHECK_EQ(target.words[2], static_cast<uint32_t>(m));
                const int w = (8 >> m) < 1 ? 1 : (8 >> m), h = (4 >> m) < 1 ? 1 : (4 >> m);
                CHECK_EQ(viewport.words[0], 0u);
                CHECK_EQ(viewport.words[1], 0u);
                CHECK_EQ(viewport.words[2], static_cast<uint32_t>(w));
                CHECK_EQ(viewport.words[3], static_cast<uint32_t>(h));
                CHECK(asFloat(viewport.words[4]) == 0.0f && asFloat(viewport.words[5]) == 1.0f);
                // parallel projection (0,0)-(2.5,2.5): m[0] = 2/(right-left) = 0.8, m[3] = -2*left/(right-left) - 1 = -1
                CHECK_EQ(projection.snapshot.size(), sizeof(GlMatrix4x4));
                float matrix[16];
                std::memcpy(matrix, projection.snapshot.data(), sizeof(matrix));
                CHECK(std::fabs(matrix[0] - 0.8f) < 1e-6f);
                CHECK(std::fabs(matrix[3] + 1.0f) < 1e-6f);
                CHECK_EQ(cull.words[0], 2u);                                   // GCM_counterClockwise
                CHECK_EQ(clear.words[0], 1u);                                  // color
                CHECK_EQ(clear.words[1], 0xff102030u);
                CHECK_EQ(clear.words[2], 0u);                                  // depth flag
                CHECK_EQ(clear.words[4], 1u);                                  // stencil flag
                CHECK_EQ(clear.words[5], 7u);
                const RecordingApi::Call &draw = log[base + 11];
                CHECK_EQ(draw.words[0], 0u);
                CHECK_EQ(draw.words[1], 0u);
                CHECK_EQ(draw.words[2], 4u);
                CHECK_EQ(draw.words[3], 0u);
                CHECK_EQ(draw.words[4], 2u);
            }
        }
        // the camera is left usable: a second render of one level matches the first level's calls
        RecordingApi::log().clear();
        CHECK(t.render(destination, values, shaders));
        CHECK_EQ(RecordingApi::log().size(), expected.size());

        // a failing copy stops after the first mip level
        RecordingApi::log().clear();
        RecordingApi::setReturn(38, 0);
        CHECK(!t.render(destination, values, shaders));
        CHECK_EQ(RecordingApi::log().size(), sizeof(level) / sizeof(level[0]));
        RecordingApi::setReturn(38, 1);

        shaders[0]->release();
        shaders[1]->release();
        destination->release();
        t.release();
        CHECK_EQ(ShaderHost::placeholderTextureLiveCount(), 0);
        teardownWorld();
    }

    // =============================================================================================================================
    TrtSpec simpleSpec(bool withVariables)
    {
        TrtSpec t;
        t.width = 32;
        t.height = 32;
        t.shaders = { "shader/bp_a.sht" };
        t.textures = { "texture/t0.dds", "texture/t1.dds", "texture/t2.dds" };
        t.vertexBuffers = { vtxa(4, 5) };
        t.cameraLength = 1.0f;
        t.renderCommands = { srsc(0, { rtfc(0) }) };
        if (withVariables)
        {
            const std::vector<Bytes> ops = { opSst1(0, TXA0, 0, "index_style", 3), opStfp(0, TF00, "palette/pc_skin.pal", "index_color_skin", true) };
            t.prepareCommands = { pcmd(nullptr, &ops, nullptr) };
        }
        else
        {
            static const std::vector<Bytes> ops = { opSstc(0, TXA0, 1) };
            t.prepareCommands = { pcmd(nullptr, &ops, nullptr) };
        }
        return t;
    }

    const Texture *textureOf(const BlueprintSharedTextureRenderer *s)
    {
        const Texture *const t = s->fetchTexture();
        t->release();
        return t;
    }

    void setVar(CustomizationData &cd, const char *name, int value)
    {
        RangedIntCustomizationVariable *const v = static_cast<RangedIntCustomizationVariable *>(cd.findVariable(name));
        CHECK(v != nullptr);
        v->setValue(value);
    }

    void testRenderers()
    {
        std::printf("== BlueprintTextureRenderer / BlueprintSharedTextureRenderer / TextureRendererManager\n");
        freshWorld();
        RecordingApi::setReturn(38, 1);
        registerImage("texturerenderer/simple.trt", simpleSpec(true));
        const BlueprintTextureRendererTemplate &t = fetchTemplate("texturerenderer/simple.trt");
        CHECK_EQ(t.getReferenceCount(), 1);

        // ---- a renderer without customization data: bake on the first fetchTexture, then the baked texture ---------------------------------
        TextureRenderer *const r1 = t.createTextureRenderer();
        CHECK_EQ(r1->getReferenceCount(), 1);
        CHECK_EQ(t.getReferenceCount(), 2);                                       // the renderer holds the template
        BlueprintTextureRenderer *const b1 = static_cast<BlueprintTextureRenderer *>(r1);
        CHECK(b1->isModified());
        CHECK_EQ(b1->getIntValues().size(), 2u);
        CHECK_EQ(b1->getIntValues()[0], 0);
        CHECK_EQ(b1->getIntValues()[1], 0);
        CHECK(!r1->isTextureReady());                                              // fetches the (still unbaked) shared renderer
        CHECK(!b1->isModified());
        const BlueprintSharedTextureRenderer *const s0 = b1->getSharedTextureRenderer();
        CHECK(s0 != nullptr);
        CHECK(!s0->isBakingComplete());
        CHECK_EQ(s0->getIntValues().size(), 2u);
        CHECK_EQ(t.getSharedTextureRendererCount(), 1u);
        CHECK_EQ(TextureRendererManager::getQueuedCount(), 1u);                    // queued by the shared renderer's constructor
        const Texture *const tex0 = r1->fetchTexture();                            // unbaked: still the new renderer's texture
        CHECK(tex0 != nullptr);
        CHECK_EQ(tex0->getWidth(), 32);
        tex0->release();
        RecordingApi::log().clear();
        TextureRendererManager::alter(0.0f);                                       // bakes it
        CHECK(s0->isBakingComplete());
        CHECK(s0->isTextureReady());
        CHECK_EQ(TextureRendererManager::getQueuedCount(), 0u);
        {
            // one level (testRender): beginScene, setRenderTarget, camera (3), object->world, cull mode, setStaticShader, setVertexBuffer, drawTriangleFan, endScene, copy, setRenderTarget(NULL)
            std::vector<int> sequence;
            for (size_t i = 0; i < RecordingApi::log().size(); ++i) sequence.push_back(RecordingApi::log()[i].slot);
            const int expected[] = { 33, 37, 48, 49, 46, 51, 24, 43, 62, 77, 34, 38, 37 };
            CHECK(sequence == std::vector<int>(expected, expected + sizeof(expected) / sizeof(expected[0])));
        }
        CHECK(r1->isTextureReady());
        const Texture *const baked = r1->fetchTexture();
        CHECK(baked == textureOf(s0));
        baked->release();

        // the values bound by the prepare commands: SST1 index_style 0 -> texture 0, STFP skin entry 0
        {
            const StaticShader &shader = s0->getShaders()[0]->prepareToView();
            CHECK_STR(textureNameOf(shader, TXA0), "texture/t0.dds");
            uint32_t f = 0;
            CHECK(shader.getTextureFactor(TF00, f));
            CHECK_EQ(f, argbOf(skinPalette[0]));
        }

        // ---- a second renderer with the same values shares the baked texture, no new bake ---------------------------------------------------
        TextureRenderer *const r2 = t.createTextureRenderer();
        RecordingApi::log().clear();
        CHECK(r2->isTextureReady());
        CHECK_EQ(t.getSharedTextureRendererCount(), 1u);
        CHECK(static_cast<BlueprintTextureRenderer *>(r2)->getSharedTextureRenderer() == s0);
        CHECK_EQ(TextureRendererManager::getQueuedCount(), 0u);
        CHECK(RecordingApi::log().empty());

        // ---- customization data: the renderer follows the variables, keeping the previous texture until the new one is baked -----------------------
        Object owner;
        CustomizationData *const cd = new CustomizationData(owner);
        cd->fetch();
        r1->addCustomizationVariables(*cd);
        CHECK(cd->findConstVariable("/private/index_style") != nullptr);
        CHECK(cd->findConstVariable("/private/index_color_skin") != nullptr);
        const int cdRefs = cd->getReferenceCount();
        r1->setCustomizationData(cd);
        CHECK_EQ(cd->getReferenceCount(), cdRefs + 1);
        CHECK(!b1->isModified());                                                 // initial values equal the zeros
        CHECK(b1->getSharedTextureRenderer() == s0);
        setVar(*cd, "/private/index_style", 2);                                    // callback -> values [2, 0] -> bake request
        CHECK_EQ(b1->getIntValues()[0], 2);
        const BlueprintSharedTextureRenderer *const s1 = b1->getSharedTextureRenderer();
        CHECK(s1 != nullptr && s1 != s0);
        CHECK(!s1->isBakingComplete());
        CHECK(b1->getPreviousSharedTextureRenderer() == s0);
        CHECK_EQ(t.getSharedTextureRendererCount(), 2u);
        {
            const Texture *const shown = r1->fetchTexture();                       // the new texture is not ready: the previous one is shown
            CHECK(shown == textureOf(s0));
            shown->release();
        }
        CHECK(!r1->isTextureReady());
        TextureRendererManager::alter(0.0f);
        CHECK(s1->isBakingComplete());
        CHECK(r1->isTextureReady());
        CHECK(b1->getPreviousSharedTextureRenderer() == nullptr);                  // released once the new one is shown
        {
            const StaticShader &shader = s1->getShaders()[0]->prepareToView();
            CHECK_STR(textureNameOf(shader, TXA0), "texture/t2.dds");
        }
        // back to the first value: the still alive shared renderer of r2 is found again, nothing is queued
        setVar(*cd, "/private/index_style", 0);
        CHECK(b1->getSharedTextureRenderer() == s0);
        CHECK_EQ(TextureRendererManager::getQueuedCount(), 0u);
        CHECK_EQ(t.getSharedTextureRendererCount(), 1u);                           // s1 died with its last reference
        // a palette entry out of range is stored as it is (the palette operation clamps later)
        setVar(*cd, "/private/index_color_skin", 3);
        CHECK_EQ(b1->getIntValues()[1], 3);
        TextureRendererManager::alter(0.0f);
        CHECK_EQ(t.getSharedTextureRendererCount(), 2u);

        // detaching: the listener is removed and the reference dropped
        r1->setCustomizationData(nullptr);
        CHECK_EQ(cd->getReferenceCount(), cdRefs);
        setVar(*cd, "/private/index_style", 1);                                    // must not touch the renderer any more
        CHECK_EQ(b1->getIntValues()[0], 0);
        r1->setCustomizationData(cd);
        r1->setCustomizationData(cd);                                              // the same data again: nothing happens
        CHECK_EQ(cd->getReferenceCount(), cdRefs + 1);

        r1->release();                                                             // drops the listener and the reference
        CHECK_EQ(cd->getReferenceCount(), cdRefs);
        r2->release();
        TextureRendererManager::alter(0.0f);
        CHECK_EQ(t.getSharedTextureRendererCount(), 0u);
        cd->release();
        t.release();
        CHECK_EQ(TextureRendererList::getNamedTemplateCount(), 0u);
        CHECK_EQ(fakes().textures, fakes().texturesDestroyed);
        CHECK_EQ(ShaderHost::placeholderTextureLiveCount(), 0);

        // ---- a template without variables ignores the customization data ---------------------------------------------------------------------
        registerImage("texturerenderer/novars.trt", simpleSpec(false));
        const BlueprintTextureRendererTemplate &n = fetchTemplate("texturerenderer/novars.trt");
        CHECK_EQ(n.getCustomizationVariableCount(), 0);
        TextureRenderer *const rn = n.createTextureRenderer();
        CustomizationData *const cdn = new CustomizationData(owner);
        cdn->fetch();
        rn->setCustomizationData(cdn);
        CHECK_EQ(cdn->getReferenceCount(), 1);
        CHECK(rn->isTextureReady() == false);
        TextureRendererManager::alter(0.0f);
        CHECK(rn->isTextureReady());
        rn->release();
        cdn->release();
        n.release();
        teardownWorld();
    }

    // =============================================================================================================================
    void expectFatal(const char *label, const TrtSpec &spec, const char *text)
    {
        freshWorld();
        registerImage("texturerenderer/bad.trt", spec);
        bool fatal = false;
        std::string what;
        try
        {
            TextureRendererList::fetch("texturerenderer/bad.trt");
        }
        catch (const FatalException &e)
        {
            fatal = true;
            what = e.what();
        }
        ++shd::checks();
        if (!fatal || what.find(text) == std::string::npos)
            shd::failf(__FILE__, __LINE__, "%s: expected a Fatal containing '%s', got %s '%s'", label, text, fatal ? "Fatal" : "no Fatal", what.c_str());
        teardownWorld();
    }

    void testFailures()
    {
        std::printf("== unsupported data\n");
        TrtSpec base = simpleSpec(false);
        {
            TrtSpec s = base;
            s.camera = chunk("UCAM", IffWriter());
            expectFatal("UCAM", s, "add support");
        }
        {
            TrtSpec s = base;
            s.camera = chunk("XCAM", IffWriter());
            expectFatal("camera", s, "unsupported BlueprintTextureRendererTemplate camera [XCAM]");
        }
        {
            TrtSpec s = base;
            s.renderCommands = { chunk("ZZZZ", IffWriter()) };
            expectFatal("render command", s, "unsupported BlueprintTextureRenderer render command [ZZZZ]");
        }
        {
            TrtSpec s = base;
            s.renderCommands = { srsc(0, { chunk("YYYY", IffWriter()) }) };
            expectFatal("render primitive", s, "unsupported BlueprintTextureRenderer render command [YYYY]");
        }
        {
            TrtSpec s = base;
            const Bytes bad = chunk("QQQQ", IffWriter());
            const std::vector<Bytes> ops = { opNop() };
            s.prepareCommands = { pcmd(&bad, &ops, nullptr) };
            expectFatal("condition", s, "unsupported condition type [QQQQ]");
        }
        {
            TrtSpec s = base;
            const std::vector<Bytes> ops = { chunk("WWWW", IffWriter()) };
            s.prepareCommands = { pcmd(nullptr, &ops, nullptr) };
            expectFatal("operation", s, "unsupported operation type [WWWW]");
        }
        {
            TrtSpec s = base;
            s.version = "0003";
            expectFatal("version", s, "render blueprint template version [0003] not supported");
        }
        {
            // the retail 0002 loader enters a FORM 0001 (copy of the 0001 code) and so cannot read a version 0002 file; here that is a Fatal (see the deviations listed at the top of BlueprintTextureRendererTemplate.cpp)
            TrtSpec s = base;
            s.version = "0002";
            expectFatal("version 0002", s, "expected FORM 0001");
        }
        {
            // unprintable bytes in the tag are shown as '?' (isprint)
            TrtSpec s = base;
            s.renderCommands = { chunk("\x01ZZ\x7f", IffWriter()) };
            expectFatal("unprintable", s, "[?ZZ?]");
        }
    }

    void testConfig()
    {
        std::printf("== ConfigClientTextureRenderer\n");
        CHECK(!ConfigClientTextureRenderer::getDisableTextureBaking());
        ConfigFile on;
        on.loadString("[ClientTextureRenderer]\n\tdisableTextureBaking=1\n", ".");
        ConfigClientTextureRenderer::install(on);
        CHECK(ConfigClientTextureRenderer::getDisableTextureBaking());
        // disabled baking: every renderer is ready at once without touching the shared renderers
        freshWorld();
        registerImage("texturerenderer/simple.trt", simpleSpec(false));
        const BlueprintTextureRendererTemplate &t = fetchTemplate("texturerenderer/simple.trt");
        TextureRenderer *const r = t.createTextureRenderer();
        CHECK(r->isTextureReady());
        CHECK_EQ(t.getSharedTextureRendererCount(), 0u);
        r->release();
        t.release();
        teardownWorld();
        ConfigFile off;
        off.loadString("[ClientTextureRenderer]\n\tdisableTextureBaking=0\n", ".");
        ConfigClientTextureRenderer::install(off);
        CHECK(!ConfigClientTextureRenderer::getDisableTextureBaking());
        ConfigFile none;
        ConfigClientTextureRenderer::install(none);                                 // key absent: the default is false
        CHECK(!ConfigClientTextureRenderer::getDisableTextureBaking());
    }

    // SetupClientTextureRenderer::install with the two hooks of this package bound: config, list, blueprint template (loader + camera), shader primitive, manager
    void testSetup()
    {
        std::printf("== SetupClientTextureRenderer with the blueprint hooks\n");
        bindFakeGl(0x200, true);
        GraphicsOptionTags::remove();
        ShaderImplementationList::install();
        ShaderEffectList::install();
        ShaderTemplateList::install();
        StaticShaderTemplate::install(false);
        StaticShader::install();
        gl().files["palette/pc_skin.pal"] = cshdtest::paletteFile(skinPalette);
        gl().files["shader/bp_a.sht"] = cshdtest::baseSsht();
        ConfigFile cfg;
        cfg.loadString("[ClientTextureRenderer]\n\tdisableTextureBaking=1\n", ".");
        ConfigClientTextureRenderer::install(ConfigFile());
        ConfigClientTextureRenderer::setConfigSource(&cfg);
        bindBlueprintTextureRenderer();
        CHECK(!TextureRendererList::isInstalled() && !BlueprintTextureRendererTemplate::isInstalled() && !TextureRendererManager::isInstalled());
        const size_t unimplementedBefore = ShaderHost::unimplementedLog().size();
        SetupClientTextureRenderer::install();
        CHECK(ConfigClientTextureRenderer::getDisableTextureBaking());
        CHECK(TextureRendererList::isInstalled() && BlueprintTextureRendererTemplate::isInstalled() && TextureRendererManager::isInstalled() && TextureRendererShaderPrimitive::isInstalled());
        CHECK_EQ(ShaderHost::unimplementedLog().size(), unimplementedBefore);                // nothing is left unbound
        CHECK_EQ(TextureRendererList::getLoaderCount(), 1u);                                // the 'BTRT' loader
        registerImage("texturerenderer/simple.trt", simpleSpec(false));
        const BlueprintTextureRendererTemplate &t = fetchTemplate("texturerenderer/simple.trt");
        CHECK_EQ(t.getCustomizationVariableCount(), 0);
        t.release();
        TextureRendererShaderPrimitive::remove();
        BlueprintTextureRendererTemplate::remove();
        TextureRendererManager::remove();
        TextureRendererList::remove();
        ConfigClientTextureRenderer::setConfigSource(nullptr);
        ConfigClientTextureRenderer::install(ConfigFile());
        CHECK(!BlueprintTextureRendererTemplate::isInstalled());
        StaticShader::remove();
        StaticShaderTemplate::remove();
        ShaderTemplateList::remove();
        ShaderEffectList::remove();
        ShaderImplementationList::remove();
        // an unbound install logs UNIMPLEMENTED for the two steps (never a silent success): the argument-less config install without a ConfigFile
        ConfigClientTextureRenderer::install();
        CHECK(!ConfigClientTextureRenderer::getDisableTextureBaking());
    }
}

LONG WINAPI crashFilter(EXCEPTION_POINTERS *e)
{
    std::printf("CRASH code=%08lx eip=%p access=%p\n", e->ExceptionRecord->ExceptionCode, e->ExceptionRecord->ExceptionAddress,
                e->ExceptionRecord->NumberParameters > 1 ? reinterpret_cast<void *>(e->ExceptionRecord->ExceptionInformation[1]) : nullptr);
    // stack scan: every word that points into the image's text section (the build uses /O2 without frame pointers)
    const uintptr_t base = reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr));
    const uintptr_t *sp = reinterpret_cast<const uintptr_t *>(SWG_CTX_SP(*e->ContextRecord));
    int printed = 0;
    for (int k = 0; k < 600 && printed < 60; ++k)
        if (sp[k] > base + 0x1000 && sp[k] < base + 0x300000)
        {
            std::printf(" %p", reinterpret_cast<void *>(sp[k]));
            ++printed;
        }
    std::printf("\nbase=%p\n", GetModuleHandleA(nullptr));
    std::fflush(stdout);
    return EXCEPTION_EXECUTE_HANDLER;
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    SetUnhandledExceptionFilter(&crashFilter);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    installProcess();
    testLoadStructure();
    testPrepare();
    testVariables();
    testRender();
    testRenderers();
    testFailures();
    testConfig();
    testSetup();
    std::printf("blueprint_unit_test: %d checks, %d failures\n", shd::checks(), shd::failures());
    std::fflush(stdout);
    TerminateProcess(GetCurrentProcess(), shd::failures() == 0 ? 0u : 1u);
    return shd::failures() == 0 ? 0 : 1;
}
