// texture_renderer_unit_test.cpp -- behaviour tests of the clientTextureRenderer core: TextureRendererTemplate / TextureRendererList / TextureRenderer /
// TextureRendererManager / TextureRendererShaderPrimitive / SetupClientTextureRenderer.
//
// Expected values are derived by hand or are literal numbers chosen here; they are never produced
// by running the code under test on itself.
#include "../customizableShader/CshdTestSupport.h"

#include "CrcStrings.h"
#include "ExitChain.h"
#include "Iff.h"
#include "MemoryBlockManager.h"
#include "PerThreadData.h"
#include "SetupClientTextureRenderer.h"
#include "ShaderEffectList.h"
#include "ShaderImplementationList.h"
#include "ShaderTemplateList.h"
#include "StaticShaderTemplate.h"
#include "TextureRenderer.h"
#include "TextureRendererList.h"
#include "TextureRendererManager.h"
#include "TextureRendererShaderPrimitive.h"
#include "TextureRendererTemplate.h"
#include "clientGraphics/GraphicsOptionTags.h"

#include <memory>

using namespace shd;
using namespace cshdtest;

namespace
{
    int g_templateLive = 0, g_rendererLive = 0, g_primitiveLive = 0;
    int g_loaderCalls = 0;
    std::string g_lastLoaderName;
    const Tag TSTT = TAG_STR("TSTT");
    const Tag TSTU = TAG_STR("TSTU");

    // ---- a concrete template / renderer (the retail ones are BlueprintTextureRendererTemplate / BlueprintTextureRenderer) -------------------------------
    class TestRenderer;
    class TestTemplate : public TextureRendererTemplate
    {
    public:
        TestTemplate(const char *name, int w, int h) : TextureRendererTemplate(name), m_customizationCalls(0)
        {
            ++g_templateLive;
            setDestinationPreferredWidth(w);
            setDestinationPreferredHeight(h);
            setDestinationRuntimeFormats(nullptr, 0);
        }
        virtual ~TestTemplate() { --g_templateLive; }
        void addMoreFormats() { const TextureFormat f[2] = { TF_DXT1, TF_DXT5 }; setDestinationRuntimeFormats(f, 2); }
        virtual TextureRenderer *createTextureRenderer() const;
        virtual void addCustomizationVariables(CustomizationData &) const { ++m_customizationCalls; }
        virtual int getCustomizationVariableCount() const { return 0; }
        virtual const std::string &getCustomizationVariableName(int) const { static std::string s; return s; }
        virtual bool isCustomizationVariablePrivate(int) const { return false; }
        virtual CustomizationVariable *createCustomizationVariable(int) const { return nullptr; }
        mutable int m_customizationCalls;
    };

    std::vector<int> g_renderLog;          // ids in render() order
    class TestRenderer : public TextureRenderer
    {
    public:
        TestRenderer(const TextureRendererTemplate &t, int id) : TextureRenderer(t), m_id(id), m_renderResult(true), m_ready(true), m_customizationData(nullptr), m_addCalls(0)
        {
            ++g_rendererLive;
            m_textureName = "texture/render" + std::to_string(id) + ".dds";
        }
        virtual ~TestRenderer() { --g_rendererLive; }
        virtual bool render() { g_renderLog.push_back(m_id); return m_renderResult; }
        virtual void setCustomizationData(CustomizationData *cd) { m_customizationData = cd; g_callLog.push_back("trSet" + std::to_string(m_id)); }
        virtual void addCustomizationVariables(CustomizationData &) const { ++m_addCalls; g_callLog.push_back("trAdd" + std::to_string(m_id)); }
        virtual const Texture *fetchTexture() const { return ShaderHost::services().fetchTextureByName(m_textureName.c_str()); }
        virtual bool isTextureReady() const { return m_ready; }
        int m_id;
        bool m_renderResult;
        bool m_ready;
        CustomizationData *m_customizationData;
        mutable int m_addCalls;
        std::string m_textureName;
        static std::vector<std::string> g_callLog;
    };
    std::vector<std::string> TestRenderer::g_callLog;

    TextureRenderer *TestTemplate::createTextureRenderer() const { return new TestRenderer(*this, 99); }

