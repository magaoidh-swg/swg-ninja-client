// w20_02_appearance_test -- the two bindings of the skeletal animation library that need the skeletal appearance library, on SYNTHETIC files:
//   * BasicSkeletonTemplate::createSkeleton(TransformAnimationResolver &) ("return new Skeleton(*this, resolver)", defined next to the Skeleton class),
//   * SkeletalMeshGeneratorTemplate::createAppearance and the mesh generator's vtable slot 4: a SkeletalAppearanceTemplate that shows the .mgn on
//     its first referenced skeleton, its SkeletalAppearance2 built at once; the mesh library reaches the appearance library through MeshAssetServices::createAppearance,
//     which SkeletalAppearanceTemplate::install binds.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "AnimationEnvironment.h"
#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "CompositeMesh.h"
#include "CompressedQuaternion.h"
#include "ExitChain.h"
#include "ExtentList.h"
#include "Fatal.h"
#include "MeshGeneratorTemplate.h"
#include "Object.h"
#include "OcclusionZoneSet.h"
#include "PerThreadData.h"
#include "Random.h"
#include "SetupAnimationControllers.h"
#include "SetupClientSkeletalAnimation.h"
#include "SetupStateGraph.h"
#include "SkeletalAppearance2.h"
#include "SkeletalAppearanceTemplate.h"
#include "SkeletalMeshGenerator.h"
#include "SkeletalMeshGeneratorTemplate.h"
#include "Skeleton.h"
#include "SkeletonTemplate.h"
#include "SyntheticAnimations.h"
#include "SyntheticMeshes.h"
#include "Transform.h"
#include "TransformAnimationResolver.h"
#include "clientGraphics/SystemVertexBuffer.h"

#include <cstdio>
#include <cstring>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

static int g_failures = 0;
static int g_checks = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_failures; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)

static std::map<std::string, std::vector<uint8_t> > g_files;
static bool mapReader(const char *path, std::vector<uint8_t> &bytes)
{
    std::map<std::string, std::vector<uint8_t> >::const_iterator it = g_files.find(path);
    if (it == g_files.end())
        return false;
    bytes = it->second;
    return true;
}
static bool mapExists(const char *path) { return g_files.find(path) != g_files.end(); }

// a resolver host without animation controllers (the pose is the bind pose)
struct PlainHost : public TransformAnimationResolver::Host
{
    AnimationEnvironment env;
    virtual bool shouldCreateAnimationController() const { return false; }
    virtual TransformAnimationController *createAnimationController(const CrcString &, const TransformNameMap &, AnimationEnvironment &, SkeletalAppearance2 *, int, const AnimationStatePath &) const { return nullptr; }
    virtual AnimationEnvironment &getAnimationEnvironment() { return env; }
    virtual SkeletalAppearance2 *getSkeletalAppearance() { return nullptr; }
    virtual void alterAppearance(float) {}
};

static std::vector<uint8_t> makeSkt(const std::vector<std::pair<std::string, int> > &joints)
{
    Synth::SktSpec s;
    for (size_t i = 0; i < joints.size(); ++i)
    {
        s.names.push_back(joints[i].first);
        s.parents.push_back(joints[i].second);
        s.pre.push_back(Quaternion::identity);
        s.post.push_back(Quaternion::identity);
        s.bindRot.push_back(Quaternion::identity);
        s.bindTrans.push_back(Vector(0, static_cast<float>(i), 0));
        s.order.push_back(0);
    }
    return Synth::buildSktm(s, 2);
}

// ---------------------------------------------------------------------------------------------------------------------------------- createSkeleton
static void testCreateSkeleton()
{
    g_files["appearance/skeleton/body.skt"] = makeSkt({ { "root", -1 }, { "hip", 0 }, { "head", 1 } });
    PlainHost host;
    TransformAnimationResolver resolver(host);
    const SkeletonTemplate *const bodyTemplate = SkeletonTemplateList::fetch(PersistentCrcString("appearance/skeleton/body.skt", true));
    CHECK(bodyTemplate != nullptr);
    if (!bodyTemplate)
        return;
    TransformAnimationResolver::SkeletonTemplateVector templates;
    templates.push_back(bodyTemplate);
    resolver.specifySkeletonTemplates(templates);
    const BasicSkeletonTemplate *const body = bodyTemplate->fetchBasicSkeletonTemplate(0);

    Skeleton *const skeleton = body->createSkeleton(resolver);
    CHECK(skeleton != nullptr && skeleton->getTransformCount() == 3 && skeleton->getSegmentCount() == 1);
    CHECK(&skeleton->getSegment(0)->getSkeletonTemplate() == body);
    Skeleton *const again = createSkeletonFromTemplate(*body, resolver);          // the old free function forwards to the member
    CHECK(again != nullptr && again != skeleton && again->getTransformCount() == 3);
    delete again;
    delete skeleton;
    body->release();
}

