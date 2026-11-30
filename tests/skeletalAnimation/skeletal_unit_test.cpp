// skeletal_unit_test -- behavioural tests of the clientSkeletalAnimation data library on SYNTHETIC files.
//
// The synthetic IFF files are produced by tests/skeletalAnimation/SyntheticAnimations.h from structured specifications written independently of the
// loaders (the spec is the oracle); expected values of the small hand-checkable cases are computed by hand in the comments.
#include "CompressedKeyframeAnimation.h"
#include "CompressedKeyframeAnimationTemplate.h"
#include "CompressedQuaternion.h"
#include "KeyframeSkeletalAnimation.h"
#include "KeyframeSkeletalAnimationTemplate.h"
#include "PerThreadData.h"
#include "SetupClientSkeletalAnimation.h"
#include "SkeletalAnimationTemplate.h"
#include "SkeletonTemplate.h"
#include "SyntheticAnimations.h"

#include <cstdio>
#include <cstring>
#include <map>
#include <string>

static int g_failures = 0;
static int g_checks = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_failures; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_THROWS(expr, text) do { ++g_checks; bool threw = false; std::string what; try { expr; } catch (const SkeletalAnimationError &e) { threw = true; what = e.what(); } \
    if (!threw || what.find(text) == std::string::npos) { ++g_failures; std::printf("FAIL %s:%d  expected SkeletalAnimationError containing \"%s\" from %s (got \"%s\")\n", __FILE__, __LINE__, text, #expr, what.c_str()); } } while (0)

typedef KeyframeSkeletalAnimationTemplate KFAT;
typedef CompressedKeyframeAnimationTemplate CKAT;

// ---------------------------------------------------------------------------------------------------------------- file reader over a map
static std::map<std::string, std::vector<uint8_t> > g_files;
static bool mapReader(const char *path, std::vector<uint8_t> &bytes)
{
    std::map<std::string, std::vector<uint8_t> >::const_iterator it = g_files.find(path);
    if (it == g_files.end()) return false;
    bytes = it->second;
    return true;
}

static float oneOver(float a, float b) { return static_cast<float>(1.0 / (static_cast<double>(b) - static_cast<double>(a))); }

struct NameMap : public TransformNameMap
{
    std::vector<PersistentCrcString *> names;
    ~NameMap() { for (size_t i = 0; i < names.size(); ++i) delete names[i]; }
    void add(const std::string &n) { names.push_back(new PersistentCrcString(n.c_str(), true)); }
    virtual void findTransformIndex(CrcString const &name, int *idx, bool *found) const
    {
        for (size_t i = 0; i < names.size(); ++i) if (*names[i] == name) { *idx = static_cast<int>(i); *found = true; return; }
        *found = false;
    }
    virtual int getTransformIndex(CrcString const &name) const { int i = 0; bool f = false; findTransformIndex(name, &i, &f); return i; }
    virtual int getTransformCount() const { return static_cast<int>(names.size()); }
    virtual CrcString const &getTransformName(int index) const { return *names[static_cast<size_t>(index)]; }
};

// ---------------------------------------------------------------------------------------------------------------- KFAT 0003 round trip
static void testKfatRoundTrip()
{
    Synth::Rng rng(99);
    for (int iter = 0; iter < 200; ++iter)
    {
        const Synth::KfatSpec spec = Synth::randomKfat(rng, 6);
        const std::vector<uint8_t> bytes = Synth::buildKfat0003(spec);
        Iff iff(bytes);
        KFAT *t = new KFAT(CrcLowerString("unit"), iff);
        t->fetch();
        CHECK(t->getLoadedVersion() == 3);
        CHECK(t->getFramesPerSecond() == spec.fps);
        CHECK(t->getFrameCount() == spec.frameCount);
        CHECK(t->getTransformCount() == static_cast<int>(spec.xf.size()));
        CHECK(t->getRotationChannelCount() == spec.rotChannels.size());
        CHECK(t->getStaticRotationCount() == spec.staticRot.size());
        CHECK(t->getTranslationChannelCount() == spec.transChannels.size());
        CHECK(t->getStaticTranslationCount() == spec.staticTrans.size());
        for (size_t i = 0; i < spec.xf.size(); ++i)
        {
            const KFAT::TransformInfo &info = t->getTransformInfo(static_cast<int>(i));
            CHECK(std::strcmp(info.getTransformName().getString(), spec.xf[i].name.c_str()) == 0);
            CHECK(info.hasAnimatedRotation() == spec.xf[i].animRot);
            CHECK(info.getRotationChannelIndex() == spec.xf[i].rotIdx);
            CHECK(info.getTranslationMask() == spec.xf[i].mask);
            CHECK(t->animatesTranslationX(info) == ((spec.xf[i].mask & 8) != 0));
            CHECK(t->animatesTranslationY(info) == ((spec.xf[i].mask & 16) != 0));
            CHECK(t->animatesTranslationZ(info) == ((spec.xf[i].mask & 32) != 0));
            CHECK(t->animatesTranslation(info) == (spec.xf[i].mask != 0));
            CHECK(t->getTransformIndex(info.getTransformName()) == static_cast<int>(i));
        }
        for (size_t c = 0; c < spec.rotChannels.size(); ++c)
        {
            const KFAT::QuaternionKeyDataVector &keys = t->getRotationChannel(c).keys;
            CHECK(keys.size() == spec.rotChannels[c].size());
            for (size_t k = 0; k < keys.size() && k < spec.rotChannels[c].size(); ++k)
            {
                CHECK(keys[k].m_frameNumber == static_cast<float>(spec.rotChannels[c][k].first));
                CHECK(keys[k].m_rotation == spec.rotChannels[c][k].second);
                CHECK(keys[k].m_oneOverDistanceToNextKeyframe == (k + 1 < keys.size() ? oneOver(keys[k].m_frameNumber, keys[k + 1].m_frameNumber) : 0.0f));
            }
        }
        for (size_t c = 0; c < spec.transChannels.size(); ++c)
        {
            const KFAT::RealKeyDataVector &keys = t->getTranslationChannel(c).keys;
            CHECK(keys.size() == spec.transChannels[c].size());
            for (size_t k = 0; k < keys.size() && k < spec.transChannels[c].size(); ++k)
            {
                CHECK(keys[k].m_keyValue == spec.transChannels[c][k].second);
                CHECK(keys[k].m_oneOverDistanceToNextKeyframe == (k + 1 < keys.size() ? oneOver(keys[k].m_frameNumber, keys[k + 1].m_frameNumber) : 0.0f));
            }
        }
        for (size_t i = 0; i < spec.staticRot.size(); ++i) CHECK(t->getStaticRotations()[i] == spec.staticRot[i]);
        CHECK(t->getStaticTranslations() == spec.staticTrans);
        CHECK(t->getMessageCount() == static_cast<int>(spec.messages.size()));
        CHECK((t->getLocomotionTranslationKeys() != nullptr) == spec.hasLocT);
        CHECK((t->getLocomotionRotationKeys() != nullptr) == spec.hasLocR);
        if (spec.hasLocT) CHECK(t->getAverageTranslationSpeed() == spec.averageSpeed);
        t->release();
    }
}

// ---------------------------------------------------------------------------------------------------------------- CKAT 0001 round trip
static void testCkatRoundTrip()
{
    Synth::Rng rng(77);
    for (int iter = 0; iter < 200; ++iter)
    {
        const Synth::CkatSpec spec = Synth::randomCkat(rng, 6);
        const std::vector<uint8_t> bytes = Synth::buildCkat0001(spec);
        Iff iff(bytes);
        CKAT *t = new CKAT(CrcLowerString("unit"), iff);
        t->fetch();
        CHECK(t->getFramesPerSecond() == spec.fps);
        CHECK(t->getFrameCount() == spec.frameCount);
        CHECK(t->getTransformCount() == static_cast<int>(spec.xf.size()));
        for (size_t c = 0; c < spec.rotChannels.size(); ++c)
        {
            const CKAT::RotationChannel &ch = t->getRotationChannel(c);
            CHECK(ch.getXCompressionFormat() == spec.rotChannels[c].fmt[0]);
            CHECK(ch.getYCompressionFormat() == spec.rotChannels[c].fmt[1]);
            CHECK(ch.getZCompressionFormat() == spec.rotChannels[c].fmt[2]);
            CHECK(ch.getKeyDataVector().size() == spec.rotChannels[c].keys.size());
            for (size_t k = 0; k < ch.getKeyDataVector().size() && k < spec.rotChannels[c].keys.size(); ++k)
            {
                CHECK(ch.getKeyDataVector()[k].m_frameNumber == static_cast<float>(spec.rotChannels[c].keys[k].first));
                CHECK(ch.getKeyDataVector()[k].m_rotation.getCompressedValue() == spec.rotChannels[c].keys[k].second);
            }
        }
        for (size_t i = 0; i < spec.xf.size(); ++i)
        {
            const CKAT::TransformInfo &info = t->getTransformInfo(static_cast<int>(i));
            CHECK(std::strcmp(info.getTransformName().getString(), spec.xf[i].name.c_str()) == 0);
            CHECK(info.getTranslationMask() == spec.xf[i].mask);
            CHECK(t->getTransformIndex(info.getTransformName()) == static_cast<int>(i));
            if (!spec.xf[i].animRot)
            {
                // the static rotation is the expansion of the packed value with the three stored formats (library CompressedQuaternion)
                const Synth::CkatSpec::StaticRot &sr = spec.staticRot[static_cast<size_t>(spec.xf[i].rotIdx)];
                const Quaternion expect = CompressedQuaternion(sr.packed).expand(sr.fmt[0], sr.fmt[1], sr.fmt[2]);
                const Quaternion got = t->getStaticRotation(info);
                CHECK((std::isnan(expect.w) && std::isnan(got.w)) || got == expect);
            }
        }
        CHECK(t->getStaticTranslations() == spec.staticTrans);
        CHECK((t->getLocomotionRotationChannel() != nullptr) == spec.hasLocR);
        t->release();
    }
}

// ---------------------------------------------------------------------------------------------------------------- hand computed cases
static Synth::KfatSpec tinyKfat()
{
    // one transform "root": rotation animated (identity at frame 0 -> 90 degrees about Y at frame 8), x translation animated 0 -> 8, y,z static.
    // 8 frames keep every 1/(frame distance) exactly representable (0.125), so the hand computed values below are exact.
    Synth::KfatSpec s;
    s.fps = 30.0f;
    s.frameCount = 8;
    Synth::KfatSpec::Xf x;
    x.name = "root"; x.animRot = true; x.rotIdx = 0; x.mask = 0x08; x.ch[0] = 0; x.ch[1] = 0; x.ch[2] = 1;
    s.xf.push_back(x);
    std::vector<std::pair<int, Quaternion> > rot;
    rot.push_back(std::make_pair(0, Quaternion(1.0f, 0.0f, 0.0f, 0.0f)));
    rot.push_back(std::make_pair(8, Quaternion(0.70710678f, 0.0f, 0.70710678f, 0.0f)));
    s.rotChannels.push_back(rot);
    std::vector<std::pair<int, float> > tx;
    tx.push_back(std::make_pair(0, 0.0f)); tx.push_back(std::make_pair(8, 8.0f));
    s.transChannels.push_back(tx);
    s.staticTrans.push_back(3.0f);      // y
    s.staticTrans.push_back(-2.0f);     // z
    return s;
}

static void testHandComputed()
{
    Synth::KfatSpec spec = tinyKfat();
    const std::vector<uint8_t> bytes = Synth::buildKfat0003(spec);
    Iff iff(bytes);
    KFAT *t = new KFAT(CrcLowerString("tiny"), iff);
    t->fetch();

    // ---- scalar blend and key search: x(t) = t on [0,8]
    const KFAT::RealKeyDataVector &keys = t->getTranslationChannel(0).keys;
    int start = 0;
    CHECK(KFAT::computeFloatFromKeys(keys, 2.5f, start) == 2.5f);
    CHECK(start == 0);
    CHECK(KFAT::computeFloatFromKeys(keys, 8.0f, start) == 8.0f);       // at the last key the interval search ends on the last key (1/distance 0): its value is returned
    CHECK(KFAT::computeFloatFromKeys(keys, 0.0f, start) == 0.0f);
    start = 0;
    CHECK(KFAT::computeFloatFromKeys(keys, 12.5f, start) == 8.0f);        // past the last key the value of the last key is returned (its 1/distance is 0)
    start = 0;
    CHECK(KFAT::computeFloatFromKeys(keys, -1.0f, start) == -1.0f);       // before the first key the first interval extrapolates (the original does not clamp)

    // ---- the animation instance: 30 fps recorded, 8 frames -> cycle period 8/30 s
    NameMap names;
    names.add("root");
    names.add("elsewhere");         // not in the animation
    AnimationEnvironment env;
    env.setConstFloat(ConstCharCrcLowerString(AnimationEnvironment::appearanceScaleName), 2.0f);
    SkeletalAnimation *a = t->fetchSkeletalAnimation(env, names);
    CHECK(a->getReferenceCount() == 1);
    CHECK(a->getTransformCount() == 2);
    CHECK(a->getFrameCount() == 8);
    CHECK(a->getRecordedFramesPerSecond() == 30.0f);
    CHECK(a->getPlaybackFramesPerSecond() == 30.0f);
    CHECK(a->getMessageCount() == 0);
    CHECK(a->resolveSkeletalAnimation() == nullptr);
    CHECK(a->getTransformPriority(0) == 0 && a->getLocomotionPriority() == 0);

    SkeletalAnimation *replacement = nullptr;
    float remaining = -1.0f;
    CHECK(a->alterSingleCycle(0.0625f, replacement, remaining));            // 0.0625 s = 1.875 frames at 30 fps
    CHECK(remaining == 0.0f);
    Quaternion q; Vector v;
    a->evaluateTransformComponents(0, q, v);
    CHECK(v.x == 1.875f && v.y == 3.0f && v.z == -2.0f);
    a->evaluateTransformComponents(1, q, v);                                // transform missing from the animation: identity / zero
    CHECK(q == Quaternion::identity && v == Vector::zero);
    // more than the cycle: the cycle time clips to the period (8 frames / 30 fps) and the excess is reported
    CHECK(a->alterSingleCycle(1.0f, replacement, remaining));
    CHECK(remaining > 0.79f && remaining < 0.80f);          // 0.0625 + 1.0 - 8/30
    a->evaluateTransformComponents(0, q, v);
    CHECK(v.x == 8.0f);
    CHECK(std::fabs(q.w - 0.70710678f) < 1e-6f && std::fabs(q.y - 0.70710678f) < 1e-6f);
    a->startNewCycle();
    a->evaluateTransformComponents(0, q, v);
    CHECK(v.x == 0.0f && q == Quaternion::identity);
    // playback speed: zero and negative requests are ignored
    a->setPlaybackFramesPerSecond(60.0f);
    CHECK(a->getPlaybackFramesPerSecond() == 60.0f);
    a->setPlaybackFramesPerSecond(0.0f);
    a->setPlaybackFramesPerSecond(-5.0f);
    CHECK(a->getPlaybackFramesPerSecond() == 60.0f);
    CHECK(a->alterSingleCycle(0.05f, replacement, remaining));              // 3 frames at 60 fps
    a->evaluateTransformComponents(0, q, v);
    CHECK(std::fabs(v.x - 3.0f) < 1e-5f);
    CHECK(a->getCycleScaledLocomotionDistance() == 0.0f);                    // no locomotion data
    a->release();
    CHECK(t->getReferenceCount() == 1);
    t->release();
}

// ---------------------------------------------------------------------------------------------------------------- message thinning
static void testMessageThinning()
{
    // Runs of three or more consecutive frame numbers are thinned: [1,2,3,4,10,11,12] keeps [1,10]: 1 keep; 2 keep (count 1); 3 -> count 2: the previously kept 2
    // is removed and 3 is not added; 4 -> count 3: dropped; 10 resets and keeps; 11 keeps; 12 removes 11.
    Synth::KfatSpec spec = tinyKfat();
    Synth::MessageSpec m1; m1.name = "Thin"; m1.frames.push_back(1); m1.frames.push_back(2); m1.frames.push_back(3); m1.frames.push_back(4);
    m1.frames.push_back(10); m1.frames.push_back(11); m1.frames.push_back(12);
    Synth::MessageSpec m2; m2.name = "Keep"; m2.frames.push_back(5); m2.frames.push_back(7); m2.frames.push_back(8);
    spec.messages.push_back(m1); spec.messages.push_back(m2);
    const std::vector<uint8_t> bytes = Synth::buildKfat0003(spec);
    Iff iff(bytes);
    KFAT *t = new KFAT(CrcLowerString("msg"), iff);
    t->fetch();
    CHECK(t->getMessageCount() == 2);
    CHECK(std::strcmp(t->getMessageName(0).getString(), "thin") == 0);       // names are lower-cased (CrcLowerString)
    const std::vector<int> &f0 = t->getMessage(0).getSignaledFrameNumbers();
    CHECK(f0.size() == 2 && f0[0] == 1 && f0[1] == 10);
    const std::vector<int> &f1 = t->getMessage(1).getSignaledFrameNumbers();
    CHECK(f1.size() == 3 && f1[0] == 5 && f1[1] == 7 && f1[2] == 8);
    // [begin, end) window query: message 1 signals at 5, 7, 8; window [6, 9) reports 7 and 8
    std::vector<int> indices;
    std::vector<float> frames;
    t->getSignaledMessages(6, 9, indices, frames);
    CHECK(indices.size() == 2 && indices[0] == 1 && indices[1] == 1 && frames.size() == 2 && frames[0] == 7.0f && frames[1] == 8.0f);
    indices.clear(); frames.clear();
    t->getSignaledMessages(0, 100, indices, frames);
    CHECK(indices.size() == 5 && indices[0] == 0 && indices[1] == 0 && indices[2] == 1);
    t->release();
}

// ---------------------------------------------------------------------------------------------------------------- lookup
static void testTransformIndexLookup()
{
    Synth::Rng rng(5);
    for (int iter = 0; iter < 100; ++iter)
    {
        const Synth::KfatSpec spec = Synth::randomKfat(rng, 20);
        const std::vector<uint8_t> bytes = Synth::buildKfat0003(spec);
        Iff iff(bytes);
        KFAT *t = new KFAT(CrcLowerString("lookup"), iff);
        t->fetch();
        for (size_t i = 0; i < spec.xf.size(); ++i)
            CHECK(t->getTransformIndex(PersistentCrcString(spec.xf[i].name.c_str(), true)) == static_cast<int>(i));
        CHECK(t->getTransformIndex(PersistentCrcString("definitely_not_there", true)) == -1);
        CHECK(t->getTransformIndex(PersistentCrcString("", true)) == -1);
        t->release();
    }
}

// ---------------------------------------------------------------------------------------------------------------- error paths
static void testErrors()
{
    {
        Synth::IffBuilder w;
        w.beginForm("KFAT"); w.beginForm("0009"); w.endForm(); w.endForm();
        Iff iff(w.bytes());
        CHECK_THROWS(KFAT(CrcLowerString("bad"), iff), "unknown or unsupported KeyframeSkeletalAnimationTemplate version [0009]");
    }
    {
        Synth::IffBuilder w;
        w.beginForm("CKAT"); w.beginForm("0007"); w.endForm(); w.endForm();
        Iff iff(w.bytes());
        CHECK_THROWS(CKAT(CrcLowerString("bad"), iff), "unknown or unsupported CompressedKeyframeAnimationTemplate version [0007]");
    }
    {
        // CKAT 0000 is accepted (and ignored) by the original
        Synth::IffBuilder w;
        w.beginForm("CKAT"); w.beginForm("0000"); w.endForm(); w.endForm();
        Iff iff(w.bytes());
        CKAT *t = new CKAT(CrcLowerString("v0"), iff);
        t->fetch();
        CHECK(t->getTransformCount() == 0 && t->getFrameCount() == 0);
        t->release();
    }
    {
        // INFO announces a rotation channel but there is no AROT form
        Synth::KfatSpec spec = tinyKfat();
        spec.rotChannels.clear();
        spec.xf[0].animRot = false;
        std::vector<uint8_t> bytes = Synth::buildKfat0003(spec);
        // INFO payload: fps(4) frames(4) xforms(4) rotChannels(4) ...: the chunk starts after FORM KFAT FORM 0003 (24 bytes) + "INFO" + size (8)
        bytes[24 + 8 + 4 + 4 + 4 + 0] = 1;
        Iff iff(bytes);
        CHECK_THROWS(KFAT(CrcLowerString("bad"), iff), "rotationChannelCount with no data");
    }
    {
        // trailing garbage inside the version FORM: full consumption is required
        std::vector<uint8_t> bytes = Synth::buildKfat0003(tinyKfat());
        const char extra[] = { 'J', 'U', 'N', 'K', 0, 0, 0, 2, 7, 7 };
        bytes.insert(bytes.end(), extra, extra + sizeof(extra));
        const uint32_t outer = static_cast<uint32_t>(bytes.size() - 8), inner = outer - 12;
        bytes[4] = uint8_t(outer >> 24); bytes[5] = uint8_t(outer >> 16); bytes[6] = uint8_t(outer >> 8); bytes[7] = uint8_t(outer);
        bytes[16] = uint8_t(inner >> 24); bytes[17] = uint8_t(inner >> 16); bytes[18] = uint8_t(inner >> 8); bytes[19] = uint8_t(inner);
        Iff iff(bytes);
        CHECK_THROWS(KFAT(CrcLowerString("bad"), iff), "unconsumed");
    }
    {
        Synth::IffBuilder w;
        w.beginForm("SKTM"); w.beginForm("0005"); w.endForm(); w.endForm();
        Iff iff(w.bytes());
        CHECK_THROWS(BasicSkeletonTemplate(&iff, CrcLowerString("bad")), "unknown SkeletalTemplate version [0005]");
    }
}

// ---------------------------------------------------------------------------------------------------------------- template list
static void testTemplateList()
{
    g_files.clear();
    g_files["appearance/animation/a.ans"] = Synth::buildKfat0003(tinyKfat());
    Synth::Rng rng(3);
    g_files["appearance/animation/b.ans"] = Synth::buildCkat0001(Synth::randomCkat(rng, 3));
    {
        Synth::IffBuilder w;
        w.beginChunk("NAME"); w.str("appearance/animation/a.ans"); w.endChunk();
        g_files["ref.iff"] = w.bytes();
    }
    {
        Synth::IffBuilder w;
        w.beginForm("ZZZZ"); w.endForm();
        g_files["appearance/animation/unknown.ans"] = w.bytes();
    }

    CHECK(SkeletalAnimationTemplateList::isInstalled());
    const PersistentCrcString nameA("appearance/animation/a.ans", true);
    const SkeletalAnimationTemplate *a1 = SkeletalAnimationTemplateList::fetch(nameA);
    CHECK(a1 != nullptr && a1->getReferenceCount() == 1);
    CHECK(SkeletalAnimationTemplateList::getNamedTemplateCount() == 1);
    CHECK(std::strcmp(a1->getName().getString(), "appearance/animation/a.ans") == 0);
    const SkeletalAnimationTemplate *a2 = SkeletalAnimationTemplateList::fetch(nameA);          // cache hit
    CHECK(a2 == a1 && a1->getReferenceCount() == 2);
    CHECK(dynamic_cast<const KFAT *>(a1) != nullptr);
    a2->release();
    CHECK(SkeletalAnimationTemplateList::getNamedTemplateCount() == 1);
    // the cache key is the CRC of the normalised (lower-cased) name
    const PersistentCrcString nameAUpper("APPEARANCE/Animation/A.ANS", true);
    const SkeletalAnimationTemplate *a3 = SkeletalAnimationTemplateList::fetch(nameAUpper);
    CHECK(a3 == a1);
    a3->release();
    // NAME chunk indirection
    {
        Iff iff(g_files["ref.iff"]);
        const SkeletalAnimationTemplate *viaName = SkeletalAnimationTemplateList::fetch(iff);
        CHECK(viaName == a1 && a1->getReferenceCount() == 2);
        viaName->release();
    }
    const PersistentCrcString nameB("appearance/animation/b.ans", true);
    const SkeletalAnimationTemplate *b = SkeletalAnimationTemplateList::fetch(nameB);
    CHECK(b != nullptr && dynamic_cast<const CKAT *>(b) != nullptr && SkeletalAnimationTemplateList::getNamedTemplateCount() == 2);
    b->release();
    CHECK(SkeletalAnimationTemplateList::getNamedTemplateCount() == 1);          // destroyed and untracked
    a1->release();
    CHECK(SkeletalAnimationTemplateList::getNamedTemplateCount() == 0);

    // anonymous template straight from an Iff: not tracked
    {
        Iff iff(g_files["appearance/animation/a.ans"]);
        const SkeletalAnimationTemplate *anon = SkeletalAnimationTemplateList::fetch(iff);
        CHECK(anon != nullptr && anon->getReferenceCount() == 1 && SkeletalAnimationTemplateList::getNamedTemplateCount() == 0);
        CHECK(anon->getName().getString()[0] == '\0');
        anon->release();
    }
    // errors
    CHECK_THROWS(SkeletalAnimationTemplateList::fetch(PersistentCrcString("appearance/animation/missing.ans", true)), "cannot open");
    CHECK_THROWS(SkeletalAnimationTemplateList::fetch(PersistentCrcString("appearance/animation/unknown.ans", true)), "type [tag=ZZZZ] unknown");
    // registration
    CHECK(!SkeletalAnimationTemplateList::registerCreateFunction(TAG(K, F, A, T), KFAT::create));        // already registered
    CHECK(SkeletalAnimationTemplateList::hasCreateFunction(TAG(C, K, A, T)));
    CHECK(SkeletalAnimationTemplateList::hasCreateFunction(TAG(Y, W, A, T)));                               // animation variants are installed by SetupClientSkeletalAnimation
    {
        Synth::IffBuilder w;
        w.beginForm("YWAT"); w.beginForm("0009"); w.endForm(); w.endForm();
        Iff iff(w.bytes());
        CHECK_THROWS(SkeletalAnimationTemplateList::fetch(iff), "unsupported YawSkeletalAnimationTemplate version");
    }
    CHECK_THROWS(SkeletalAnimationTemplateList::fetchXml("anything"), "UNIMPLEMENTED");
    SkeletalAnimationTemplateList::registerXmlCreateFunction("x", nullptr);
    CHECK_THROWS(SkeletalAnimationTemplateList::registerXmlCreateFunction("x", nullptr), "Failed to insert");
    SkeletalAnimationTemplateList::deregisterXmlCreateFunction("x");
    CHECK_THROWS(SkeletalAnimationTemplateList::deregisterXmlCreateFunction("x"), "Failed to deregister");
}

// ---------------------------------------------------------------------------------------------------------------- skeleton templates
static void testSkeletonTemplates()
{
    Synth::Rng rng(11);
    const Synth::SktSpec lod0 = Synth::randomSkt(rng, 12), lod1 = Synth::randomSkt(rng, 8), lod2 = Synth::randomSkt(rng, 5);
    g_files["appearance/skeleton/l0.skt"] = Synth::buildSktm(lod0, 2);
    g_files["appearance/skeleton/l1.skt"] = Synth::buildSktm(lod1, 1);
    g_files["appearance/skeleton/l2.skt"] = Synth::buildSktm(lod2, 2);
    {
        Synth::IffBuilder w;
        w.beginForm("SLOD"); w.beginForm("0000");
        w.beginChunk("INFO"); w.i16(3); w.endChunk();
        w.beginChunk("NAME"); w.str("appearance/skeleton/l0.skt"); w.endChunk();
        w.beginChunk("NAME"); w.str("appearance/skeleton/l1.skt"); w.endChunk();
        w.beginChunk("NAME"); w.str("appearance/skeleton/l2.skt"); w.endChunk();
        w.endForm(); w.endForm();
        g_files["appearance/skeleton/lod.skt"] = w.bytes();
    }
    {
        Synth::IffBuilder w;
        w.beginForm("ZZZZ"); w.endForm();
        g_files["appearance/skeleton/unknown.skt"] = w.bytes();
    }

    const SkeletonTemplate *lod = SkeletonTemplateList::fetch(PersistentCrcString("appearance/skeleton/lod.skt", true));
    CHECK(lod != nullptr && lod->getDetailCount() == 3);
    CHECK(SkeletonTemplateList::getNamedTemplateCount() == 4);       // lod + three basic skeletons
    const BasicSkeletonTemplate *b0 = lod->fetchBasicSkeletonTemplate(0);
    const BasicSkeletonTemplate *b1 = lod->fetchBasicSkeletonTemplate(1);
    CHECK(b0->getJointCount() == 12 && b1->getJointCount() == 8 && b0->getLoadedVersion() == 2 && b1->getLoadedVersion() == 1);
    CHECK(b0->getDetailCount() == 1);
    for (int i = 0; i < b0->getJointCount(); ++i)
    {
        const size_t u = static_cast<size_t>(i);
        CHECK(std::strcmp(b0->getJointName(i).getString(), lod0.names[u].c_str()) == 0);
        CHECK(b0->getJointParentIndices()[u] == lod0.parents[u]);
        CHECK(b0->getBindPoseRotations()[u] == lod0.bindRot[u]);
        CHECK(b0->getPreMultiplyRotations()[u] == lod0.pre[u]);
        CHECK(b0->getPostMultiplyRotations()[u] == lod0.post[u]);
        CHECK(b0->getBindPoseTranslations()[u] == lod0.bindTrans[u]);
        CHECK(static_cast<uint32_t>(b0->getJointRotationOrder()[u]) == lod0.order[u]);
        CHECK(b0->getJointIndex(PersistentCrcString(lod0.names[u].c_str(), true)) == i);
    }
    CHECK(b0->getJointIndex(PersistentCrcString("nope", true)) == 0);       // like the release build: not found -> 0
    bool found = true; int idx = 99;
    b0->findJointIndex(PersistentCrcString("nope", true), &idx, &found);
    CHECK(!found && idx == 99);
    CHECK(b0->getTransformNameMap().getTransformCount() == 12);
    CHECK(&b0->getTransformNameMap() == &b0->getTransformNameMap());       // created once
    CHECK(BasicSkeletonTemplate::pointerJointCountAccumulator(5, b0) == 17 && BasicSkeletonTemplate::pointerJointCountAccumulator(5, nullptr) == 5);

    // the argument-less createSkeleton placeholder is gone (is the member in appearance/Skeleton.cpp, appearance tests)

    // bind pose model-to-joint cache: equal attachment chains share one entry; the entry is dropped with the last reference
    BasicSkeletonTemplate::AttachmentChain chain;
    chain.push_back(std::make_pair(std::string("a"), std::string("b")));
    const BasicSkeletonTemplate::TransformVector *tv1 = nullptr, *tv2 = nullptr, *tv3 = nullptr;
    const BasicSkeletonTemplate::ModelToJointInfo *i1 = b0->fetchBindPoseModelToJointTransforms(chain, Transform(), &tv1);
    const BasicSkeletonTemplate::ModelToJointInfo *i2 = b0->fetchBindPoseModelToJointTransforms(chain, Transform(), &tv2);
    CHECK(i1 == i2 && tv1 == tv2 && tv1->size() == 12 && i1->m_referenceCount == 2);
    BasicSkeletonTemplate::AttachmentChain other = chain;
    other.push_back(std::make_pair(std::string("c"), std::string("d")));
    const BasicSkeletonTemplate::ModelToJointInfo *i3 = b0->fetchBindPoseModelToJointTransforms(other, Transform(), &tv3);
    CHECK(i3 != i1);
    b0->releaseBindPoseModelToJointTransforms(i1);
    CHECK(i2->m_referenceCount == 1);
    b0->releaseBindPoseModelToJointTransforms(i2);
    b0->releaseBindPoseModelToJointTransforms(i3);

    b0->release(); b1->release();
    lod->release();
    CHECK(SkeletonTemplateList::getNamedTemplateCount() == 0);

    // an unregistered tag yields no template (the release build of the original returns null)
    CHECK(SkeletonTemplateList::fetch(PersistentCrcString("appearance/skeleton/unknown.skt", true)) == nullptr);

    // skipL0: the first LOD of a multi-LOD skeleton is not loaded
    LodSkeletonTemplate::setSkipL0ForTesting(true);
    const SkeletonTemplate *skipped = SkeletonTemplateList::fetch(PersistentCrcString("appearance/skeleton/lod.skt", true));
    CHECK(skipped->getDetailCount() == 2);
    const BasicSkeletonTemplate *first = skipped->fetchBasicSkeletonTemplate(0);
    CHECK(first->getJointCount() == 8);
    first->release();
    skipped->release();
    LodSkeletonTemplate::setSkipL0ForTesting(false);
    CHECK(SkeletonTemplateList::getNamedTemplateCount() == 0);

    // getDetailCount is capped at 4
    {
        Synth::IffBuilder w;
        w.beginForm("SLOD"); w.beginForm("0000");
        w.beginChunk("INFO"); w.i16(6); w.endChunk();
        for (int i = 0; i < 6; ++i) { w.beginChunk("NAME"); w.str("appearance/skeleton/l2.skt"); w.endChunk(); }
        w.endForm(); w.endForm();
        g_files["appearance/skeleton/six.skt"] = w.bytes();
        const SkeletonTemplate *six = SkeletonTemplateList::fetch(PersistentCrcString("appearance/skeleton/six.skt", true));
        CHECK(six->getDetailCount() == 4);
        six->release();
    }
    CHECK(SkeletonTemplateList::getNamedTemplateCount() == 0);
}

// ---------------------------------------------------------------------------------------------------------------- locomotion
static void testLocomotion()
{
    // translation locomotion: x moves 0 -> 8 over frames 0..8; between frames 2 and 6 the delta is 4 (exact binary arithmetic)
    Synth::KfatSpec spec = tinyKfat();
    spec.hasLocT = true; spec.averageSpeed = 1.5f;
    spec.locT.push_back(std::make_pair(0, Vector(0, 0, 0)));
    spec.locT.push_back(std::make_pair(8, Vector(8, 0, 0)));
    const std::vector<uint8_t> bytes = Synth::buildKfat0003(spec);
    Iff iff(bytes);
    KFAT *t = new KFAT(CrcLowerString("loco"), iff);
    t->fetch();
    Quaternion q(7, 7, 7, 7); Vector v(7, 7, 7);
    int rk = 0, tk = 0;
    t->getLocomotion(2.0f, 6.0f, rk, tk, q, v);
    CHECK(q == Quaternion::identity);
    CHECK(v.x == 4.0f && v.y == 0.0f && v.z == 0.0f);
    CHECK(t->getAverageTranslationSpeed() == 1.5f);

    NameMap names;
    names.add("root");
    AnimationEnvironment env;
    env.setConstFloat(ConstCharCrcLowerString(AnimationEnvironment::appearanceScaleName), 0.5f);
    SkeletalAnimation *a = t->fetchSkeletalAnimation(env, names);
    SkeletalAnimation *replacement = nullptr;
    float remaining = 0.0f;
    a->alterSingleCycle(4.0f / 30.0f, replacement, remaining);                    // frames 0 -> ~4
    a->getScaledLocomotion(q, v);
    CHECK(std::fabs(v.x - 2.0f) < 1e-4f);                                         // 4 units * scale 0.5
    CHECK(std::fabs(a->getCycleScaledLocomotionDistance() - 4.0f) < 1e-5f);       // 8 units * 0.5
    a->release();

    // no locomotion data: identity / zero
    const std::vector<uint8_t> plain = Synth::buildKfat0003(tinyKfat());
    Iff iff2(plain);
    KFAT *p = new KFAT(CrcLowerString("plain"), iff2);
    p->fetch();
    p->getLocomotion(0.0f, 8.0f, rk, tk, q, v);
    CHECK(q == Quaternion::identity && v == Vector::zero);
    p->release();
    t->release();
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    CompressedQuaternion::install();
    SkelIff::setFileReader(mapReader);
    SetupClientSkeletalAnimation::Data data;
    SetupClientSkeletalAnimation::install(data);

    testKfatRoundTrip();
    testCkatRoundTrip();
    testHandComputed();
    testMessageThinning();
    testTransformIndexLookup();
    testErrors();
    testTemplateList();
    testSkeletonTemplates();
    testLocomotion();

    SetupClientSkeletalAnimation::remove();
    PerThreadData::remove();
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