    TextureRendererTemplate *loadTest(Iff *iff, const char *name)
    {
        ++g_loaderCalls;
        g_lastLoaderName = name;
        iff->enterForm(TSTT);
        iff->enterChunk(TAG_STR("INFO"));
        const int w = iff->read_int32();
        const int h = iff->read_int32();
        iff->exitChunk();
        iff->exitForm();
        return new TestTemplate(name, w, h);
    }
    int g_otherLoaderCalls = 0;
    TextureRendererTemplate *loadOther(Iff *iff, const char *name)
    {
        ++g_otherLoaderCalls;
        iff->enterForm(TSTT);
        iff->exitForm();
        return new TestTemplate(name, 1, 1);
    }

    Bytes trtFile(int w, int h, uint32_t formTag = TSTT)
    {
        IffWriter info; info.put32(static_cast<uint32_t>(w)).put32(static_cast<uint32_t>(h));
        IffWriter body; body.putBE(formTag);
        Bytes chunkBytes = chunk("INFO", info);
        IffWriter f;
        f.putTag("FORM").putBE(static_cast<uint32_t>(4 + chunkBytes.size())).putBE(formTag).putBytes(chunkBytes);
        return f.bytes();
    }

    void freshWorld()
    {
        bindFakeGl(0x200, true);
        g_loaderCalls = 0; g_otherLoaderCalls = 0; g_renderLog.clear(); TestRenderer::g_callLog.clear();
        TextureRendererList::install();
        TextureRendererList::registerTemplateLoader(TSTT, loadTest);
    }
    void teardownWorld()
    {
        TextureRendererList::remove();
        CHECK_EQ(g_templateLive, 0);
        CHECK_EQ(g_rendererLive, 0);
        CHECK_EQ(ShaderHost::placeholderTextureLiveCount(), 0);
    }

    // =================================================================================================================================
    void testTemplate()
    {
        freshWorld();
        gl().files["texturerenderer/a.trt"] = trtFile(64, 32);
        const int warn0 = FoundationDebug::getWarningCount();
        const TextureRendererTemplate *t = TextureRendererList::fetch("TextureRenderer/A.trt");       // spelling differs: normalised by CrcLowerString
        CHECK(t != nullptr);
        CHECK_EQ(g_loaderCalls, 1);
        CHECK_STR(g_lastLoaderName.c_str(), "texturerenderer/a.trt");
        CHECK_EQ(t->getReferenceCount(), 1);
        CHECK_EQ(t->getDestinationPreferredWidth(), 64);
        CHECK_EQ(t->getDestinationPreferredHeight(), 32);
        CHECK_STR(t->getCrcName().getString(), "texturerenderer/a.trt");
        CHECK_EQ(TextureRendererList::getNamedTemplateCount(), 1);
        // ignores its arguments and appends TF_ARGB_8888
        CHECK_EQ(t->getDestinationRuntimeFormatCount(), 1);
        CHECK_EQ(t->getDestinationRuntimeFormat(0), TF_ARGB_8888);
        const_cast<TestTemplate *>(static_cast<const TestTemplate *>(t))->addMoreFormats();
        CHECK_EQ(t->getDestinationRuntimeFormatCount(), 2);
        CHECK_EQ(t->getDestinationRuntimeFormat(1), TF_ARGB_8888);

        // cached: a second fetch (either spelling, either overload) returns the same object and does not load again
        const TextureRendererTemplate *t2 = TextureRendererList::fetch("texturerenderer/a.trt");
        const TemporaryCrcString crc("TEXTURERENDERER/A.TRT", true);
        const TextureRendererTemplate *t3 = TextureRendererList::fetch(crc);
        CHECK(t2 == t && t3 == t);
        CHECK_EQ(g_loaderCalls, 1);
        CHECK_EQ(t->getReferenceCount(), 3);
        t->release(); t->release();
        CHECK_EQ(t->getReferenceCount(), 1);
        CHECK_EQ(g_templateLive, 1);
        t->release();                                     // last reference: removed from the list and deleted
        CHECK_EQ(g_templateLive, 0);
        CHECK_EQ(TextureRendererList::getNamedTemplateCount(), 0);
        CHECK_EQ(FoundationDebug::getWarningCount(), warn0);

        // a new fetch loads again
        const TextureRendererTemplate *again = TextureRendererList::fetch("texturerenderer/a.trt");
        CHECK(again != nullptr && g_loaderCalls == 2);
        again->release();

        // a file that does not exist: Warning "failed to load TextureRendererTemplate [%s]" and NULL
        CHECK(TextureRendererList::fetch("texturerenderer/missing.trt") == nullptr);
        CHECK_EQ(FoundationDebug::getWarningCount(), warn0 + 1);
        CHECK_EQ(TextureRendererList::getNamedTemplateCount(), 0);
        teardownWorld();
    }