// ---------------------------------------------------------------------------------------------------------------------------------- createAppearance
static void testCreateAppearance()
{
    CHECK(MeshAssetServices::createAppearance != nullptr);                        // bound by SkeletalAppearanceTemplate::install

    // a mesh generator over the body skeleton: three vertices, no shaders (nothing to draw, nothing to fetch)
    SynthMesh::MgnSpec spec;
    spec.version = 3;
    spec.skeletons = { "appearance/skeleton/body.skt" };
    spec.transforms = { "root", "hip", "head" };
    spec.positions = { Vector(0, 0, 0), Vector(0, 1, 0), Vector(0, 2, 0) };
    spec.weights = { { { 0, 1.0f } }, { { 1, 1.0f } }, { { 2, 1.0f } } };
    spec.normals = { Vector(0, 0, 1) };
    g_files["mesh/w20_body.mgn"] = SynthMesh::buildMgn(spec);

    SynthMesh::MgnSpec orphan = spec;                                              // a mesh generator that references no skeleton: no appearance
    orphan.skeletons.clear();
    g_files["mesh/w20_orphan.mgn"] = SynthMesh::buildMgn(orphan);

    const MeshGeneratorTemplate *const baseTemplate = MeshGeneratorTemplateList::fetch(PersistentCrcString("mesh/w20_body.mgn", true));
    const SkeletalMeshGeneratorTemplate *const mgnTemplate = dynamic_cast<const SkeletalMeshGeneratorTemplate *>(baseTemplate);
    CHECK(mgnTemplate != nullptr && mgnTemplate->getReferencedSkeletonTemplateCount() == 1);
    if (!mgnTemplate)
        return;

    Appearance *const appearance = mgnTemplate->createAppearance();
    CHECK(appearance != nullptr);
    if (appearance)
    {
        SkeletalAppearance2 *const skeletal = dynamic_cast<SkeletalAppearance2 *>(appearance);
        CHECK(skeletal != nullptr);
        if (skeletal)
        {
            CHECK(skeletal->getSkeletonLodCount() == 1);
            CHECK(!skeletal->isLodDirty(0));                                       // rebuilt at once
            CHECK(skeletal->getSkeleton(0).getTransformCount() == 3);
            const SkeletalAppearanceTemplate &sat = skeletal->getSkeletalAppearanceTemplate();
            CHECK(sat.getMeshGeneratorCount() == 1 && std::strcmp(sat.getMeshGeneratorName(0).getString(), "mesh/w20_body.mgn") == 0);
            CHECK(sat.getSkeletonTemplateCount() == 1 && std::strcmp(sat.getSkeletonTemplateName(sat.getSkeletonTemplateInfo(0)).getString(), "appearance/skeleton/body.skt") == 0);
            CHECK(!sat.shouldCreateAnimationController());
        }
        delete appearance;
    }

    // the generator instance's vtable slot 4 asks its template
    MeshGenerator *const generator = mgnTemplate->createMeshGenerator();
    CHECK(generator != nullptr);
    if (generator)
    {
        generator->fetch();
        Appearance *const viaGenerator = generator->createAppearance();
        CHECK(viaGenerator != nullptr && dynamic_cast<SkeletalAppearance2 *>(viaGenerator) != nullptr);
        delete viaGenerator;
        generator->release();
    }
    baseTemplate->release();

    // no referenced skeleton template: nothing is built (and the binding is not even asked)
    {
        const MeshGeneratorTemplate *const orphanBase = MeshGeneratorTemplateList::fetch(PersistentCrcString("mesh/w20_orphan.mgn", true));
        const SkeletalMeshGeneratorTemplate *const orphanTemplate = dynamic_cast<const SkeletalMeshGeneratorTemplate *>(orphanBase);
        CHECK(orphanTemplate != nullptr && orphanTemplate->getReferencedSkeletonTemplateCount() == 0);
        if (orphanTemplate)
        {
            Appearance *(*const bound)(const SkeletalMeshGeneratorTemplate &) = MeshAssetServices::createAppearance;
            MeshAssetServices::createAppearance = [](const SkeletalMeshGeneratorTemplate &) -> Appearance * { ++g_failures; std::printf("FAIL the binding was called for a generator without a skeleton\n"); return nullptr; };
            CHECK(orphanTemplate->createAppearance() == nullptr);
            MeshAssetServices::createAppearance = bound;
        }
        orphanBase->release();
    }

    // the original's only handler is catch (const FatalException &) (FuncInfo): a Fatal raised while the appearance is built yields null, any other
    // exception propagates
    {
        Appearance *(*const bound)(const SkeletalMeshGeneratorTemplate &) = MeshAssetServices::createAppearance;
        const MeshGeneratorTemplate *const again = MeshGeneratorTemplateList::fetch(PersistentCrcString("mesh/w20_body.mgn", true));
        const SkeletalMeshGeneratorTemplate *const t = dynamic_cast<const SkeletalMeshGeneratorTemplate *>(again);
        CHECK(t != nullptr);
        if (t)
        {
            MeshAssetServices::createAppearance = [](const SkeletalMeshGeneratorTemplate &) -> Appearance * { throw FatalException("test fatal"); };
            bool escaped = false;
            Appearance *result = nullptr;
            try { result = t->createAppearance(); } catch (...) { escaped = true; }
            CHECK(!escaped && result == nullptr);

            MeshAssetServices::createAppearance = [](const SkeletalMeshGeneratorTemplate &) -> Appearance * { throw std::logic_error("test other"); };
            bool propagated = false;
            try { (void)t->createAppearance(); } catch (const std::logic_error &) { propagated = true; } catch (...) {}
            CHECK(propagated);
        }
        MeshAssetServices::createAppearance = bound;
        if (again)
            again->release();
    }

    // unbound: nothing is created (the default binding logs UNIMPLEMENTED once)
    {
        Appearance *(*const bound)(const SkeletalMeshGeneratorTemplate &) = MeshAssetServices::createAppearance;
        MeshAssetServices::createAppearance = nullptr;
        const MeshGeneratorTemplate *const again = MeshGeneratorTemplateList::fetch(PersistentCrcString("mesh/w20_body.mgn", true));
        const SkeletalMeshGeneratorTemplate *const t = dynamic_cast<const SkeletalMeshGeneratorTemplate *>(again);
        CHECK(t != nullptr && t->createAppearance() == nullptr);
        MeshAssetServices::createAppearance = bound;
        again->release();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    Random::install(12345);
    PersistentCrcString::install();
    CrcLowerString::install();
    CompressedQuaternion::install();
    Transform::install();
    ExtentList::install();
    Object::install(false);
    FoundationDebug::setThrowOnFatal(true);
    FoundationDebug::setStrict(false);
    SkelIff::setFileReader(mapReader);

    AppearanceTemplateList::FileProvider provider;
    provider.exists = mapExists;
    provider.readFile = mapReader;
    provider.isLoggingFiles = nullptr;
    provider.touchFile = nullptr;
    AppearanceTemplateList::setFileProvider(&provider);
    AppearanceTemplateList::install(false, false);
    Appearance::install();
    SetupClientSkeletalAnimation::Data data;
    SetupClientSkeletalAnimation::install(data);
    SetupStateGraph::install();
    SetupAnimationControllers::Data controllerData;
    controllerData.installPlaybackActions = false;
    controllerData.heldItemMapFileName = nullptr;
    controllerData.postureMapFileName = nullptr;
    SetupAnimationControllers::install(controllerData);
    OcclusionZoneSet::install();
    MeshGeneratorTemplateList::install();
    LodMeshGeneratorTemplate::install(false);
    SkeletalMeshGeneratorTemplate::install();
    SkeletalMeshGenerator::install();
    SystemVertexBuffer::install();
    MeshAssetServices::fetchShaderTemplate = [](const char *) -> const ShaderTemplate * { return nullptr; };
    CompositeMesh::install();
    SkeletalAppearanceTemplate::install();
    Skeleton::install();
    SkeletalAppearance2::install();

    testCreateSkeleton();
    testCreateAppearance();

    SetupAnimationControllers::remove();
    ExitChain::quit();
    PerThreadData::remove();
    std::printf("%s: %d checks, %d failures\n", g_failures ? "FAILED" : "PASSED", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
