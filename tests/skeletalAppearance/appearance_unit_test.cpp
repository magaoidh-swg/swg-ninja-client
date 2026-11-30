// appearance_unit_test -- behavioural tests of the skeletal appearance (src/client/skeletalAnimation/appearance).
//
// The expectations are derived by hand from the behaviour of the original.  The skeletons and appearance templates are SYNTHETIC files.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "../common/ContextRegs.h"   // SWG_CTX_* register names per architecture
#include "AnimationEnvironment.h"
#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "BoxExtent.h"
#include "ExtentList.h"
#include "CharacterLodManager.h"
#include "CompositeMesh.h"
#include "CompressedQuaternion.h"
#include "ConfigClientSkeletalAnimation.h"
#include "ConfigFile.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "IffWriter.h"
#include "LodDistanceTable.h"
#include "MeshGeneratorTemplate.h"
#include "NoRenderAppearance.h"
#include "OcclusionZoneSet.h"
#include "Object.h"
#include "Os.h"
#include "PerThreadData.h"
#include "Random.h"
#include "SetupAnimationControllers.h"
#include "SetupClientSkeletalAnimation.h"
#include "SetupStateGraph.h"
#include "SkeletalAppearance2.h"
#include "SkeletalAppearanceTemplate.h"
#include "Skeleton.h"
#include "SkeletonTemplate.h"
#include "SyntheticAnimations.h"
#include "Transform.h"
#include "TransformAnimationResolver.h"
#include "TransformModifier.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