    void testListLoaders()
    {
        freshWorld();
        CHECK_EQ(TextureRendererList::getLoaderCount(), 1);
        // std::map::insert: the first loader registered for a tag stays
        TextureRendererList::registerTemplateLoader(TSTT, loadOther);
        CHECK_EQ(TextureRendererList::getLoaderCount(), 1);
        gl().files["texturerenderer/b.trt"] = trtFile(8, 8);
        const TextureRendererTemplate *t = TextureRendererList::fetch("texturerenderer/b.trt");
        CHECK(t && g_loaderCalls == 1 && g_otherLoaderCalls == 0);
        t->release();
        // a tag without a loader: retail dereferences the end node; here a Fatal
        gl().files["texturerenderer/c.trt"] = trtFile(8, 8, TSTU);
        bool fatal = false;
        try { TextureRendererList::fetch("texturerenderer/c.trt"); } catch (const std::exception &) { fatal = true; }
        CHECK(fatal);
        // deregister: a second deregister (not registered) is silent
        TextureRendererList::deregisterTemplateLoader(TSTT);
        TextureRendererList::deregisterTemplateLoader(TSTT);
        CHECK_EQ(TextureRendererList::getLoaderCount(), 0);
        fatal = false;
        try { TextureRendererList::fetch("texturerenderer/b.trt"); } catch (const std::exception &) { fatal = true; }
        CHECK(fatal);
        TextureRendererList::registerTemplateLoader(TSTT, loadOther);
        const TextureRendererTemplate *o = TextureRendererList::fetch("texturerenderer/b.trt");
        CHECK(o && g_otherLoaderCalls == 1);
        o->release();
        teardownWorld();
    }

    void testListFetchIff()
    {
        freshWorld();
        // fetch(Iff *): the loader gets an empty name, the template is not entered in the named map
        Iff iff(trtFile(16, 4));
        const TextureRendererTemplate *t = TextureRendererList::fetch(&iff);
        CHECK(t != nullptr);
        CHECK_STR(g_lastLoaderName.c_str(), "");
        CHECK_EQ(t->getReferenceCount(), 1);
        CHECK_EQ(TextureRendererList::getNamedTemplateCount(), 0);
        CHECK_EQ(t->getDestinationPreferredWidth(), 16);
        t->release();                                      // removeFromList finds nothing: harmless
        CHECK_EQ(g_templateLive, 0);
        // two unnamed templates with the same (empty) name coexist
        Iff a(trtFile(1, 1)), b(trtFile(2, 2));
        const TextureRendererTemplate *ta = TextureRendererList::fetch(&a);
        const TextureRendererTemplate *tb = TextureRendererList::fetch(&b);
        CHECK(ta != tb && g_templateLive == 2);
        ta->release(); tb->release();
        teardownWorld();
    }

    void testRenderer()
    {
        freshWorld();
        gl().files["texturerenderer/r.trt"] = trtFile(4, 4);
        const TextureRendererTemplate *t = TextureRendererList::fetch("texturerenderer/r.trt");
        CHECK_EQ(t->getReferenceCount(), 1);
        TestRenderer *r = new TestRenderer(*t, 1);
        CHECK_EQ(t->getReferenceCount(), 2);              // the renderer fetches its template
        CHECK_EQ(r->getReferenceCount(), 0);
        CHECK(&r->getTextureRendererTemplate() == t);
        r->fetch(); r->fetch();
        CHECK_EQ(r->getReferenceCount(), 2);
        r->release();
        CHECK_EQ(g_rendererLive, 1);
        r->release();                                      // zero -> deleted, which releases the template
        CHECK_EQ(g_rendererLive, 0);
        CHECK_EQ(t->getReferenceCount(), 1);
        // the template can be the last owner: dropping the list's reference while a renderer lives keeps it
        TestRenderer *r2 = new TestRenderer(*t, 2);
        r2->fetch();
        t->release();                                      // 2 -> 1: still alive
        CHECK_EQ(g_templateLive, 1);
        r2->release();                                     // renderer dies, template reaches 0 and unregisters
        CHECK_EQ(g_templateLive, 0);
        CHECK_EQ(TextureRendererList::getNamedTemplateCount(), 0);
        teardownWorld();
    }

    void testManager()
    {
        freshWorld();
        TextureRendererManager::install();
        gl().files["texturerenderer/m.trt"] = trtFile(4, 4);
        const TextureRendererTemplate *t = TextureRendererList::fetch("texturerenderer/m.trt");
        TestRenderer *a = new TestRenderer(*t, 1), *b = new TestRenderer(*t, 2), *c = new TestRenderer(*t, 3);
        a->fetch(); b->fetch(); c->fetch();               // the test's own references
        TextureRendererManager::alter(0.1f);               // empty queue: nothing happens
        CHECK(g_renderLog.empty());

        TextureRendererManager::submitTextureRenderer(a);
        TextureRendererManager::submitTextureRenderer(b);
        TextureRendererManager::submitTextureRenderer(a);  // already queued: ignored, no extra reference
        TextureRendererManager::submitTextureRenderer(c);
        CHECK_EQ(TextureRendererManager::getQueuedCount(), 3);
        CHECK_EQ(a->getReferenceCount(), 2);
        CHECK_EQ(b->getReferenceCount(), 2);
        b->m_renderResult = false;                         // b cannot render yet
        TextureRendererManager::alter(0.1f);
        CHECK_EQ(g_renderLog.size(), 3);
        CHECK(g_renderLog[0] == 1 && g_renderLog[1] == 2 && g_renderLog[2] == 3);   // submission order
        CHECK_EQ(TextureRendererManager::getQueuedCount(), 1);                       // only b stays
        CHECK_EQ(a->getReferenceCount(), 1);               // released by the manager
        CHECK_EQ(c->getReferenceCount(), 1);
        CHECK_EQ(b->getReferenceCount(), 2);
        // next frame b is retried; succeeding it is dropped
        g_renderLog.clear();
        TextureRendererManager::alter(0.1f);
        CHECK_EQ(g_renderLog.size(), 1);
        CHECK_EQ(TextureRendererManager::getQueuedCount(), 1);
        b->m_renderResult = true;
        TextureRendererManager::alter(0.1f);
        CHECK_EQ(TextureRendererManager::getQueuedCount(), 0);
        CHECK_EQ(b->getReferenceCount(), 1);
        // a renderer that is only held by the queue dies when it renders successfully
        TestRenderer *d = new TestRenderer(*t, 4);
        TextureRendererManager::submitTextureRenderer(d);
        CHECK_EQ(d->getReferenceCount(), 1);
        CHECK_EQ(g_rendererLive, 4);
        TextureRendererManager::alter(0.1f);
        CHECK_EQ(g_rendererLive, 3);
        // remove(): everything still queued is released
        b->m_renderResult = false;
        TextureRendererManager::submitTextureRenderer(b);
        CHECK_EQ(b->getReferenceCount(), 2);
        TextureRendererManager::remove();
        CHECK_EQ(b->getReferenceCount(), 1);
        a->release(); b->release(); c->release();
        t->release();
        teardownWorld();
    }