static int g_failures = 0;
static int g_checks = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_failures; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_NEAR(a, b) do { ++g_checks; const double aa = (a), bb = (b); if (!(std::fabs(aa - bb) <= 1e-4)) { ++g_failures; std::printf("FAIL %s:%d  %s (%g) != %s (%g)\n", __FILE__, __LINE__, #a, aa, #b, bb); } } while (0)
#define CHECK_THROWS(expr, text) do { ++g_checks; bool threw = false; std::string what; try { expr; } catch (const std::exception &e) { threw = true; what = e.what(); } \
    if (!threw || what.find(text) == std::string::npos) { ++g_failures; std::printf("FAIL %s:%d  expected exception containing \"%s\" from %s (got \"%s\")\n", __FILE__, __LINE__, text, #expr, what.c_str()); } } while (0)

// crash report: the faulting address and the code addresses found on the stack, for the linker map (/MAP)
static LONG WINAPI crashFilter(EXCEPTION_POINTERS *info)
{
    const DWORD base = reinterpret_cast<DWORD>(GetModuleHandleA(nullptr));
    std::printf("CRASH %08lx at rva %08lx\n", info->ExceptionRecord->ExceptionCode, reinterpret_cast<DWORD>(info->ExceptionRecord->ExceptionAddress) - base);
    const DWORD *sp = reinterpret_cast<const DWORD *>(SWG_CTX_SP(*info->ContextRecord));
    int printed = 0;
    for (int i = 0; i < 4096 && printed < 40; ++i)
    {
        const DWORD value = sp[i];
        if (value > base && value < base + 0x1000000 && *(reinterpret_cast<const unsigned char *>(value) - 5) == 0xE8)
        {
            std::printf("  ret rva %08lx\n", value - base);
            ++printed;
        }
    }
    return EXCEPTION_EXECUTE_HANDLER;
}

using Synth::IffBuilder;

// ---------------------------------------------------------------------------------------------------------------------------------- the file system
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

// ---------------------------------------------------------------------------------------------------------------------------------- helpers
static bool vecEq(const Vector &a, const Vector &b) { return a.x == b.x && a.y == b.y && a.z == b.z; }
static bool xfEq(const Transform &a, const Transform &b)
{
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 4; ++c)
            if (a.getMatrix()[r][c] != b.getMatrix()[r][c])
                return false;
    return true;
}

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

// SKTM 0002 with identity pre / post rotations, a bind rotation per joint, bind translations as given
static std::vector<uint8_t> makeSkt(const std::vector<std::pair<std::string, int> > &joints, const std::vector<Vector> &bindTranslations, const std::vector<Quaternion> &bindRotations)
{
    Synth::SktSpec s;
    for (size_t i = 0; i < joints.size(); ++i)
    {
        s.names.push_back(joints[i].first);
        s.parents.push_back(joints[i].second);
        s.pre.push_back(Quaternion::identity);
        s.post.push_back(Quaternion::identity);
        s.bindRot.push_back(i < bindRotations.size() ? bindRotations[i] : Quaternion::identity);
        s.bindTrans.push_back(i < bindTranslations.size() ? bindTranslations[i] : Vector(0, 0, 0));
        s.order.push_back(0);
    }
    return Synth::buildSktm(s, 2);
}

static const SkeletonTemplate *fetchSkt(const char *path)
{
    return SkeletonTemplateList::fetch(PersistentCrcString(path, true));
}

// ---------------------------------------------------------------------------------------------------------------------------------- LodDistanceTable
static std::vector<uint8_t> makeLdtb(const std::vector<std::pair<float, float> > &levels)
{
    IffBuilder w;
    w.beginForm("LDTB");
    w.beginForm("0000");
    w.beginChunk("INFO");
    w.i16(static_cast<int>(levels.size()));
    for (size_t i = 0; i < levels.size(); ++i) { w.f32(levels[i].first); w.f32(levels[i].second); }
    w.endChunk();
    w.endForm();
    w.endForm();
    return w.bytes();
}

// the specification of LodDistanceTable::getDetailLevel written as plain arithmetic on exact squared distances
static int referenceDetailLevel(const std::vector<std::pair<float, float> > &levelsSquared, float distanceSquared, int current, float bias)
{
    const int count = static_cast<int>(levelsSquared.size());
    int index = std::max(0, std::min(current, count - 1));
    const double d = distanceSquared;
    if (d < bias * static_cast<double>(levelsSquared[static_cast<size_t>(index)].first))
    {
        for (; index >= 0; --index)
            if (bias * static_cast<double>(levelsSquared[static_cast<size_t>(index)].first) < d)
                return index;
        return 0;
    }
    if (bias * static_cast<double>(levelsSquared[static_cast<size_t>(index)].second) < d)
    {
        for (; index < count; ++index)
            if (d < bias * static_cast<double>(levelsSquared[static_cast<size_t>(index)].second))
                return index;
        return count - 1;
    }
    return index;
}

static void testLodDistanceTable()
{
    const std::vector<std::pair<float, float> > levels = { { 0.0f, 10.0f }, { 8.0f, 25.0f }, { 20.0f, 60.0f }, { 50.0f, 1000.0f } };
    Iff iff(makeLdtb(levels));
    LodDistanceTable table(iff);
    CHECK(table.getLevelCount() == 4);
    CHECK(table.getMinDistanceSquared(1) == 64.0f && table.getMaxDistanceSquared(1) == 625.0f && table.getMaxDistanceSquared(3) == 1000000.0f);

    std::vector<std::pair<float, float> > squares;
    for (size_t i = 0; i < levels.size(); ++i)
        squares.push_back(std::make_pair(levels[i].first * levels[i].first, levels[i].second * levels[i].second));

    // a sweep of distances x current levels x biases against the specification
    int mismatches = 0;
    const float biases[] = { 1.0f, 0.5f, 2.0f, 1.3333f, 0.0f };
    for (float bias : biases)
        for (int current = -1; current <= 5; ++current)
            for (float distance = 0.0f; distance < 1200000.0f; distance = distance * 1.37f + 7.0f)
                if (table.getDetailLevel(distance, current, bias) != referenceDetailLevel(squares, distance, current, bias))
                    ++mismatches;
    CHECK(mismatches == 0);
    // exactly on a boundary: the comparisons are strict
    CHECK(table.getDetailLevel(64.0f, 1, 1.0f) == 1 && table.getDetailLevel(625.0f, 1, 1.0f) == 1 && table.getDetailLevel(625.5f, 1, 1.0f) == 2);

    // write -> read round trip
    IffWriter writer;
    table.write(writer);
    Iff again(writer.data());
    LodDistanceTable table2(again);
    CHECK(table2.getLevelCount() == 4 && table2.getMinDistanceSquared(2) == table.getMinDistanceSquared(2));
}

// ---------------------------------------------------------------------------------------------------------------------------------- SkeletalAppearanceTemplate
static std::vector<uint8_t> makeSat(int version, const std::vector<std::string> &meshes, const std::vector<std::pair<std::string, std::string> > &skeletons,
                                    const std::vector<std::pair<std::string, std::string> > &latMap, bool createController, const char *stateGraph = "",
                                    bool withLdtb = false, int softSkinning = -1, int alwaysPlay = -1)
{
    IffBuilder w;
    w.beginForm("SMAT");
    w.beginForm(version == 1 ? "0001" : (version == 2 ? "0002" : "0003"));
    w.beginChunk("INFO");
    w.i32(static_cast<int>(meshes.size()));
    w.i32(static_cast<int>(skeletons.size()));
    if (version == 3)
        w.u8(createController ? 1 : 0);
    else
        w.str(version == 1 ? "legacy/instance.sia" : stateGraph);
    w.endChunk();
    w.beginChunk("MSGN");
    for (size_t i = 0; i < meshes.size(); ++i) w.str(meshes[i]);
    w.endChunk();
    w.beginChunk("SKTI");
    for (size_t i = 0; i < skeletons.size(); ++i) { w.str(skeletons[i].first); w.str(skeletons[i].second); }
    w.endChunk();
    if (version == 3)
    {
        if (!latMap.empty())
        {
            w.beginChunk("LATX");
            w.i16(static_cast<int>(latMap.size()));
            for (size_t i = 0; i < latMap.size(); ++i) { w.str(latMap[i].first); w.str(latMap[i].second); }
            w.endChunk();
        }
        if (withLdtb)
        {
            const std::vector<uint8_t> ldtb = makeLdtb({ { 0.0f, 10.0f }, { 5.0f, 40.0f } });
            // append the LDTB form (the builder's bytes: FORM, size, 'LDTB' ...) as another child
            std::vector<uint8_t> &bytes = w.mutableBytes();
            bytes.insert(bytes.end(), ldtb.begin(), ldtb.end());
            // the enclosing forms' sizes are patched by endForm below (they are computed from the byte count)
        }
        if (softSkinning >= 0) { w.beginChunk("SFSK"); w.u8(static_cast<uint32_t>(softSkinning)); w.endChunk(); }
        if (alwaysPlay >= 0) { w.beginChunk("APAG"); w.u8(static_cast<uint32_t>(alwaysPlay)); w.endChunk(); }
    }
    w.endForm();
    w.endForm();
    return w.bytes();
}

static void testSat()
{
    g_files["appearance/skeleton/body.skt"] = makeSkt({ { "root", -1 }, { "hip", 0 }, { "head", 1 } }, { Vector(0, 0, 0), Vector(0, 1, 0), Vector(0, 2, 0) }, {});
    g_files["appearance/skeleton/hat.skt"] = makeSkt({ { "hatroot", -1 }, { "brim", 0 } }, { Vector(0, 0, 0), Vector(1, 0, 0) }, {});

    // version 0003 with everything
    {
        g_files["appearance/test3.sat"] = makeSat(3, {}, { { "appearance/skeleton/body.skt", "" }, { "appearance\\skeleton\\hat.skt", "head" } },
                                                  { { "appearance/skeleton/body.skt", "animation/test.lat" }, { "appearance/skeleton/hat.skt", "animation/hat.lat" } }, true, "", true, 1, 0);
        const AppearanceTemplate *const base = AppearanceTemplateList::fetch("appearance/test3.sat");
        const SkeletalAppearanceTemplate *const sat = dynamic_cast<const SkeletalAppearanceTemplate *>(base);
        CHECK(sat != nullptr);
        if (sat)
        {
            CHECK(sat->getMeshGeneratorCount() == 0 && sat->getSkeletonTemplateCount() == 2);
            CHECK(std::strcmp(sat->getSkeletonTemplateName(sat->getSkeletonTemplateInfo(1)).getString(), "appearance/skeleton/hat.skt") == 0);   // '/' became '\'
            CHECK(std::strcmp(sat->getSkeletonTemplateAttachmentTransformName(sat->getSkeletonTemplateInfo(1)).getString(), "head") == 0);
            CHECK(sat->shouldCreateAnimationController() && sat->mustUseSoftSkinning() && !sat->getAlwaysPlayActionGeneratorAnimations());
            CHECK(sat->getSktToLatMappingCount() == 2);
            CHECK(std::strcmp(sat->lookupLatForSkeleton(PersistentCrcString("appearance/skeleton/body.skt", true)).getString(), "animation/test.lat") == 0);
            CHECK(sat->lookupLatForSkeleton(PersistentCrcString("appearance/skeleton/other.skt", true)).getString()[0] == 0);
            CHECK(sat->getLodDistanceTable() != nullptr && sat->getLodDistanceTable()->getLevelCount() == 2);
            CHECK(sat->hasAshController() && !sat->hasAsgController());                                                                          // inline: no state graph name, a lat map
            CHECK(!sat->hasMissingAssetsFlag());
            CHECK(sat->getRootSkeletonTemplateDetailCount() == 1);

            // write -> read: the same data comes back.  The LDTB, SFSK and APAG are written only partly (SFSK / APAG never), as in the original.
            IffWriter writer;
            sat->write(writer);
            Iff again(writer.data());
            SkeletalAppearanceTemplate copy("appearance/copy.sat", again);
            CHECK(copy.getSkeletonTemplateCount() == 2 && copy.getSktToLatMappingCount() == 2 && copy.shouldCreateAnimationController() && copy.getLodDistanceTable() != nullptr);
            CHECK(!copy.mustUseSoftSkinning());
        }
        AppearanceTemplateList::release(base);
    }

    // version 0001: no animation controller, nothing fetched; version 0002: the state graph name implies a controller
    {
        g_files["appearance/test1.sat"] = makeSat(1, { "mesh/m1.mgn" }, { { "appearance/skeleton/body.skt", "" } }, {}, false);
        Iff iff(g_files["appearance/test1.sat"]);
        SkeletalAppearanceTemplate t1("appearance/test1.sat", iff);
        CHECK(t1.getMeshGeneratorCount() == 1 && t1.getSkeletonTemplateCount() == 1 && !t1.shouldCreateAnimationController());
        CHECK(t1.hasMissingAssetsFlag());                                                                                                   // mesh/m1.mgn is not in the file system
        CHECK(t1.getPreloadedMeshGeneratorCount() == 0 && t1.getPreloadedSkeletonTemplateCount() == 0);

        g_files["appearance/test2.sat"] = makeSat(2, {}, { { "appearance/skeleton/body.skt", "" } }, {}, false, "animation/state.asg");
        Iff iff2(g_files["appearance/test2.sat"]);
        SkeletalAppearanceTemplate t2("appearance/test2.sat", iff2);
        CHECK(t2.shouldCreateAnimationController() && t2.hasAsgController() && !t2.hasAshController());
        CHECK(std::strcmp(t2.getAnimationStateGraphTemplateName().getString(), "animation/state.asg") == 0);
        CHECK(t2.getPreloadedSkeletonTemplateCount() == 1);                                                                                 // fetched while loading
        IffWriter w2;
        t2.write(w2);                                                                                                                       // a state graph name selects the 0002 writer
        Iff back2(w2.data());
        SkeletalAppearanceTemplate t2b("appearance/test2b.sat", back2);
        CHECK(t2b.hasAsgController() && t2b.getSkeletonTemplateCount() == 1);
        t2.garbageCollect();                                                                                                                // releases the preloaded skeleton templates
        CHECK(t2.getPreloadedSkeletonTemplateCount() == 0);
        t2.preloadAssetsLight();
        CHECK(t2.getPreloadedSkeletonTemplateCount() == 1);
    }

    // an unsupported version is fatal in the original (an exception here); a missing skeleton file marks the template
    {
        IffBuilder w;
        w.beginForm("SMAT"); w.beginForm("0009"); w.endForm(); w.endForm();
        Iff iff(w.bytes());
        CHECK_THROWS(SkeletalAppearanceTemplate bad("appearance/bad.sat", iff), "unsupported SkeletalAppearanceTemplate version [0009]");
        g_files["appearance/missing.sat"] = makeSat(3, {}, { { "appearance/skeleton/gone.skt", "" } }, {}, false);
        Iff iff2(g_files["appearance/missing.sat"]);
        SkeletalAppearanceTemplate missing("appearance/missing.sat", iff2);
        CHECK(missing.hasMissingAssetsFlag());
    }

    // the tools interface
    {
        SkeletalAppearanceTemplate t;
        CHECK(t.addMeshGenerator("mesh/a.mgn") == 0 && t.addMeshGenerator("mesh/b.mgn") == 1 && t.getMeshGeneratorCount() == 2);
        t.removeMeshGenerator(0);
        CHECK(t.getMeshGeneratorCount() == 1 && std::strcmp(t.getMeshGeneratorName(0).getString(), "mesh/b.mgn") == 0);
        CHECK(t.addSkeletonTemplate("appearance/skeleton/body.skt", "") == 0 && t.addSkeletonTemplate("appearance/skeleton/hat.skt", "head") == 1);
        CHECK(t.getPreloadedSkeletonTemplateCount() == 2);                                                                                  // both exist: fetched
        t.removeSkeletonTemplate(0);
        CHECK(t.getSkeletonTemplateCount() == 1);
        CHECK(!t.shouldCreateAnimationController());
        t.setSktToLatMapping(CrcLowerString("appearance/skeleton/hat.skt"), CrcLowerString("animation/hat.lat"));
        CHECK(t.shouldCreateAnimationController() && t.getSktToLatMappingCount() == 1);                                                   // a mapping implies a controller
        t.setSktToLatMapping(CrcLowerString("appearance/skeleton/hat.skt"), CrcLowerString("animation/hat2.lat"));
        CHECK(t.getSktToLatMappingCount() == 1 && t.getSktToLatMappings()[0].second == "animation/hat2.lat");                             // replaced
        t.setSktToLatMapping(CrcLowerString("appearance/skeleton/hat.skt"), CrcLowerString(""));
        CHECK(t.getSktToLatMappingCount() == 0);                                                                                           // an empty name removes
        t.setAnimationStateGraphTemplateName(CrcLowerString("animation/x.asg"));
        CHECK(t.hasAsgController());
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------- Skeleton
class AddOffsetModifier : public TransformModifier
{
public:
    AddOffsetModifier() : calls(0) {}
    virtual bool modifyTransform(float elapsedTime, const Skeleton &, const CrcString &transformName, const Transform &, const Transform &, Transform &transform_l2o)
    {
        ++calls;
        lastElapsed = elapsedTime;
        lastName = transformName.getString();
        transform_l2o.move_p(Vector(100.0f, 0.0f, 0.0f));
        return true;
    }
    int calls;
    float lastElapsed = 0.0f;
    std::string lastName;
};

static void testSkeleton()
{
    // body: root(0) - hip(1) - head(2) with translations, hat attaches to head
    const Quaternion turn(0.7071068f, 0.0f, 0.7071068f, 0.0f);
    g_files["appearance/skeleton/body.skt"] = makeSkt({ { "root", -1 }, { "hip", 0 }, { "head", 1 } }, { Vector(0, 0, 0), Vector(0, 1, 0), Vector(0, 2, 0) }, { Quaternion::identity, turn, Quaternion::identity });
    g_files["appearance/skeleton/hat.skt"] = makeSkt({ { "hatroot", -1 }, { "brim", 0 } }, { Vector(0, 0, 0), Vector(1, 0, 0) }, {});

    PlainHost host;
    TransformAnimationResolver resolver(host);
    const SkeletonTemplate *const bodyTemplate = fetchSkt("appearance/skeleton/body.skt");
    const SkeletonTemplate *const hatTemplate = fetchSkt("appearance/skeleton/hat.skt");
    CHECK(bodyTemplate && hatTemplate);
    if (!bodyTemplate || !hatTemplate)
        return;
    TransformAnimationResolver::SkeletonTemplateVector templates;
    templates.push_back(bodyTemplate);
    templates.push_back(hatTemplate);
    resolver.specifySkeletonTemplates(templates);

    const BasicSkeletonTemplate *const body = bodyTemplate->fetchBasicSkeletonTemplate(0);
    const BasicSkeletonTemplate *const hat = hatTemplate->fetchBasicSkeletonTemplate(0);

    Skeleton *const skeleton = createSkeletonFromTemplate(*body, resolver);
    CHECK(skeleton->getTransformCount() == 3 && skeleton->getSegmentCount() == 1);

    skeleton->beginSkeletonModification();
    CHECK(skeleton->isModifyingSkeleton());
    const int hatSegment = skeleton->attachSkeletonSegment(*hat, PersistentCrcString("head", true));
    CHECK(hatSegment == 1);
    skeleton->addHardpoint(PersistentCrcString("hand", true), PersistentCrcString("hip", true), Transform());
    skeleton->addHardpoint(PersistentCrcString("lost", true), PersistentCrcString("missing", true), Transform());   // an unknown parent drops the hardpoint
    skeleton->endSkeletonModification();
    CHECK(!skeleton->isModifyingSkeleton());

    // 3 body joints + 1 hardpoint on the first segment, then the 2 hat joints
    CHECK(skeleton->getTransformCount() == 6);
    int index = -1; bool found = false;
    skeleton->findTransformIndex(PersistentCrcString("head", true), &index, &found);
    CHECK(found && index == 2);
    skeleton->findTransformIndex(PersistentCrcString("hand", true), &index, &found);
    CHECK(found && index == 3);                                                                       // hardpoints follow the joints of their segment
    skeleton->findTransformIndex(PersistentCrcString("brim", true), &index, &found);
    CHECK(found && index == 5);
    skeleton->findTransformIndex(PersistentCrcString("lost", true), &index, &found);
    CHECK(!found);
    CHECK(skeleton->getTransformIndex(PersistentCrcString("hatroot", true)) == 4);
    CHECK_THROWS(skeleton->getTransformIndex(PersistentCrcString("nothing", true)), "failed to find transform named [nothing]");
    CHECK(std::strcmp(skeleton->getTransformName(1).getString(), "hip") == 0 && std::strcmp(skeleton->getTransformName(3).getString(), "hand") == 0 && std::strcmp(skeleton->getTransformName(5).getString(), "brim") == 0);
    CHECK_THROWS(skeleton->getTransformName(99), "failed to find transform name for given index [99]");
    CHECK(skeleton->getParentTransformIndex(0) == -1 && skeleton->getParentTransformIndex(1) == 0 && skeleton->getParentTransformIndex(2) == 1);
    CHECK(skeleton->getParentTransformIndex(3) == 1);                                                // the hardpoint's parent: its local parent index (hip)
    CHECK(skeleton->getParentTransformIndex(4) == 2);                                                // the root of the attached segment hangs on 'head'
    CHECK(skeleton->getParentTransformIndex(5) == 4);
    CHECK(skeleton->getTransformNameMap().getTransformCount() == 6 && std::strcmp(skeleton->getTransformNameMap().getTransformName(4).getString(), "hatroot") == 0);
    CHECK(skeleton->getTransformNameMap().getTransformIndex(PersistentCrcString("brim", true)) == 5);

    // the pose: bind pose (the resolver has no controllers).  Expected local transforms from the file data.
    Os::update();
    const Transform *const toRoot = skeleton->getJointToRootTransformArray();
    Transform l0(Transform::IF_none), l1(Transform::IF_none), l2(Transform::IF_none);
    Quaternion::identity.getTransformPreserveTranslation(&l0);
    l0.setPosition_p(Vector(0, 0, 0));
    turn.getTransformPreserveTranslation(&l1);
    l1.setPosition_p(Vector(0, 1, 0));
    Quaternion::identity.getTransformPreserveTranslation(&l2);
    l2.setPosition_p(Vector(0, 2, 0));
    Transform scale(Transform::IF_none);
    scale.setToScale(Vector(1, 1, 1));
    Transform w0(Transform::IF_none), w1(Transform::IF_none), w2(Transform::IF_none);
    w0.multiply(scale, l0);
    w1.multiply(w0, l1);
    w2.multiply(w1, l2);
    CHECK(xfEq(toRoot[0], w0) && xfEq(toRoot[1], w1) && xfEq(toRoot[2], w2));
    // the hardpoint hangs on the hip: parent * local (identity)
    Transform w3(Transform::IF_none);
    w3.multiply(w1, Transform());
    CHECK(xfEq(toRoot[3], w3));
    // the hat root hangs on the head
    Transform h0(Transform::IF_none), h1(Transform::IF_none), lb(Transform::IF_none);
    Quaternion::identity.getTransformPreserveTranslation(&lb);
    lb.setPosition_p(Vector(1, 0, 0));
    h0.multiply(w2, l0);
    h1.multiply(h0, lb);
    CHECK(xfEq(toRoot[4], h0) && xfEq(toRoot[5], h1));
    CHECK(skeleton->findTransform(PersistentCrcString("brim", true)) == &toRoot[5] && skeleton->findTransform(PersistentCrcString("zzz", true)) == nullptr);

    // cached per frame: a changed scale invalidates it
    const float rootX = toRoot[0].getMatrix()[0][0];
    CHECK(rootX == 1.0f);
    skeleton->setScale(2.0f);
    CHECK(skeleton->getScale() == 2.0f);
    CHECK(skeleton->getJointToRootTransformArray()[0].getMatrix()[0][0] == 2.0f);                     // the root hangs on the scale transform
    skeleton->setScale(-1.0f);                                                                        // ignored
    CHECK(skeleton->getScale() == 2.0f);
    skeleton->setScale(1.0f);

    // transform modifiers: applied to the first segment's joints, never to later segments (the iterator restarts at the first entry of the map)
    {
        AddOffsetModifier *const onHip = new AddOffsetModifier();
        AddOffsetModifier *const onBrim = new AddOffsetModifier();
        skeleton->attachTransformModifier(1, onHip);
        skeleton->attachTransformModifier(5, onBrim);
        Os::update();
        const Transform *const modified = skeleton->getJointToRootTransformArray();
        CHECK(onHip->calls == 1 && onHip->lastName == "hip" && onHip->lastElapsed == resolver.getMostRecentAlterElapsedTime());
        CHECK(modified[1].getMatrix()[0][3] == w1.getMatrix()[0][3] + 100.0f);
        CHECK(onBrim->calls == 0);                                                                     // brim is in the second segment: never reached
        skeleton->clearAllTransformModifiers();                                                       // the map entries only: the modifiers are the caller's
        delete onHip;
        delete onBrim;
        Os::update();
        CHECK(skeleton->getJointToRootTransformArray()[1].getMatrix()[0][3] == w1.getMatrix()[0][3]);
    }

    // bind pose model to root: model-to-joint is the inverse of the bind pose, so the product is identity for the root
    {
        Os::update();
        const PoseModelTransform *const pose = skeleton->getBindPoseModelToRootTransforms();
        CHECK(pose != nullptr);
        for (int i = 0; i < 3; ++i)
            for (int c = 0; c < 3; ++c)
                CHECK_NEAR(pose[0].matrix[c][c], 1.0f);
    }

    // the extent: the box of every joint (and hardpoint) origin
    {
        Os::update();
        const BoxExtent *const extent = skeleton->getExtent();
        Vector minimum(FLT_MAX, FLT_MAX, FLT_MAX), maximum(-FLT_MAX, -FLT_MAX, -FLT_MAX);
        const Transform *const t = skeleton->getJointToRootTransformArray();
        for (int i = 0; i < skeleton->getTransformCount(); ++i)
        {
            const Vector p = t[i].getPosition_p();
            minimum.x = std::min(minimum.x, p.x); minimum.y = std::min(minimum.y, p.y); minimum.z = std::min(minimum.z, p.z);
            maximum.x = std::max(maximum.x, p.x); maximum.y = std::max(maximum.y, p.y); maximum.z = std::max(maximum.z, p.z);
        }
        CHECK(vecEq(extent->getMin(), minimum) && vecEq(extent->getMax(), maximum));
    }

    // removing hardpoints and segments
    skeleton->beginSkeletonModification();
    skeleton->removeAllHardpoints();
    skeleton->endSkeletonModification();
    CHECK(skeleton->getTransformCount() == 5);
    skeleton->beginSkeletonModification();
    skeleton->removeSkeletonSegment(1);
    skeleton->endSkeletonModification();
    CHECK(skeleton->getTransformCount() == 3 && skeleton->getSegmentCount() == 1);
    skeleton->beginSkeletonModification();
    skeleton->removeAllSegments();
    CHECK(skeleton->getSegmentCount() == 0);
    skeleton->endSkeletonModification();
    CHECK(skeleton->getTransformCount() == 0);

    delete skeleton;
    body->release();
    hat->release();
    bodyTemplate->release();
    hatTemplate->release();
}

// ---------------------------------------------------------------------------------------------------------------------------------- SkeletalAppearance2
static std::vector<std::string> g_modifiedObjects;
static void destroyedAttachmentCallback(Object &object) { g_modifiedObjects.push_back(object.getDebugName() ? object.getDebugName() : "?"); }

static SkeletalAppearance2 *makeAppearanceFor(const char *satPath, const AppearanceTemplate **templateOut)
{
    const AppearanceTemplate *const base = AppearanceTemplateList::fetch(satPath);
    *templateOut = base;
    return static_cast<SkeletalAppearance2 *>(base->createAppearance());
}

static void testSkeletalAppearance2()
{
    const Quaternion identity;
    g_files["appearance/skeleton/body.skt"] = makeSkt({ { "root", -1 }, { "hip", 0 }, { "head", 1 } }, { Vector(0, 0, 0), Vector(0, 1, 0), Vector(0, 2, 0) }, {});
    g_files["appearance/skeleton/hat.skt"] = makeSkt({ { "hatroot", -1 }, { "brim", 0 } }, { Vector(0, 0, 0), Vector(1, 0, 0) }, {});
    g_files["appearance/creature.sat"] = makeSat(3, {}, { { "appearance/skeleton/body.skt", "" } }, {}, false);
    g_files["appearance/hatsat.sat"] = makeSat(3, {}, { { "appearance/skeleton/hat.skt", "" } }, {}, false);
    g_files["appearance/crowd.sat"] = makeSat(3, {}, { { "appearance/skeleton/body.skt", "" } }, {}, false);

    SkeletalAppearance2::setContainsDestroyedAttachmentWearableCallback(destroyedAttachmentCallback);

    const AppearanceTemplate *creatureTemplate = nullptr;
    SkeletalAppearance2 *const appearance = makeAppearanceFor("appearance/creature.sat", &creatureTemplate);
    CHECK(appearance != nullptr);
    if (!appearance)
        return;
    CHECK(appearance->asSkeletalAppearance2() == appearance && static_cast<const Appearance *>(appearance)->asSkeletalAppearance2() == appearance);
    CHECK(appearance->implementsCollide());
    CHECK(appearance->getSkeletonLodCount() == 1 && appearance->getDetailLevelCount() == 1 && appearance->getMaxAvailableDetailLevelIndex() == 0);
    CHECK(appearance->getDisplayLodIndex() == 0 && appearance->getPlannedLodIndex() == 0 && appearance->getPlannedLodSetFrameNumber() == -100);
    CHECK(appearance->isLodDirty(0) && appearance->isLoaded());

    // the construction extent: a 10 x 10 x 10 box on the ground until a lod has been built
    {
        const Extent *const extent = appearance->getExtent();
        CHECK(extent->getBoundingBox().getMin().x == -5.0f && extent->getBoundingBox().getMax().y == 10.0f);
        CHECK(appearance->getTangibleExtent().getMax().y == 10.0f);
    }

    // the object that owns it
    Object *const creature = new Object();
    creature->setAppearance(appearance);

    // rebuild: the dirty lod is built on demand
    CHECK(appearance->rebuildIfDirtyAndAvailable() && !appearance->isLodDirty(0));
    CHECK(appearance->getSkeleton(0).getTransformCount() == 3);
    Vector zero;
    Transform hardpoint(Transform::IF_none);
    CHECK(appearance->findHardpoint(PersistentCrcString("head", true), hardpoint) && hardpoint.getPosition_p().y == 3.0f);                          // root 0 + hip 1 + head 2
    CHECK(!appearance->findHardpoint(PersistentCrcString("wing", true), hardpoint));
    // the extent now follows the skeleton: joints at y = 0, 1, 3
    {
        const BoxExtent &e = static_cast<const BoxExtent &>(*appearance->getExtent());
        CHECK(e.getMin().y == 0.0f && e.getMax().y == 3.0f);
    }

    // attachments
    const AppearanceTemplate *swordTemplate = nullptr;
    Object *const sword = new Object();
    sword->setAppearance(makeAppearanceFor("appearance/crowd.sat", &swordTemplate));   // an attached object needs an appearance with an extent
    appearance->attach(sword, PersistentCrcString("head", true));
    CHECK(appearance->getAttachedAppearanceCount() == 1 && appearance->getAttachedObject(0) == sword && appearance->getAttachedAppearance(0) == sword->getAppearance());
    CHECK(std::strcmp(appearance->getAttachedAppearanceTransformName(0).getString(), "head") == 0);
    CHECK(appearance->findAttachmentIndexByHardpoint(PersistentCrcString("head", true)) == 0 && appearance->findAttachmentIndexByHardpoint(PersistentCrcString("hip", true)) == -1);
    CHECK(appearance->findAttachedObject(PersistentCrcString("head", true)) == sword && appearance->findAttachedObject(PersistentCrcString("hip", true)) == nullptr);
    CHECK(!appearance->isAttachmentHidden(0));
    appearance->hideAttachment(0, true);
    CHECK(appearance->isAttachmentHidden(0));
    appearance->hideAttachment(0, false);
    {
        Object *const bare = new Object();   // no appearance: refused with a (strict) warning
        FoundationDebug::setStrict(false);
        appearance->attach(bare, PersistentCrcString("head", true));
        CHECK(appearance->getAttachedAppearanceCount() == 1);
        appearance->detach(bare);                                                                                                                     // not attached: warning only
        delete bare;
    }
    appearance->detach(sword);
    CHECK(appearance->getAttachedAppearanceCount() == 0);

    // an attachment to a transform that disappears is dropped at the next rebuild and the owner is told
    appearance->attach(sword, PersistentCrcString("head", true));
    g_modifiedObjects.clear();
    creature->setDebugName("creature");
    // (the attach changed the extent only; a rebuild with the transform still there keeps it)
    appearance->markAsDirty();
    CHECK(appearance->rebuildIfDirtyAndAvailable() && appearance->getAttachedAppearanceCount() == 1 && g_modifiedObjects.empty());
    appearance->detach(sword);

    // wearables
    const AppearanceTemplate *hatTemplate = nullptr;
    SkeletalAppearance2 *const hatAppearance = makeAppearanceFor("appearance/hatsat.sat", &hatTemplate);
    Object *const hat = new Object();
    hat->setAppearance(hatAppearance);
    CHECK(appearance->getWearableCount() == 0);
    appearance->wear(hat);
    CHECK(appearance->getWearableCount() == 1 && appearance->getWearableObject(0) == hat && appearance->getWearableAppearance(0) == hatAppearance);
    CHECK(appearance->isLodDirty(0));                                                                                                                 // wearing marks every lod dirty
    CHECK(appearance->rebuildIfDirtyAndAvailable());
    CHECK(appearance->getSkeleton(0).getTransformCount() == 5);                                                                                       // body 3 + hat 2: the wearable's skeleton joins
    appearance->lockWearables();
    appearance->stopWearing(hat);
    CHECK(appearance->getWearableCount() == 1);                                                                                                       // locked: ignored
    {
        // not locked appearance: wear / stopWearing
        const AppearanceTemplate *otherTemplate = nullptr;
        SkeletalAppearance2 *const other = makeAppearanceFor("appearance/crowd.sat", &otherTemplate);
        other->wear(hat);
        CHECK(other->getWearableCount() == 1);
        other->stopWearing(hat);
        CHECK(other->getWearableCount() == 0);
        FoundationDebug::setStrict(false);
        other->stopWearing(hat);                                                                                                                      // "unwear failed: no items worn"
        other->wear(nullptr);                                                                                                                         // refused
        CHECK(other->getWearableCount() == 0);
        Object *const plain = new Object();
        plain->setAppearance(new NoRenderAppearance(nullptr));
        other->wear(plain);                                                                                                                           // a non skeletal wearable is refused
        CHECK(other->getWearableCount() == 0);
        delete plain;
        delete other;                                                                                                                                 // (deleting the appearance directly: it has no owner)
        AppearanceTemplateList::release(otherTemplate);
    }
    // a destroyed wearable disappears from the list and the owner is told
    g_modifiedObjects.clear();
    delete hat;                                                                                                                                       // the watcher is nulled
    CHECK(appearance->getWearableCount() == 0);
    CHECK(g_modifiedObjects.size() == 1 && g_modifiedObjects[0] == "creature");
    AppearanceTemplateList::release(hatTemplate);

    // detail level handling: with a single lod the index stays in [0, max]
    appearance->incrementDetailLevel();
    CHECK(appearance->getDisplayLodIndex() == 0);
    appearance->decrementDetailLevel();
    CHECK(appearance->getDisplayLodIndex() == 0);
    appearance->setDetailLevel(7);
    CHECK(appearance->getDisplayLodIndex() == 0);
    appearance->setDetailLevel(-3);
    CHECK(appearance->getDisplayLodIndex() == 0);

    // planned lod / skinning flags
    Os::update();
    appearance->setPlannedLodIndex(0);
    CHECK(appearance->getPlannedLodSetFrameNumber() == Os::getNumberOfUpdates());
    appearance->setEveryOtherFrameSkinningEnabled(true);
    appearance->setForceHardSkinningEnabled(true);
    CHECK(appearance->getEveryOtherFrameSkinningEnabled() && appearance->getForceHardSkinningEnabled());

    // animation environment variables
    appearance->setDesiredVelocity(Vector(1, 2, 3));
    CHECK(vecEq(appearance->getDesiredVelocity(), Vector(1, 2, 3)));
    appearance->setYawDirection(1);
    appearance->setYawDirection(5);                                                                                                                   // out of range: ignored
    appearance->setTargetPosition_w(Vector(4, 5, 6));
    CHECK(appearance->isTargetPositionValid() && vecEq(appearance->getTargetPosition_w(), Vector(4, 5, 6)));
    {
        Object *const target = new Object();
        target->setTransform_o2p(Transform());
        Transform moved;
        moved.setPosition_p(Vector(0, 0, 10));
        target->setTransform_o2p(moved);
        appearance->setTargetObject(target);
        CHECK(appearance->getTargetObject() == target);
        CHECK_NEAR(appearance->getDirectionToTarget().z, 1.0f);                                                                                       // straight ahead in object space
        appearance->setTargetObject(nullptr);
        CHECK(appearance->getTargetObject() == nullptr && vecEq(appearance->getDirectionToTarget(), Vector::unitZ));
        delete target;
    }

    // scale: a positive y scale changes the skeletons' scale
    creature->setAppearance(appearance);   // (already set: no change)
    appearance->setScale(Vector(1.0f, 2.0f, 1.0f));
    CHECK(appearance->getSkeleton(0).getScale() == 2.0f && appearance->getUniformScale() == 2.0f);

    // fade: waiting -> fading in once the display lod is available -> not fading one second later
    CHECK(appearance->getFadeState() == SkeletalAppearance2::FS_uninitialized && appearance->isFading());
    appearance->handleFade(1.0f);                                                                                                                     // uninitialized: nothing
    CHECK(appearance->getFadeState() == SkeletalAppearance2::FS_uninitialized);

    // alter: the resolver is altered and the unload timer runs
    CHECK(appearance->alter(0.1f) == 0.0f);

    delete creature;   // deletes the appearance too (Object owns it)
    delete sword;
    AppearanceTemplateList::release(swordTemplate);
    SkeletalAppearance2::setContainsDestroyedAttachmentWearableCallback(nullptr);
    AppearanceTemplateList::release(creatureTemplate);
}

// ---------------------------------------------------------------------------------------------------------------------------------- level of detail selection
static void testLodSelection()
{
    // the table: lod fractions 0.2 / 0.1 / 0.05 give
    //   max0 = FLT_MAX  min0 = 0.2 - 0.15 * (0.2 - 0.1)       max1 = 0.2 + 0.15 * (1 - 0.2)  min1 = 0.1 - 0.15 * (0.1 - 0.05)
    //   max2 = 0.1 + 0.15 * (0.2 - 0.1)  min2 = 0.05 - 0.15 * (0.05 + FLT_MAX)  max3 = 0.05 + 0.15 * (0.1 - 0.05)  min3 = -FLT_MAX
    SkeletalAppearance2::buildLodScreenFractionTable(0.2f, 0.1f, 0.05f);
    float maxFraction, minFraction;
    SkeletalAppearance2::getLodScreenFractions(0, maxFraction, minFraction);
    CHECK(maxFraction == FLT_MAX);
    CHECK_NEAR(minFraction, 0.2 - 0.15 * (0.2 - 0.1));
    SkeletalAppearance2::getLodScreenFractions(1, maxFraction, minFraction);
    CHECK_NEAR(maxFraction, 0.2 + 0.15 * (1.0 - 0.2));
    CHECK_NEAR(minFraction, 0.1 - 0.15 * (0.1 - 0.05));
    SkeletalAppearance2::getLodScreenFractions(2, maxFraction, minFraction);
    CHECK_NEAR(maxFraction, 0.1 + 0.15 * (0.2 - 0.1));
    SkeletalAppearance2::getLodScreenFractions(3, maxFraction, minFraction);
    CHECK_NEAR(maxFraction, 0.05 + 0.15 * (0.1 - 0.05));
    CHECK(minFraction == -FLT_MAX);
    // the width of lod 3 is c3 - (-FLT_MAX) = FLT_MAX (rounded to float): min2 shrinks by 0.15 * FLT_MAX, so lod 2 covers every small fraction and lod 3 is only ever reached by a plan
    SkeletalAppearance2::getLodScreenFractions(2, maxFraction, minFraction);
    CHECK_NEAR(minFraction / 1.0e37, (0.05 - 0.15 * static_cast<double>(FLT_MAX)) / 1.0e37);

    // batch render fractions: the near fraction is 20 percent above
    SkeletalAppearance2::setBatchRenderScreenFraction(true, 0.0625f);
    bool enabled; float fraction;
    SkeletalAppearance2::getBatchRenderScreenFraction(enabled, fraction);
    CHECK(enabled && fraction == 0.0625f);
    SkeletalAppearance2::setBatchRenderScreenFraction(false, 0.0f);
    SkeletalAppearance2::getBatchRenderScreenFraction(enabled, fraction);
    CHECK(!enabled && fraction == 0.0f);

    // the lod of a four lod appearance by screen fraction
    g_files["appearance/skeleton/lods.skt"] = makeSkt({ { "root", -1 } }, { Vector(0, 0, 0) }, {});
    // an SLOD file with four levels: INFO int16 count, then one skeleton template per level
    {
        IffBuilder w;
        w.beginForm("SLOD"); w.beginForm("0000");
        w.beginChunk("INFO"); w.i16(4); w.endChunk();
        for (int i = 0; i < 4; ++i)
        {
            const std::vector<uint8_t> skt = g_files["appearance/skeleton/lods.skt"];
            std::vector<uint8_t> &bytes = w.mutableBytes();
            bytes.insert(bytes.end(), skt.begin(), skt.end());
        }
        w.endForm(); w.endForm();
        g_files["appearance/skeleton/lods.slod"] = w.bytes();
    }
    g_files["appearance/lodcreature.sat"] = makeSat(3, {}, { { "appearance/skeleton/lods.slod", "" } }, {}, false);
    const AppearanceTemplate *lodTemplate = nullptr;
    SkeletalAppearance2 *const appearance = makeAppearanceFor("appearance/lodcreature.sat", &lodTemplate);
    if (!appearance)
        return;
    CHECK(appearance->getDetailLevelCount() == 4 && appearance->getSkeletonLodCount() == 4);
    SkeletalAppearance2::setUiContextEnabled(true);                                                                                                 // no planning
    SkeletalAppearance2::setDetailLevelBias(1.0f);
    CHECK(appearance->calculateDisplayLodIndex(0.9f, 3) == 0);                                                                                       // big on the screen: the best lod
    CHECK(appearance->calculateDisplayLodIndex(0.15f, 0) == 1 || appearance->calculateDisplayLodIndex(0.15f, 0) == 0);
    CHECK(appearance->calculateDisplayLodIndex(0.001f, 0) == 2 && appearance->calculateDisplayLodIndex(0.001f, 3) == 3);                              // tiny: reached from lod 0 only lod 2 (the width of lod 3 widens lod 2); a character already at lod 3 stays
    // hysteresis: from lod 1 the same fraction can stay at lod 1 where a fresh start picks lod 0
    SkeletalAppearance2::getLodScreenFractions(1, maxFraction, minFraction);
    const float inOverlap = (maxFraction + 0.2f) * 0.5f;   // between 0.2 and the extended max of lod 1
    CHECK(appearance->calculateDisplayLodIndex(inOverlap, 1) == 1 && appearance->calculateDisplayLodIndex(inOverlap, 0) == 0);
    // the bias scales the fraction (only a positive bias)
    SkeletalAppearance2::setDetailLevelBias(0.5f);
    CHECK(appearance->calculateDisplayLodIndex(0.3f, 0) == 1);
    SkeletalAppearance2::setDetailLevelBias(0.0f);
    CHECK(appearance->calculateDisplayLodIndex(0.3f, 0) == 0);
    SkeletalAppearance2::setDetailLevelBias(1.0f);
    // a maximum desired detail level caps the lod
    SkeletalAppearance2::setMaximumDesiredDetailLevel(true, 1);
    CHECK(appearance->calculateDisplayLodIndex(0.001f, 0) == 1);
    bool maxEnabled; int maxLod;
    SkeletalAppearance2::getMaximumDesiredDetailLevel(maxEnabled, maxLod);
    CHECK(maxEnabled && maxLod == 1);
    SkeletalAppearance2::setMaximumDesiredDetailLevel(false, 0);
    // a user controlled detail level keeps the display lod
    appearance->setUserControlledDetailLevel(true);
    appearance->setDetailLevel(2);
    CHECK(appearance->calculateDisplayLodIndex(0.9f, 0) == 2);
    appearance->setUserControlledDetailLevel(false);

    // the character lod manager's plan: a planned lod wins when it is newer than two frames and worse than the size based one
    SkeletalAppearance2::setUiContextEnabled(false);
    CharacterLodManager::setConfiguration(true, 2.5f, 10, 5);
    Object *const owner = new Object();
    owner->setAppearance(appearance);
    Os::update();
    appearance->setPlannedLodIndex(3);
    CHECK(appearance->calculateDisplayLodIndex(0.9f, 0) == 3);                                                                                       // the plan is worse than the size based lod 0
    CHECK(CharacterLodManager::getPendingCharacterCount() >= 1);                                                                                     // the appearance asked to be planned (addCharacter)
    Os::update(); Os::update(); Os::update();
    CHECK(appearance->calculateDisplayLodIndex(0.9f, 0) == 0);                                                                                       // the plan is stale
    CharacterLodManager::setConfiguration(false, 2.5f, 10, 5);
    appearance->setPlannedLodIndex(3);
    CHECK(appearance->calculateDisplayLodIndex(0.9f, 0) == 0);                                                                                       // manager disabled
    delete owner;
    AppearanceTemplateList::release(lodTemplate);
}

// ---------------------------------------------------------------------------------------------------------------------------------- skeleton segment sanity checker
// the skeleton rebuild with ClientSkeletalAnimation/skeletonSegmentSanityCheckerEnabled set: a skeleton template listed twice (here with two
// attachment transforms, so both descriptors survive the (name, attachment) set) is a Fatal naming the template, the appearance and the object
static void testSegmentSanityChecker()
{
    g_files["appearance/skeleton/body.skt"] = makeSkt({ { "root", -1 }, { "hip", 0 }, { "head", 1 } }, { Vector(0, 0, 0), Vector(0, 1, 0), Vector(0, 2, 0) }, {});
    g_files["appearance/skeleton/hat.skt"] = makeSkt({ { "hatroot", -1 }, { "brim", 0 } }, { Vector(0, 0, 0), Vector(1, 0, 0) }, {});
    g_files["appearance/dupe.sat"] = makeSat(3, {}, { { "appearance/skeleton/body.skt", "" }, { "appearance/skeleton/hat.skt", "head" }, { "appearance/skeleton/hat.skt", "hip" } }, {}, false);
    const AppearanceTemplate *dupeTemplate = nullptr;
    SkeletalAppearance2 *const appearance = makeAppearanceFor("appearance/dupe.sat", &dupeTemplate);
    CHECK(appearance != nullptr);
    if (!appearance)
        return;

    // checker off (the default): the template is attached twice
    CHECK(!ConfigClientSkeletalAnimation::getSkeletonSegmentSanityCheckerEnabled());
    CHECK(appearance->rebuildIfDirtyAndAvailable() && appearance->getSkeleton(0).getTransformCount() == 7 && appearance->getSkeleton(0).getSegmentCount() == 3);

    ConfigFile cfg;
    cfg.loadString("[ClientSkeletalAnimation]\nskeletonSegmentSanityCheckerEnabled=true\n", ".");
    ConfigClientSkeletalAnimation::remove();
    ConfigClientSkeletalAnimation::install(&cfg, 700);
    CHECK(ConfigClientSkeletalAnimation::getSkeletonSegmentSanityCheckerEnabled());
    appearance->markAsDirty();
    CHECK_THROWS(appearance->rebuildIfDirtyAndAvailable(),
                 "SkeletonTemplate [appearance/skeleton/hat.skt] was listed to be added multiple times to appearance from template [appearance/dupe.sat] (object id=[<null_object>], object template=[<null_object>])");
    ConfigClientSkeletalAnimation::remove();

    delete appearance;
    AppearanceTemplateList::release(dupeTemplate);
}

// ---------------------------------------------------------------------------------------------------------------------------------- CharacterLodManager
static bool manageAll(Object &) { return true; }
static bool manageNone(Object &) { return false; }

static void testCharacterLodManager()
{
    // the lod sum table: floor(first), the allowance doubles and the sum grows
    CharacterLodManager::setConfiguration(true, 2.5f, 10, 5);
    CHECK(CharacterLodManager::getCharacterLodSum(0) == 2.0f && CharacterLodManager::getCharacterLodSum(1) == 7.0f && CharacterLodManager::getCharacterLodSum(2) == 17.0f);
    CHECK(CharacterLodManager::getFirstAssignableLodIndex() == 0);
    bool enabled; float first; int everyOther, hard;
    CharacterLodManager::getConfiguration(enabled, first, everyOther, hard);
    CHECK(enabled && first == 2.5f && everyOther == 10 && hard == 5);
    CharacterLodManager::setConfiguration(true, 0.5f, 3, 2);                                                                                       // floor(0.5) = 0: the first lod gets no character
    CHECK(CharacterLodManager::getCharacterLodSum(0) == 0.0f && CharacterLodManager::getCharacterLodSum(1) == 1.0f && CharacterLodManager::getFirstAssignableLodIndex() == 1);
    CharacterLodManager::setConfiguration(true, 0.0f, 3, 2);
    CHECK(CharacterLodManager::getFirstAssignableLodIndex() == 3);                                                                                 // nothing positive: past the table
    CharacterLodManager::setConfiguration(false, 2.5f, 10, 5);
    CHECK(!CharacterLodManager::isEnabled());

    // planning: 12 creatures at increasing distance, first lod count 2.5 -> sums 2, 7, 17
    g_files["appearance/skeleton/lods.skt"] = makeSkt({ { "root", -1 } }, { Vector(0, 0, 0) }, {});
    {
        IffBuilder w;
        w.beginForm("SLOD"); w.beginForm("0000");
        w.beginChunk("INFO"); w.i16(4); w.endChunk();
        for (int i = 0; i < 4; ++i)
        {
            const std::vector<uint8_t> skt = g_files["appearance/skeleton/lods.skt"];
            std::vector<uint8_t> &bytes = w.mutableBytes();
            bytes.insert(bytes.end(), skt.begin(), skt.end());
        }
        w.endForm(); w.endForm();
        g_files["appearance/skeleton/lods.slod"] = w.bytes();
    }
    g_files["appearance/lodcreature.sat"] = makeSat(3, {}, { { "appearance/skeleton/lods.slod", "" } }, {}, false);
    const AppearanceTemplate *lodTemplate = nullptr;
    std::vector<Object *> objects;
    std::vector<SkeletalAppearance2 *> appearances;
    for (int i = 0; i < 12; ++i)
    {
        SkeletalAppearance2 *const a = makeAppearanceFor("appearance/lodcreature.sat", &lodTemplate);
        Object *const o = new Object();
        o->setAppearance(a);
        Transform t;
        t.setPosition_p(Vector(0.0f, 0.0f, static_cast<float>(100 - i * 5)));   // object 11 is nearest
        o->setTransform_o2p(t);
        objects.push_back(o);
        appearances.push_back(a);
    }
    CharacterLodManager::setConfiguration(true, 2.5f, 10, 5);
    CharacterLodManager::setManageLodCallback(manageAll);
    Os::update();
    for (size_t i = 0; i < objects.size(); ++i)
        CharacterLodManager::addCharacter(objects[i]);
    CharacterLodManager::planNextFrame(Vector(0, 0, 0));
    // nearest first: ranks 1,2 -> lod 0; ranks 3..7 -> lod 1; ranks 8..12 -> lod 2 (the running count reaching the sum moves to the next lod AFTER the character)
    // objects[i] has rank (12 - i)
    int lodOfRank[13] = {};
    for (int i = 0; i < 12; ++i)
        lodOfRank[12 - i] = appearances[static_cast<size_t>(i)]->getPlannedLodIndex();
    CHECK(lodOfRank[1] == 0 && lodOfRank[2] == 0);
    CHECK(lodOfRank[3] == 1 && lodOfRank[7] == 1);
    CHECK(lodOfRank[8] == 2 && lodOfRank[12] == 2);
    // every other frame skinning from the 10th, hard skinning from the 5th
    CHECK(appearances[static_cast<size_t>(12 - 10)]->getEveryOtherFrameSkinningEnabled() && !appearances[static_cast<size_t>(12 - 9)]->getEveryOtherFrameSkinningEnabled());
    CHECK(appearances[static_cast<size_t>(12 - 5)]->getForceHardSkinningEnabled() && !appearances[static_cast<size_t>(12 - 4)]->getForceHardSkinningEnabled());
    CHECK(CharacterLodManager::getPendingCharacterCount() == 0);

    // a callback that refuses characters leaves them unplanned
    CharacterLodManager::setManageLodCallback(manageNone);
    appearances[0]->setPlannedLodIndex(3);
    for (size_t i = 0; i < objects.size(); ++i)
        CharacterLodManager::addCharacter(objects[i]);
    CharacterLodManager::planNextFrame(Vector(0, 0, 0));
    CHECK(appearances[0]->getPlannedLodIndex() == 3);
    CharacterLodManager::setManageLodCallback(nullptr);

    for (size_t i = 0; i < objects.size(); ++i)
        delete objects[i];
    AppearanceTemplateList::release(lodTemplate);
}

// ---------------------------------------------------------------------------------------------------------------------------------- main
static void runTest(void (*test)(), const char *name)
{
    const int before = g_failures;
    std::printf("%s ...\n", name);
    try
    {
        test();
    }
    catch (const std::exception &e)
    {
        ++g_failures;
        std::printf("FAIL %s threw: %s\n", name, e.what());
    }
    std::printf("%s: %s\n", name, g_failures == before ? "ok" : "FAILED");
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    SetUnhandledExceptionFilter(crashFilter);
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
    CompositeMesh::install();
    SkeletalAppearanceTemplate::install();
    Skeleton::install();
    SkeletalAppearance2::install();

    runTest(testLodDistanceTable, "testLodDistanceTable");
    runTest(testSat, "testSat");
    runTest(testSkeleton, "testSkeleton");
    runTest(testSkeletalAppearance2, "testSkeletalAppearance2");
    runTest(testLodSelection, "testLodSelection");
    runTest(testSegmentSanityChecker, "testSegmentSanityChecker");
    runTest(testCharacterLodManager, "testCharacterLodManager");

    SetupAnimationControllers::remove();
    ExitChain::quit();
    PerThreadData::remove();
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