    // ---- a ShaderPrimitive whose static shader comes from a real SSHT -------------------------------------------------------------------------
    struct FakeCollisionInfo {};
    SoftwareBlendSkeletalShaderPrimitive *const kSoftwareSentinel = reinterpret_cast<SoftwareBlendSkeletalShaderPrimitive *>(static_cast<uintptr_t>(0x1234));
    class FakePrimitive : public ShaderPrimitive
    {
    public:
        explicit FakePrimitive(const Shader *shader) : m_shader(shader), m_ready(true), m_prepareCalls(0) { ++g_primitiveLive; }
        virtual ~FakePrimitive() { --g_primitiveLive; m_shader->release(); }
        virtual void getCostEstimate(int &v, int &t, float &c) const { v = 11; t = 22; c = 3.5f; TestRenderer::g_callLog.push_back("cost"); }
        virtual float alter(float time) { TestRenderer::g_callLog.push_back("alter"); return time * 2.0f; }
        virtual const StaticShader &prepareToView() const { ++m_prepareCalls; return *m_shader->getStaticShader(); }
        virtual const Vector getPosition_w() const { return Vector(1.0f, 2.0f, 3.0f); }
        virtual float getDepthSquaredSortKey() const { return 42.0f; }
        virtual int getVertexBufferSortKey() const { return 7; }
        virtual void prepareToDraw() const { TestRenderer::g_callLog.push_back("prepareToDraw"); }
        virtual void draw() const { TestRenderer::g_callLog.push_back("draw"); }
        virtual void setCustomizationData(CustomizationData *) { TestRenderer::g_callLog.push_back("spSet"); }
        virtual void addCustomizationVariables(CustomizationData &) const { TestRenderer::g_callLog.push_back("spAdd"); }
        virtual void calculateSkinnedGeometryNow() { TestRenderer::g_callLog.push_back("skin"); }
        virtual void setSkinningMode(SkinningMode mode) { TestRenderer::g_callLog.push_back("mode" + std::to_string(static_cast<int>(mode))); }
        virtual bool isReady() const { return m_ready; }
        virtual bool collide(const Vector &, const Vector &, CollisionInfo &) const { TestRenderer::g_callLog.push_back("collide"); return true; }
        virtual SoftwareBlendSkeletalShaderPrimitive *asSoftwareBlendSkeletalShaderPrimitive() { return kSoftwareSentinel; }
        virtual SoftwareBlendSkeletalShaderPrimitive const *asSoftwareBlendSkeletalShaderPrimitive() const { return nullptr; }     // not reached: the wrapper calls the non-const slot
        const Shader *m_shader;
        bool m_ready;
        mutable int m_prepareCalls;
    };

    void testShaderPrimitive()
    {
        freshWorld();
        ShaderImplementationList::install();
        ShaderEffectList::install();
        ShaderTemplateList::install();
        StaticShaderTemplate::install(false);
        StaticShader::install();
        TextureRendererManager::install();
        gl().files["shader/base.sht"] = baseSsht();
        gl().files["texturerenderer/p.trt"] = trtFile(4, 4);

        // not installed -> Fatal (the retail operator new would dereference a NULL MemoryBlockManager)
        {
            const ShaderTemplate *st = ShaderTemplateList::fetch("shader/base.sht");
            bool fatal = false;
            try { TextureRendererShaderPrimitive *p = new TextureRendererShaderPrimitive(new FakePrimitive(st->fetchModifiableShader())); delete p; } catch (const std::exception &) { fatal = true; }
            CHECK(fatal);
            st->release();
        }
        TextureRendererShaderPrimitive::install();
        CHECK(TextureRendererShaderPrimitive::isInstalled());

        const ShaderTemplate *st = ShaderTemplateList::fetch("shader/base.sht");
        const TextureRendererTemplate *tt = TextureRendererList::fetch("texturerenderer/p.trt");
        TestRenderer *r0 = new TestRenderer(*tt, 10), *r1 = new TestRenderer(*tt, 11), *r2 = new TestRenderer(*tt, 12);
        r0->fetch(); r1->fetch(); r2->fetch();

        FakePrimitive *fake = new FakePrimitive(st->fetchModifiableShader());
        TextureRendererShaderPrimitive::TextureRendererVector renderers;
        TextureRendererShaderPrimitive::TagVector tags;
        renderers.push_back(r0); tags.push_back(TAG_STR("TXA0"));
        renderers.push_back(r1); tags.push_back(TAG_STR("NOPE"));         // the shader has no such texture: dropped
        renderers.push_back(r2); tags.push_back(TAG_STR("TXB0"));
        TextureRendererShaderPrimitive *p = new TextureRendererShaderPrimitive(fake, renderers, tags);
        CHECK_EQ(fake->m_prepareCalls, 1);                               // the constructor asks the primitive for its static shader once
        CHECK_EQ(p->getTextureRendererCount(), 2);
        CHECK(p->getTextureRenderer(0) == r0 && p->getTextureTag(0) == TAG_STR("TXA0"));
        CHECK(p->getTextureRenderer(1) == r2 && p->getTextureTag(1) == TAG_STR("TXB0"));
        CHECK_EQ(r0->getReferenceCount(), 2);
        CHECK_EQ(r1->getReferenceCount(), 1);                            // not retained
        CHECK_EQ(r2->getReferenceCount(), 2);
        CHECK(&p->getRealShaderPrimitive() == fake);
        const TextureRendererShaderPrimitive *cp = p;
        CHECK(&cp->getRealShaderPrimitive() == fake);

        //-- prepareToView: the renderers' textures are assigned to their shader slots
        const StaticShader &view = p->prepareToView();
        CHECK(&view == fake->m_shader->getStaticShader());
        CHECK_STR(textureNameOf(view, TAG_STR("TXA0")), "texture/render10.dds");
        CHECK_STR(textureNameOf(view, TAG_STR("TXB0")), "texture/render12.dds");
        CHECK_EQ(fake->m_prepareCalls, 2);

        //-- everything else forwards to the wrapped primitive
        int vertices = 0, triangles = 0; float complexity = 0;
        p->getCostEstimate(vertices, triangles, complexity);
        CHECK(vertices == 11 && triangles == 22 && complexity == 3.5f);
        CHECK(p->alter(1.5f) == 3.0f);
        CHECK(p->getPosition_w() == Vector(1.0f, 2.0f, 3.0f));
        CHECK(p->getDepthSquaredSortKey() == 42.0f);
        CHECK_EQ(p->getVertexBufferSortKey(), 7);
        TestRenderer::g_callLog.clear();
        p->prepareToDraw(); p->draw(); p->calculateSkinnedGeometryNow(); p->setSkinningMode(ShaderPrimitive::SM_softSkinning);
        FakeCollisionInfo fci;
        CHECK(p->collide(Vector(), Vector(), reinterpret_cast<CollisionInfo &>(fci)));
        const char *const expectedCalls[] = { "prepareToDraw", "draw", "skin", "mode2", "collide" };
        CHECK_EQ(TestRenderer::g_callLog.size(), 5);
        for (size_t i = 0; i < 5 && i < TestRenderer::g_callLog.size(); ++i) CHECK_STR(TestRenderer::g_callLog[i].c_str(), expectedCalls[i]);

        //-- customization: renderers first (in order), then the primitive
        TestRenderer::g_callLog.clear();
        p->setCustomizationData(nullptr);
        p->addCustomizationVariables(*static_cast<CustomizationData *>(nullptr));
        const char *const expectedCust[] = { "trSet10", "trSet12", "spSet", "trAdd10", "trAdd12", "spAdd" };
        CHECK_EQ(TestRenderer::g_callLog.size(), 6);
        for (size_t i = 0; i < 6 && i < TestRenderer::g_callLog.size(); ++i) CHECK_STR(TestRenderer::g_callLog[i].c_str(), expectedCust[i]);

        //-- isReady: the primitive and every renderer
        CHECK(p->isReady());
        r2->m_ready = false;
        CHECK(!p->isReady());
        r2->m_ready = true;
        fake->m_ready = false;
        CHECK(!p->isReady());
        fake->m_ready = true;
        CHECK(p->isReady());

        //-- downcasts: the software-blend queries go to the wrapped primitive (non-const slot for both overloads), the texture-renderer queries return this
        CHECK(p->asSoftwareBlendSkeletalShaderPrimitive() == kSoftwareSentinel);
        CHECK(cp->asSoftwareBlendSkeletalShaderPrimitive() == kSoftwareSentinel);
        CHECK(p->asTextureRendererShaderPrimitive() == p);
        CHECK(cp->asTextureRendererShaderPrimitive() == p);
        ShaderPrimitive *base = p;
        CHECK(base->asTextureRendererShaderPrimitive() == p);

        //-- addTextureRenderer fetches
        p->addTextureRenderer(*r1, TAG_STR("TXA0"));
        CHECK_EQ(r1->getReferenceCount(), 2);
        CHECK_EQ(p->getTextureRendererCount(), 3);

        //-- destruction: renderers released, the wrapped primitive deleted
        CHECK_EQ(g_primitiveLive, 1);
        delete p;
        CHECK_EQ(g_primitiveLive, 0);
        CHECK_EQ(r0->getReferenceCount(), 1);
        CHECK_EQ(r1->getReferenceCount(), 1);
        CHECK_EQ(r2->getReferenceCount(), 1);

        //-- the single-argument constructor starts with no renderers
        TextureRendererShaderPrimitive *q = new TextureRendererShaderPrimitive(new FakePrimitive(st->fetchModifiableShader()));
        CHECK_EQ(q->getTextureRendererCount(), 0);
        CHECK(q->isReady());
        delete q;
        CHECK_EQ(g_primitiveLive, 0);

        r0->release(); r1->release(); r2->release();
        tt->release();
        st->release();
        TextureRendererShaderPrimitive::remove();
        TextureRendererManager::remove();
        StaticShader::remove();
        StaticShaderTemplate::remove();
        ShaderTemplateList::remove();
        ShaderEffectList::remove();
        ShaderImplementationList::remove();
        teardownWorld();
        CHECK_EQ(g_primitiveLive, 0);
    }

    // ---- SetupClientTextureRenderer ---------------------------------------------------------------------------------------------------------
    std::vector<std::string> g_installLog;
    void configInstall() { g_installLog.push_back("config"); CHECK(!TextureRendererList::isInstalled()); }
    void blueprintInstall()
    {
        g_installLog.push_back("blueprint");
        CHECK(TextureRendererList::isInstalled());                       // the list is installed first
        CHECK(!TextureRendererShaderPrimitive::isInstalled());
    }

    void testSetup()
    {
        bindFakeGl(0x200, false);
        // unbound steps are reported, never silently skipped
        const size_t unimplemented0 = ShaderHost::unimplementedLog().size();
        SetupClientTextureRenderer::install();
        CHECK(TextureRendererList::isInstalled() && TextureRendererShaderPrimitive::isInstalled() && TextureRendererManager::isInstalled());
        CHECK_EQ(ShaderHost::unimplementedLog().size(), unimplemented0 + 2);
        TextureRendererManager::remove();
        TextureRendererShaderPrimitive::remove();
        TextureRendererList::remove();
        CHECK(!TextureRendererList::isInstalled() && !TextureRendererShaderPrimitive::isInstalled() && !TextureRendererManager::isInstalled());

        // bound: the order is config, list, blueprint template, shader primitive, manager
        SetupClientTextureRenderer::setConfigInstall(configInstall);
        SetupClientTextureRenderer::setBlueprintTextureRendererTemplateInstall(blueprintInstall);
        SetupClientTextureRenderer::install();
        CHECK_EQ(g_installLog.size(), 2);
        CHECK(g_installLog.size() == 2 && g_installLog[0] == "config" && g_installLog[1] == "blueprint");
        CHECK(TextureRendererList::isInstalled() && TextureRendererShaderPrimitive::isInstalled() && TextureRendererManager::isInstalled());
        CHECK_EQ(ShaderHost::unimplementedLog().size(), unimplemented0 + 2);   // nothing new
        TextureRendererManager::remove();
        TextureRendererShaderPrimitive::remove();
        TextureRendererList::remove();
        SetupClientTextureRenderer::setConfigInstall(nullptr);
        SetupClientTextureRenderer::setBlueprintTextureRendererTemplateInstall(nullptr);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setThrowOnFatal(true);
    PerThreadData::install();
    MemoryBlockManager::install(false);
    PersistentCrcString::install();
    CrcLowerString::install();
    testTemplate();
    testListLoaders();
    testListFetchIff();
    testRenderer();
    testManager();
    testShaderPrimitive();
    testSetup();
    std::printf("texture_renderer_unit_test: %d checks, %d failures\n", checks(), failures());
    return failures() ? 1 : 0;
}
