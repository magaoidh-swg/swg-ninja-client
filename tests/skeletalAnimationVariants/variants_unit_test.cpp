// variants_unit_test -- behavioural tests of the skeletal animation variants (src/client/skeletalAnimation/animation) on SYNTHETIC data.
//
// Children of the templates are ScriptedTemplate / ScriptedAnimation test doubles (VariantsTestSupport.h) whose answers are plain numbers, so every expected value is
// computed by hand from the documented behaviour (the comments show the arithmetic).
#include "AnimationEnvironment.h"
#include "AnimationPriorityMap.h"
#include "ActionGeneratorSkeletalAnimation.h"
#include "ActionGeneratorSkeletalAnimationTemplate.h"
#include "BasePriorityBlendAnimation.h"
#include "ControlledBlendSkeletalAnimation.h"
#include "DirectionSkeletalAnimation.h"
#include "DirectionSkeletalAnimationTemplate.h"
#include "MaskedPrioritySkeletalAnimation.h"
#include "PerThreadData.h"
#include "PriorityBlendAnimation.h"
#include "PriorityBlendAnimationTemplate.h"
#include "ProxySkeletalAnimationTemplate.h"
#include "Random.h"
#include "RandomGenerator.h"
#include "SetupClientSkeletalAnimation.h"
#include "SinglePrioritySkeletalAnimation.h"
#include "SkeletalAnimationConfig.h"
#include "SpeedSkeletalAnimation.h"
#include "SpeedSkeletalAnimationTemplate.h"
#include "StringSelectorSkeletalAnimationTemplate.h"
#include "TimeScaleSkeletalAnimation.h"
#include "TimeScaleSkeletalAnimationTemplate.h"
#include "TimedBlendSkeletalAnimation.h"
#include "TransformMask.h"
#include "VariantsTestSupport.h"
#include "YawSkeletalAnimationTemplate.h"
#include "Fatal.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <set>

using namespace VariantsTest;

static int g_failures = 0;
static int g_checks = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_failures; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_NEAR(a, b, tol) do { ++g_checks; const double va_ = (a), vb_ = (b); if (!(std::fabs(va_ - vb_) <= (tol))) { ++g_failures; std::printf("FAIL %s:%d  %s (%.9g) ~ %s (%.9g)\n", __FILE__, __LINE__, #a, va_, #b, vb_); } } while (0)
#define CHECK_THROWS(expr, text) do { ++g_checks; bool threw = false; std::string what; try { expr; } catch (const SkeletalAnimationError &e) { threw = true; what = e.what(); } \
    if (!threw || what.find(text) == std::string::npos) { ++g_failures; std::printf("FAIL %s:%d  expected SkeletalAnimationError containing \"%s\" from %s (got \"%s\")\n", __FILE__, __LINE__, text, #expr, what.c_str()); } } while (0)

// ---------------------------------------------------------------------------------------------------------------- virtual files
static std::map<std::string, std::vector<uint8_t> > g_files;
static bool mapReader(const char *path, std::vector<uint8_t> &bytes)
{
    std::map<std::string, std::vector<uint8_t> >::const_iterator it = g_files.find(path);
    if (it == g_files.end()) return false;
    bytes = it->second;
    return true;
}

static std::vector<std::string> g_fatals;
static void fatalHook(const char *text) { g_fatals.push_back(text); }

static bool quatNear(const Quaternion &a, const Quaternion &b, double tol)
{
    return std::fabs(a.w - b.w) <= tol && std::fabs(a.x - b.x) <= tol && std::fabs(a.y - b.y) <= tol && std::fabs(a.z - b.z) <= tol;
}
static bool vecNear(const Vector &a, const Vector &b, double tol) { return std::fabs(a.x - b.x) <= tol && std::fabs(a.y - b.y) <= tol && std::fabs(a.z - b.z) <= tol; }

static ScriptedAnimation *makeAnim(const Params &p)
{
    ScriptedAnimation *a = new ScriptedAnimation(nullptr, p);
    a->fetch();
    return a;
}

// loads a template from an IFF builder through the list (anonymous), returned at refcount 1
static const SkeletalAnimationTemplate *loadTemplate(const Synth::IffBuilder &w)
{
    Iff iff(w.bytes());
    return SkeletalAnimationTemplateList::fetch(iff);
}

static void tmplTest(Synth::IffBuilder &w, int id) { writeTestTemplate(w, id); }

// ---------------------------------------------------------------------------------------------------------------- AnimationEnvironment
static void testEnvironment()
{
    AnimationEnvironment env;
    CHECK(env.getMostRecentVisibleGraphicsFrameNumber() == std::numeric_limits<int>::min());
    env.setMostRecentVisibleGraphicsFrameNumber(42);
    CHECK(env.getMostRecentVisibleGraphicsFrameNumber() == 42);
    CHECK(env.getSkeletalAppearance() == nullptr);

    const CrcLowerString name("some_float");
    float &f = env.getFloat(name);
    CHECK(f == 0.0f);                                           // a new entry starts at 0
    f = 3.5f;
    CHECK(&env.getConstFloat(name) == &f && env.getConstFloat(name) == 3.5f);
    for (int i = 0; i < 200; ++i) env.getFloat(CrcLowerString(("other" + std::to_string(i)).c_str())) = static_cast<float>(i);
    CHECK(&env.getFloat(name) == &f && f == 3.5f);              // references stay valid while the map grows
    CHECK(env.getFloat(CrcLowerString("other7")) == 7.0f);

    int &i = env.getInt(name);                                  // the same name in another map is another variable
    CHECK(i == 0 && &env.getConstInt(name) == &i);
    i = -9;
    CHECK(env.getConstInt(name) == -9 && f == 3.5f);

    Vector &v = env.getVector(name);
    CHECK(v.x == 0.0f && v.y == 0.0f && v.z == 0.0f);
    v = Vector(1.0f, 2.0f, 3.0f);
    CHECK(env.getConstVector(name).z == 3.0f && &env.getConstVector(name) == &v);

    CrcLowerString &s = env.getString(name);
    CHECK(s.getString()[0] == '\0');                            // default: the empty CrcLowerString
    s = CrcLowerString("kneeling");
    CHECK(std::strcmp(env.getConstString(name).getString(), "kneeling") == 0);

    // lookups use CrcString ordering: any CrcString with the same CRC and text finds the entry
    CHECK(&env.getFloat(PersistentCrcString("some_float", true)) == &f);
    CHECK(&env.getFloat(TemporaryCrcString("SOME_FLOAT", true)) == &f);          // normalised (lower cased) by the constructor

    CHECK(std::strcmp(AnimationEnvironmentNames::locomotionVelocity().getString(), "loco_vel") == 0);
    CHECK(std::strcmp(AnimationEnvironmentNames::targetDirection().getString(), "tgt_dir") == 0);
    CHECK(std::strcmp(AnimationEnvironmentNames::appearanceScale().getString(), "apr_scale") == 0);
    CHECK(std::strcmp(AnimationEnvironmentNames::yawDirection().getString(), "yaw_dir") == 0);
    CHECK(std::strcmp(AnimationEnvironmentNames::skill().getString(), "skill") == 0);
    CHECK(std::strcmp(AnimationEnvironmentNames::gender().getString(), "gender") == 0);
    CHECK(std::strcmp(AnimationEnvironmentNames::riderPose().getString(), "rider_pose") == 0);
    CHECK(std::strcmp(AnimationEnvironmentNames::mountedCreature().getString(), "mounted_creature") == 0);
    CHECK(AnimationEnvironmentNames::yawDirection().getCrc() == CrcLowerString("yaw_dir").getCrc());
    env.setConstFloat(ConstCharCrcLowerString(AnimationEnvironment::appearanceScaleName), 2.0f);
    CHECK(env.getConstFloat(AnimationEnvironmentNames::appearanceScale()) == 2.0f);
}

// ---------------------------------------------------------------------------------------------------------------- SkeletalAnimation base helpers
static void testSkeletalAnimationBase()
{
    FoundationDebug::setFatalHook(fatalHook);
    CHECK(SkeletalAnimation::getMaxValidReferenceCount() == 15);

    // release outside [1 .. max] is a Fatal; inside it decrements and deletes at zero
    {
        g_fatals.clear();
        ScriptedAnimation *a = new ScriptedAnimation(nullptr, Params());
        a->release();                                           // refcount 0 -> Fatal
        CHECK(g_fatals.size() == 1 && g_fatals[0].find("invalid reference count [0], valid range is [0 .. 15]") != std::string::npos);
        // (the object is intentionally leaked: the original decrements to -1 and does not delete)
        g_fatals.clear();
        ScriptedAnimation *b = makeAnim(Params());
        for (int i = 0; i < 15; ++i) b->fetch();                // 16 references
        b->release();
        CHECK(g_fatals.size() == 1 && g_fatals[0].find("[16]") != std::string::npos);
        g_fatals.clear();
        while (b->getReferenceCount() > 1) b->release();
        CHECK(g_fatals.empty());
        b->release();                                           // 1 -> 0 deletes
        CHECK(g_fatals.empty());
    }

    // template reference handling
    ScriptedTemplate *t = new ScriptedTemplate(Params(), "named_template");
    t->fetch();
    {
        ScriptedAnimation *a = new ScriptedAnimation(t, Params());
        CHECK(t->getReferenceCount() == 2);                     // the constructor fetches the template
        a->fetch();
        CHECK(std::strcmp(a->getTemplateName().getString(), "named_template") == 0);
        a->release();
        CHECK(t->getReferenceCount() == 1);                     // the destructor releases it
    }
    {
        ScriptedAnimation *a = makeAnim(Params());
        CHECK(a->getTemplateName().getString()[0] == '\0');     // no template: the empty string
        a->release();
    }

    // priority ranges / comparisons
    Params lo; lo.transformCount = 3; lo.transformPriority = 5; lo.locomotionPriority = 1;
    Params hi; hi.transformCount = 2; hi.transformPriority = 7; hi.locomotionPriority = 2;
    Params none; none.transformCount = 0;
    ScriptedAnimation *aLo = makeAnim(lo), *aHi = makeAnim(hi), *aNone = makeAnim(none);
    int mn = 0, mx = 0;
    aLo->getTransformPriorityRange(mn, mx);
    CHECK(mn == 5 && mx == 5);
    aNone->getTransformPriorityRange(mn, mx);
    CHECK(mn == -1 && mx == -1);                                // no transforms: (-1, -1)
    CHECK(SkeletalAnimation::compareLocomotionPriority(*aLo, *aHi) == 1);            // a < b -> 1
    CHECK(SkeletalAnimation::compareLocomotionPriority(*aHi, *aLo) == -1);
    CHECK(SkeletalAnimation::compareLocomotionPriority(*aLo, *aLo) == 0);
    CHECK(SkeletalAnimation::compareTransformPriorityRange(*aLo, *aHi) == 1);        // max(lo)=5 < min(hi)=7
    CHECK(SkeletalAnimation::compareTransformPriorityRange(*aHi, *aLo) == -1);
    CHECK(SkeletalAnimation::comparePriority(*aLo, *aHi) == 1);                      // both agree
    Params hi2 = hi; hi2.locomotionPriority = 0;                // transform ranges say "lo below hi", locomotion says "lo above hi"
    ScriptedAnimation *aHi2 = makeAnim(hi2);
    CHECK(SkeletalAnimation::comparePriority(*aLo, *aHi2) == 0);
    aLo->release(); aHi->release(); aHi2->release(); aNone->release();
    t->release();
    FoundationDebug::setFatalHook(nullptr);
}

// ---------------------------------------------------------------------------------------------------------------- TimedBlend
static void testTimedBlend()
{
    Params pa; pa.translation = Vector(2.0f, 4.0f, 8.0f); pa.rotation = Quaternion::identity; pa.transformPriority = 3; pa.locomotionPriority = 1; pa.frameCount = 10; pa.recordedFps = 24.0f; pa.playbackFps = 12.0f;
    pa.cycleDistance = 4.0f; pa.messageCount = 2; pa.locoTranslation = Vector(1.0f, 0.0f, 0.0f);
    Params pb; pb.translation = Vector(6.0f, 8.0f, 16.0f); pb.rotation = yRotation(90.0f); pb.transformPriority = 7; pb.locomotionPriority = 0; pb.frameCount = 20; pb.recordedFps = 30.0f; pb.playbackFps = 6.0f;
    pb.cycleDistance = 8.0f; pb.messageCount = 1; pb.locoTranslation = Vector(3.0f, 0.0f, 0.0f);
    ScriptedAnimation *a = makeAnim(pa), *b = makeAnim(pb);
    TimedBlendSkeletalAnimation *blend = new TimedBlendSkeletalAnimation(a, b, 1.0f, TimedBlendSkeletalAnimation::TP_continueRunning);
    blend->fetch();
    CHECK(a->getReferenceCount() == 2 && b->getReferenceCount() == 2);          // the blend fetched both

    // fraction 0: only animation 1 shows
    Quaternion q; Vector v;
    blend->evaluateTransformComponents(0, q, v);
    CHECK(vecNear(v, Vector(2.0f, 4.0f, 8.0f), 0.0) && quatNear(q, Quaternion::identity, 1e-6));
    CHECK(blend->getTransformCount() == 1 && a->lastIndex == 0);
    CHECK(blend->getTransformPriority(0) == 7);                                  // blending: the MAXIMUM of the two
    CHECK(blend->getLocomotionPriority() == 1);
    CHECK(blend->getFrameCount() == 20 && blend->getRecordedFramesPerSecond() == 30.0f && blend->getPlaybackFramesPerSecond() == 12.0f);
    CHECK(blend->getMessageCount() == 3);                                        // 2 + 1
    // getCycleScaledLocomotionDistance = (1 - 0) * 4 + 8 * 0 = 4
    CHECK(blend->getCycleScaledLocomotionDistance() == 4.0f);

    // alter by 0.25 s of the 1 s blend: fraction 0.25
    SkeletalAnimation *replacement = nullptr; float remaining = -1.0f;
    CHECK(blend->alterSingleCycle(0.25f, replacement, remaining));
    CHECK(replacement == nullptr && remaining == 0.0f);
    CHECK(a->alterCalls == 1 && b->alterCalls == 1 && a->lastDeltaTime == 0.25f);
    CHECK(blend->getBlendFraction() == 0.25f);
    blend->evaluateTransformComponents(0, q, v);
    // translation = t1 * 0.75 + t2 * 0.25 = (1.5 + 1.5, 3 + 2, 6 + 4)
    CHECK(vecNear(v, Vector(3.0f, 5.0f, 10.0f), 1e-6));
    CHECK(quatNear(q, yRotation(22.5f), 1e-5));                                  // slerp(identity, 90 degrees about y, 0.25)
    CHECK(blend->getCycleScaledLocomotionDistance() == 5.0f);                    // 0.75 * 4 + 0.25 * 8
    Vector lt; Quaternion lq;
    blend->getScaledLocomotion(lq, lt);
    CHECK(vecNear(lt, Vector(1.5f, 0.0f, 0.0f), 1e-6));                          // 0.75 * 1 + 0.25 * 3 = 1.5
    std::vector<int> idx; std::vector<float> el;
    blend->getSignaledMessages(idx, el);
    CHECK(idx.size() == 3 && idx[0] == 0 && idx[1] == 1 && idx[2] == 2);         // the second animation's indices are shifted by animation 1's message count
    CHECK(blend->resolveSkeletalAnimation() == a);                               // fraction < 0.5 -> animation 1
    blend->startNewCycle();
    CHECK(a->startNewCycleCalls == 1 && b->startNewCycleCalls == 1);
    blend->setPlaybackFramesPerSecond(15.0f);
    CHECK(a->lastPlaybackFpsSet == 15.0f && b->lastPlaybackFpsSet == 15.0f);

    // finish the blend: animation 1 is dropped, animation 2 receives the time, "continue running" returns true with no replacement
    CHECK(blend->alterSingleCycle(1.0f, replacement, remaining) && replacement == nullptr && remaining == 0.0f);
    CHECK(blend->getBlendFraction() == 1.0f && blend->getAnimation1() == nullptr);
    CHECK(a->getReferenceCount() == 1 && b->alterCalls == 2 && b->lastDeltaTime == 1.0f);
    blend->evaluateTransformComponents(0, q, v);
    CHECK(vecNear(v, pb.translation, 0.0) && quatNear(q, pb.rotation, 1e-6));
    CHECK(blend->getTransformPriority(0) == 7 && blend->getMessageCount() == 1 && blend->getFrameCount() == 20);
    CHECK(blend->resolveSkeletalAnimation() == b);

    // setNewBlendTarget(c, 0.5): b becomes animation 1, fraction restarts at 1 - 1 = 0, rate (1 - 0) / 0.5
    Params pc; pc.translation = Vector(10.0f, 10.0f, 10.0f);
    ScriptedAnimation *c = makeAnim(pc);
    blend->setNewBlendTarget(c, 0.5f);
    CHECK(blend->getAnimation1() == b && blend->getAnimation2() == c && blend->getBlendFraction() == 0.0f);
    blend->alterBlendTime(0.25f);                                                // does not touch the children
    CHECK(blend->getBlendFraction() == 0.5f && b->alterCalls == 2 && c->alterCalls == 0);
    blend->setNewBlendTarget(c, 0.5f);                                           // same target again: fraction 1, no blend
    CHECK(blend->getBlendFraction() == 1.0f);
    blend->setNewBlendTarget(a, 0.0f);                                           // not positive: ignored
    CHECK(blend->getAnimation2() == c);

    // stop-when-complete: returns false with animation 2 as the replacement
    {
        ScriptedAnimation *x = makeAnim(pa), *y = makeAnim(pb);
        TimedBlendSkeletalAnimation *stop = new TimedBlendSkeletalAnimation(x, y, 0.5f, TimedBlendSkeletalAnimation::TP_stopWhenBlendCompletes);
        stop->fetch();
        SkeletalAnimation *rep = nullptr; float rem = -1.0f;
        CHECK(!stop->alterSingleCycle(0.75f, rep, rem));
        CHECK(rep == y && rem == 0.0f && stop->getBlendFraction() == 1.0f);
        stop->release(); x->release(); y->release();
    }
    // blend time below the minimum is raised to 0.001 for the rate only
    {
        ScriptedAnimation *x = makeAnim(pa), *y = makeAnim(pb);
        TimedBlendSkeletalAnimation *quick = new TimedBlendSkeletalAnimation(x, y, 0.0f, TimedBlendSkeletalAnimation::TP_continueRunning);
        quick->fetch();
        SkeletalAnimation *rep = nullptr; float rem = 0.0f;
        quick->alterSingleCycle(0.0f, rep, rem);                                 // current 0 <= end 0: blend = rate * 0 = 0
        CHECK(quick->getBlendFraction() == 0.0f);
        quick->release(); x->release(); y->release();
    }
    // single animation constructor: fraction 1, behaves as that animation
    {
        ScriptedAnimation *x = makeAnim(pa);
        TimedBlendSkeletalAnimation *only = new TimedBlendSkeletalAnimation(x);
        only->fetch();
        CHECK(only->getBlendFraction() == 1.0f && only->getAnimation1() == nullptr && x->getReferenceCount() == 2);
        only->evaluateTransformComponents(0, q, v);
        CHECK(vecNear(v, pa.translation, 0.0));
        only->release(); x->release();
    }
    // null children: identity / zero / INT_MIN / 0
    {
        TimedBlendSkeletalAnimation *empty = new TimedBlendSkeletalAnimation(static_cast<SkeletalAnimation *>(nullptr));
        empty->fetch();
        empty->evaluateTransformComponents(0, q, v);
        CHECK(vecNear(v, Vector::zero, 0.0) && quatNear(q, Quaternion::identity, 0.0));
        CHECK(empty->getTransformPriority(0) == std::numeric_limits<int>::min() && empty->getTransformCount() == 0 && empty->getMessageCount() == 0);
        CHECK(empty->resolveSkeletalAnimation() == nullptr);
        empty->release();
    }
    blend->release(); a->release(); b->release(); c->release();
}

// ---------------------------------------------------------------------------------------------------------------- ControlledBlend
static void testControlledBlend()
{
    Params pa; pa.translation = Vector(2.0f, 4.0f, 8.0f); pa.rotation = Quaternion::identity; pa.transformPriority = 3; pa.cycleDistance = 4.0f; pa.frameCount = 10; pa.messageCount = 1;
    Params pb; pb.translation = Vector(6.0f, 8.0f, 16.0f); pb.rotation = yRotation(90.0f); pb.transformPriority = 7; pb.cycleDistance = 8.0f; pb.frameCount = 20; pb.messageCount = 2;
    ScriptedAnimation *a = makeAnim(pa), *b = makeAnim(pb);

    ControlledBlendSkeletalAnimation *simple = new ControlledBlendSkeletalAnimation(true, ControlledBlendSkeletalAnimation::BE_simpleBlend);
    simple->fetch();
    CHECK(simple->getBlendFactor() == 0.5f && simple->getTransformCount() == 0);
    simple->setAnimation1(a);
    simple->setAnimation2(b);
    CHECK(a->getReferenceCount() == 2 && b->getReferenceCount() == 2);
    simple->setAnimation1(a);                                                    // fetch first, release after: same animation stays alive
    CHECK(a->getReferenceCount() == 2);
    simple->setBlendFactor(0.25f);
    Quaternion q; Vector v;
    simple->evaluateTransformComponents(0, q, v);
    CHECK(vecNear(v, Vector(3.0f, 5.0f, 10.0f), 1e-6) && quatNear(q, yRotation(22.5f), 1e-5));        // (1 - f) * a + f * b
    CHECK(simple->getCycleScaledLocomotionDistance() == 5.0f);
    CHECK(simple->getTransformPriority(0) == 7 && simple->getFrameCount() == 20);
    // message functions use animation 1 below a fraction of 0.5, animation 2 from 0.5
    CHECK(simple->getMessageCount() == 1);
    simple->setBlendFactor(0.5f);
    CHECK(simple->getMessageCount() == 2 && simple->resolveSkeletalAnimation() == b);
    SkeletalAnimation *rep = reinterpret_cast<SkeletalAnimation *>(0x1); float rem = 5.0f;
    CHECK(simple->alterSingleCycle(1.0f, rep, rem) && rep == nullptr && rem == 0.0f && a->alterCalls == 0);   // alter is ignored
    simple->startNewCycle();
    CHECK(a->startNewCycleCalls == 1 && b->startNewCycleCalls == 1);

    ControlledBlendSkeletalAnimation *anchored = new ControlledBlendSkeletalAnimation(true, ControlledBlendSkeletalAnimation::BE_anchoredBlend);
    anchored->fetch();
    anchored->setAnimation1(a);
    anchored->setAnimation2(b);
    anchored->setBlendFactor(0.25f);
    anchored->evaluateTransformComponents(0, q, v);
    // anchored translation = a + f * (b - a) = (2 + 1, 4 + 1, 8 + 2); anchored rotation = slerp(identity, b * conj(a), f) * a = slerp(identity, y90, 0.25)
    CHECK(vecNear(v, Vector(3.0f, 5.0f, 10.0f), 1e-6) && quatNear(q, yRotation(22.5f), 1e-5));
    CHECK(ControlledBlendSkeletalAnimation::anchoredVectorBlender(Vector(1, 2, 3), Vector(3, 6, 9), 0.5f).y == 4.0f);
    CHECK(ControlledBlendSkeletalAnimation::simpleVectorBlender(Vector(1, 2, 3), Vector(3, 6, 9), 0.5f).z == 6.0f);
    // an anchored rotation blend between two non-identity rotations: a = 30 degrees, b = 90 degrees, f = 0.5 -> 60 degrees
    CHECK(quatNear(ControlledBlendSkeletalAnimation::anchoredQuaternionBlender(yRotation(30.0f), yRotation(90.0f), 0.5f), yRotation(60.0f), 1e-5));
    CHECK(quatNear(ControlledBlendSkeletalAnimation::simpleQuaternionBlender(yRotation(30.0f), yRotation(90.0f), 0.5f), yRotation(60.0f), 1e-5));

    // empty blend: transform count 0, priorities INT_MIN
    ControlledBlendSkeletalAnimation *empty = new ControlledBlendSkeletalAnimation(false, ControlledBlendSkeletalAnimation::BE_simpleBlend);
    empty->fetch();
    CHECK(empty->getTransformPriority(0) == std::numeric_limits<int>::min() && empty->getMessageCount() == 0 && empty->resolveSkeletalAnimation() == nullptr);
    empty->release(); anchored->release(); simple->release(); a->release(); b->release();
}

// ---------------------------------------------------------------------------------------------------------------- BlendData
static void testBlendData()
{
    typedef BasePriorityBlendAnimation::BlendData BD;
    CHECK(BasePriorityBlendAnimation::getBlendTime() == 0.25f && BasePriorityBlendAnimation::getBlendFractionPerTime() == 4.0f);
    BD d;
    CHECK(d.m_currentState == BasePriorityBlendAnimation::BS_playB && d.m_blendFraction == 1.0f);
    // playB, A below B: stays
    d.update(0.1f, 1, 5);
    CHECK(d.m_currentState == 2 && d.m_blendFraction == 1.0f);
    // A above B: playB -> blendToA, which immediately blends in the same call: 1 - 4 * 0.1 = 0.6
    d.update(0.1f, 5, 3);
    CHECK(d.m_currentState == 3);
    CHECK_NEAR(d.m_blendFraction, 0.6, 1e-6);
    // continue: 0.6 - 4 * 0.1 = 0.2
    d.update(0.1f, 5, 3);
    CHECK_NEAR(d.m_blendFraction, 0.2, 1e-6);
    // reaching 0: playA
    d.update(0.1f, 5, 3);
    CHECK(d.m_currentState == 0 && d.m_blendFraction == 0.0f);
    // playA with B > A: -> blendToB, blends in the same call
    d.update(0.1f, 1, 5);
    CHECK(d.m_currentState == 1);
    CHECK_NEAR(d.m_blendFraction, 0.4, 1e-6);
    // priorities flip while blending: blendToB with A >= B turns around (blendToA) and subtracts: 0.4 - 4 * 0.05 = 0.2
    d.update(0.05f, 5, 5);
    CHECK(d.m_currentState == 3);
    CHECK_NEAR(d.m_blendFraction, 0.2, 1e-6);
    // reaching 1: playB
    d.update(0.25f, 1, 5);                                                       // turns back to blendToB, 0.2 + 1.0 >= 1
    CHECK(d.m_currentState == 2 && d.m_blendFraction == 1.0f);
    // equal priorities in playA stay in playA (B <= A returns)
    BD e; e.m_currentState = 0; e.m_blendFraction = 0.0f;
    e.update(1.0f, 4, 4);
    CHECK(e.m_currentState == 0 && e.m_blendFraction == 0.0f);
    // playB with A == B: A < B is false -> turns to blendToA
    BD f; f.update(0.0f, 4, 4);
    CHECK(f.m_currentState == 3 && f.m_blendFraction == 1.0f);
}

// ---------------------------------------------------------------------------------------------------------------- PriorityBlend
static void testPriorityBlend()
{
    Params pa; pa.transformCount = 3; pa.transformPriority = 1; pa.locomotionPriority = 0; pa.translation = Vector(10.0f, 0.0f, 0.0f); pa.rotation = Quaternion::identity;
    pa.locoTranslation = Vector(10.0f, 0.0f, 0.0f); pa.remainingTime = 0.0f; pa.cycleDistance = 1.0f; pa.frameCount = 5;
    Params pb; pb.transformCount = 3; pb.transformPriority = 5; pb.locomotionPriority = 4; pb.translation = Vector(0.0f, 0.0f, 20.0f); pb.rotation = yRotation(90.0f);
    pb.locoTranslation = Vector(0.0f, 0.0f, 20.0f); pb.cycleDistance = 2.0f; pb.frameCount = 6;
    testParams()[1] = pa; testParams()[2] = pb;

    // template from IFF: FORM PBAT { FORM 0000 { INFO { int8 primary = 1 } FORM COMP { TEST 1 } FORM COMP { TEST 2 } } }
    Synth::IffBuilder w;
    w.beginForm("PBAT"); w.beginForm("0000");
    w.beginChunk("INFO"); w.u8(1); w.endChunk();
    w.beginForm("COMP"); tmplTest(w, 1); w.endForm();
    w.beginForm("COMP"); tmplTest(w, 2); w.endForm();
    w.endForm(); w.endForm();
    const SkeletalAnimationTemplate *t = loadTemplate(w);
    const PriorityBlendAnimationTemplate *pbt = dynamic_cast<const PriorityBlendAnimationTemplate *>(t);
    CHECK(pbt != nullptr && pbt->getPrimaryAnimationIndex() == 1);
    ScriptedTemplate *ta = createdTemplates()[1], *tb = createdTemplates()[2];
    CHECK(ta->getReferenceCount() == 1 && tb->getReferenceCount() == 1);
    const SkeletalAnimationTemplate *f0 = pbt->fetchComponentAnimationTemplate(0);
    CHECK(f0 == ta && ta->getReferenceCount() == 2);
    f0->release();

    AnimationEnvironment env;
    NameListMap names(3);
    SkeletalAnimation *anim = t->fetchSkeletalAnimation(env, names);
    CHECK(anim != nullptr && anim->getReferenceCount() == 1);
    ScriptedAnimation *a = ta->lastCreated, *b = tb->lastCreated;
    CHECK(a->getReferenceCount() == 1 && b->getReferenceCount() == 1);          // only the blend holds them: the template dropped its creation references
    a->fetch(); b->fetch();                                                     // keep them alive past anim for the checks below
    CHECK(anim->getTransformCount() == 3);
    // initial state playB everywhere
    Quaternion q; Vector v;
    anim->evaluateTransformComponents(1, q, v);
    CHECK(vecNear(v, pb.translation, 0.0));
    CHECK(anim->getTransformPriority(0) == 5);                                   // max of 1 and 5
    CHECK(anim->getLocomotionPriority() == 4);                                   // the primary (index 1 = b) animation
    CHECK(anim->resolveSkeletalAnimation() == b);
    CHECK(anim->getFrameCount() == 6 && anim->getCycleScaledLocomotionDistance() == 2.0f);
    CHECK(anim->getRecordedFramesPerSecond() == 30.0f);

    // alter: the primary animation b is altered; a receives the time b used up
    SkeletalAnimation *rep = nullptr; float rem = 0.0f;
    CHECK(anim->alterSingleCycle(0.1f, rep, rem));
    CHECK(b->alterCalls == 1 && a->alterCalls == 1 && a->lastDeltaTime == 0.1f);
    anim->evaluateTransformComponents(0, q, v);
    CHECK(vecNear(v, pb.translation, 0.0));                                      // still B (A has the lower priority)
    // raise A's priority above B: the blend turns around and moves towards A
    a->params.transformPriority = 9;
    CHECK(anim->alterSingleCycle(0.1f, rep, rem));
    anim->evaluateTransformComponents(0, q, v);
    // fraction = 1 - 4 * 0.1 = 0.6: translation = tA * (1 - 0.6) + tB * 0.6 = (4, 0, 12)
    CHECK(vecNear(v, Vector(4.0f, 0.0f, 12.0f), 1e-5));
    CHECK(quatNear(q, yRotation(54.0f), 1e-5));                                  // slerp(identity, y90, 0.6)
    // the locomotion blend follows the locomotion priorities (A: 0 below B: 4): still playB
    Quaternion lq; Vector lv;
    anim->getScaledLocomotion(lq, lv);
    CHECK(vecNear(lv, pb.locoTranslation, 0.0));
    anim->startNewCycle();
    CHECK(a->startNewCycleCalls == 1 && b->startNewCycleCalls == 1);

    // a primary animation that dies: replacement handed to the caller
    Params dying = pb; dying.dieAfterAlters = 0;
    ScriptedAnimation *repl = makeAnim(pa);
    dying.replacement = repl;
    b->params = dying;
    CHECK(!anim->alterSingleCycle(0.1f, rep, rem) && rep == repl);
    anim->release();
    repl->release();
    a->release(); b->release();
    t->release();

    // errors
    Synth::IffBuilder bad;
    bad.beginForm("PBAT"); bad.beginForm("0007"); bad.endForm(); bad.endForm();
    CHECK_THROWS(loadTemplate(bad), "unsupported PriorityBlendAnimationTemplate version [0007]");
    // fewer than two COMP forms
    Synth::IffBuilder one;
    one.beginForm("PBAT"); one.beginForm("0000"); one.beginChunk("INFO"); one.u8(0); one.endChunk(); one.beginForm("COMP"); tmplTest(one, 1); one.endForm(); one.endForm(); one.endForm();
    const SkeletalAnimationTemplate *t1 = loadTemplate(one);
    const PriorityBlendAnimationTemplate *p1 = dynamic_cast<const PriorityBlendAnimationTemplate *>(t1);
    const SkeletalAnimationTemplate *second = p1->fetchComponentAnimationTemplate(1);
    CHECK(second == nullptr);
    t1->release();
}

// ---------------------------------------------------------------------------------------------------------------- Yaw
static void testYaw()
{
    Params pl; pl.translation = Vector(1.0f, 0.0f, 0.0f); pl.id = 1;
    Params pr; pr.translation = Vector(2.0f, 0.0f, 0.0f); pr.id = 2;
    Params pn; pn.translation = Vector(3.0f, 0.0f, 0.0f); pn.id = 3;
    testParams()[11] = pl; testParams()[12] = pr; testParams()[13] = pn;

    Synth::IffBuilder w;
    w.beginForm("YWAT"); w.beginForm("0000");
    w.beginForm("YNEG"); tmplTest(w, 11); w.endForm();
    w.beginForm("YPOS"); tmplTest(w, 12); w.endForm();
    w.beginForm("NONE"); tmplTest(w, 13); w.endForm();
    w.endForm(); w.endForm();
    const SkeletalAnimationTemplate *t = loadTemplate(w);
    YawSkeletalAnimationTemplate *yt = const_cast<YawSkeletalAnimationTemplate *>(dynamic_cast<const YawSkeletalAnimationTemplate *>(t));
    CHECK(yt != nullptr);
    const SkeletalAnimationTemplate *left = yt->fetchYawLeftAnimationTemplate();
    CHECK(left == createdTemplates()[11] && left->getReferenceCount() == 2);
    left->release();

    AnimationEnvironment env;
    NameListMap names(1);
    SkeletalAnimation *yaw = t->fetchSkeletalAnimation(env, names);
    CHECK(yaw->getReferenceCount() == 1);
    ScriptedAnimation *aL = createdTemplates()[11]->lastCreated, *aR = createdTemplates()[12]->lastCreated, *aN = createdTemplates()[13]->lastCreated;
    CHECK(aL->getReferenceCount() == 1 && aR->getReferenceCount() == 1 && aN->getReferenceCount() == 3);   // the none animation is held by the yaw animation and twice by the initial blend (both blend slots)
    int &yawDirection = env.getInt(AnimationEnvironmentNames::yawDirection());

    SkeletalAnimation *rep = nullptr; float rem = 0.0f;
    Quaternion q; Vector v;
    // yaw direction 0: the none animation (it is notified of a new cycle once)
    CHECK(yaw->alterSingleCycle(0.1f, rep, rem));
    CHECK(aN->startNewCycleCalls == 1 && aL->startNewCycleCalls == 0 && aR->startNewCycleCalls == 0);
    yaw->evaluateTransformComponents(0, q, v);
    CHECK(vecNear(v, Vector(3.0f, 0.0f, 0.0f), 1e-6));
    CHECK(yaw->alterSingleCycle(0.1f, rep, rem));
    CHECK(aN->startNewCycleCalls == 1);                                          // unchanged choice: no new cycle
    // yaw < 0: left, blended over 0.3 s
    yawDirection = -4;
    CHECK(yaw->alterSingleCycle(0.15f, rep, rem));
    CHECK(aL->startNewCycleCalls == 1);
    yaw->evaluateTransformComponents(0, q, v);
    // blend fraction after 0.15 of 0.3 s = 0.5: x = 3 * 0.5 + 1 * 0.5 = 2
    CHECK_NEAR(v.x, 2.0, 1e-5);
    CHECK(yaw->alterSingleCycle(0.3f, rep, rem));
    yaw->evaluateTransformComponents(0, q, v);
    CHECK(vecNear(v, Vector(1.0f, 0.0f, 0.0f), 1e-6));                          // fully left
    // yaw > 0: right
    yawDirection = 7;
    CHECK(yaw->alterSingleCycle(0.5f, rep, rem));
    yaw->evaluateTransformComponents(0, q, v);
    CHECK(vecNear(v, Vector(2.0f, 0.0f, 0.0f), 1e-6) && aR->startNewCycleCalls == 1);
    CHECK(yaw->resolveSkeletalAnimation() != nullptr);
    yaw->release();
    t->release();

    // only a none child: left/right requests fall back to it
    Synth::IffBuilder w2;
    w2.beginForm("YWAT"); w2.beginForm("0000"); w2.beginForm("NONE"); tmplTest(w2, 13); w2.endForm(); w2.endForm(); w2.endForm();
    const SkeletalAnimationTemplate *t2 = loadTemplate(w2);
    SkeletalAnimation *y2 = t2->fetchSkeletalAnimation(env, names);
    yawDirection = -1;
    CHECK(y2->alterSingleCycle(0.1f, rep, rem));
    y2->evaluateTransformComponents(0, q, v);
    CHECK(vecNear(v, Vector(3.0f, 0.0f, 0.0f), 1e-6));
    y2->release(); t2->release();

    // an empty template makes an animation that evaluates to identity
    Synth::IffBuilder w3;
    w3.beginForm("YWAT"); w3.beginForm("0000"); w3.endForm(); w3.endForm();
    const SkeletalAnimationTemplate *t3 = loadTemplate(w3);
    SkeletalAnimation *y3 = t3->fetchSkeletalAnimation(env, names);
    CHECK(y3->alterSingleCycle(0.1f, rep, rem));
    y3->evaluateTransformComponents(0, q, v);
    CHECK(vecNear(v, Vector::zero, 0.0) && quatNear(q, Quaternion::identity, 0.0));
    y3->release(); t3->release();

    Synth::IffBuilder bad;
    bad.beginForm("YWAT"); bad.beginForm("0001"); bad.endForm(); bad.endForm();
    CHECK_THROWS(loadTemplate(bad), "unknown or unsupported YawSkeletalAnimationTemplate version [0001]");
}

// ---------------------------------------------------------------------------------------------------------------- TimeScale
static void testTimeScale()
{
    Params pc; pc.remainingTime = 0.5f; pc.translation = Vector(1.0f, 2.0f, 3.0f);
    testParams()[21] = pc;
    Synth::IffBuilder w;
    w.beginForm("TSCL"); w.beginForm("0000");
    w.beginChunk("INFO"); w.f32(2.0f); w.endChunk();
    tmplTest(w, 21);
    w.endForm(); w.endForm();
    const SkeletalAnimationTemplate *t = loadTemplate(w);
    TimeScaleSkeletalAnimationTemplate *ts = const_cast<TimeScaleSkeletalAnimationTemplate *>(dynamic_cast<const TimeScaleSkeletalAnimationTemplate *>(t));
    CHECK(ts != nullptr && ts->getFrameRateMultiplier() == 2.0f && ts->getInverseFrameRateMultiplier() == 0.5f);
    AnimationEnvironment env;
    NameListMap names(1);
    SkeletalAnimation *anim = t->fetchSkeletalAnimation(env, names);
    CHECK(anim != nullptr && anim->getReferenceCount() == 1);
    ScriptedAnimation *child = createdTemplates()[21]->lastCreated;
    CHECK(child->getReferenceCount() == 1);                                       // held by the wrapper only
    SkeletalAnimation *rep = nullptr; float rem = 0.0f;
    CHECK(anim->alterSingleCycle(0.25f, rep, rem));
    CHECK(child->lastDeltaTime == 0.5f);                                          // dt * multiplier
    CHECK(rem == 0.25f);                                                          // remaining 0.5 * inverse 0.5
    Quaternion q; Vector v;
    anim->evaluateTransformComponents(0, q, v);
    CHECK(vecNear(v, pc.translation, 0.0));
    anim->release();

    ts->setFrameRateMultiplier(0.0f);                                             // rejected
    CHECK(ts->getFrameRateMultiplier() == 2.0f);
    ts->setFrameRateMultiplier(-1.0f);
    CHECK(ts->getFrameRateMultiplier() == 2.0f);
    ts->setFrameRateMultiplier(4.0f);
    CHECK(ts->getFrameRateMultiplier() == 4.0f && ts->getInverseFrameRateMultiplier() == 0.25f);
    ts->setChildTemplate(nullptr);
    CHECK(ts->fetchSkeletalAnimation(env, names) == nullptr);                    // no child: no animation
    t->release();

    Synth::IffBuilder bad;
    bad.beginForm("TSCL"); bad.beginForm("0002"); bad.endForm(); bad.endForm();
    CHECK_THROWS(loadTemplate(bad), "unknown or unsupported TimeScaleSkeletalAnimationTemplate version [0002]");
}

// ---------------------------------------------------------------------------------------------------------------- StringSelector
static void testStringSelector()
{
    for (int i = 0; i < 3; ++i)
    {
        Params p; p.translation = Vector(static_cast<float>(i + 1), 0.0f, 0.0f); p.id = 30 + i;
        testParams()[30 + i] = p;
    }
    // variable "Pose"; templates 30 (stand), 31 (kneel), 32 (other); values: stand -> 0, kneel -> 1, crouch -> 1; default -> 2
    Synth::IffBuilder w;
    w.beginForm("SSAT"); w.beginForm("0000");
    w.beginChunk("INFO"); w.str("Pose"); w.endChunk();
    w.beginForm("ANMS");
    w.beginChunk("INFO"); w.i16(3); w.endChunk();
    tmplTest(w, 30); tmplTest(w, 31); tmplTest(w, 32);
    w.endForm();
    w.beginChunk("VAL "); w.i16(4); w.str("stand"); w.i16(0); w.str("kneel"); w.i16(1); w.str("crouch"); w.i16(1); w.str("bad"); w.i16(9); w.endChunk();
    w.beginChunk("DFLT"); w.i16(2); w.endChunk();
    w.endForm(); w.endForm();
    const SkeletalAnimationTemplate *t = loadTemplate(w);
    StringSelectorSkeletalAnimationTemplate *ss = const_cast<StringSelectorSkeletalAnimationTemplate *>(dynamic_cast<const StringSelectorSkeletalAnimationTemplate *>(t));
    CHECK(ss != nullptr);
    CHECK(std::strcmp(ss->getEnvironmentVariableName().getString(), "pose") == 0);            // the name is lower cased
    CHECK(ss->getSelectionAnimationTemplateCount() == 3);
    CHECK(ss->hasValue(CrcLowerString("stand")) && ss->hasValue(CrcLowerString("crouch")) && !ss->hasValue(CrcLowerString("bad")));   // index 9 is out of range: not mapped
    CHECK(ss->getSelectionIndexForValue(CrcLowerString("stand")) == 0);
    CHECK(ss->getSelectionIndexForValue(CrcLowerString("crouch")) == 1);
    CHECK(ss->getSelectionIndexForValue(CrcLowerString("nonsense")) == 2);                    // default template
    CHECK(ss->getDefaultTemplate() == createdTemplates()[32]);
    const SkeletalAnimationTemplate *for_k = ss->fetchConstAnimationTemplateForValue(CrcLowerString("kneel"));
    CHECK(for_k == createdTemplates()[31] && for_k->getReferenceCount() == 2);
    for_k->release();
    CHECK(ss->getSelectionValueCount(createdTemplates()[31]) == 2);
    CHECK(ss->getSelectionValueCount(nullptr) == 0);
    // values of template 31 in map (CRC) order: "kneel" and "crouch"
    std::set<std::string> values;
    values.insert(ss->getSelectionValue(createdTemplates()[31], 0).getString());
    values.insert(ss->getSelectionValue(createdTemplates()[31], 1).getString());
    CHECK(values.count("kneel") && values.count("crouch"));
    CHECK(ss->getSelectionValue(createdTemplates()[31], 2).getString()[0] == '\0');

    // runtime: the animation follows the environment string
    AnimationEnvironment env;
    NameListMap names(5);
    SkeletalAnimation *anim = t->fetchSkeletalAnimation(env, names);
    CrcLowerString &pose = env.getString(CrcLowerString("pose"));
    SkeletalAnimation *rep = nullptr; float rem = 0.0f;
    Quaternion q; Vector v;
    CHECK(anim->getTransformCount() == 5);                                        // from the TransformNameMap
    pose = CrcLowerString("kneel");
    CHECK(anim->alterSingleCycle(0.1f, rep, rem) && rep == nullptr);
    anim->evaluateTransformComponents(0, q, v);
    CHECK(v.x == 2.0f);
    CHECK(createdTemplates()[31]->createCount == 1 && createdTemplates()[30]->createCount == 0);   // children are created lazily
    pose = CrcLowerString("stand");
    anim->alterSingleCycle(0.1f, rep, rem);
    anim->evaluateTransformComponents(0, q, v);
    CHECK(v.x == 1.0f);
    pose = CrcLowerString("kneel");
    anim->alterSingleCycle(0.1f, rep, rem);
    CHECK(createdTemplates()[31]->createCount == 1);                              // the kneel animation is kept
    pose = CrcLowerString("whatever");
    anim->alterSingleCycle(0.1f, rep, rem);
    anim->evaluateTransformComponents(0, q, v);
    CHECK(v.x == 3.0f);                                                           // default
    CHECK(anim->resolveSkeletalAnimation() == createdTemplates()[32]->lastCreated);
    anim->release();

    // authoring API (reference counts as in the original, including the reference taken by removeSelectionTemplateIfUnreferenced)
    ScriptedTemplate *extra = new ScriptedTemplate(Params(), "extra");
    extra->fetch();                                                               // our reference: 1
    ss->addSelectionAnimationTemplateMapping(extra, CrcLowerString("kneel"));      // replaces kneel -> template 31, adds the template
    CHECK(ss->getSelectionAnimationTemplateCount() == 4 && extra->getReferenceCount() == 2);
    CHECK(ss->getSelectionIndexForValue(CrcLowerString("kneel")) == 3);
    CHECK(ss->getSelectionValueCount(createdTemplates()[31]) == 1);               // template 31 is still used by "crouch"
    ss->deleteSelectionAnimationTemplateMapping(extra, CrcLowerString("kneel"));
    CHECK(!ss->hasValue(CrcLowerString("kneel")));
    // the old default (template 32) is no longer referenced: it leaves the vector, and the quirk of gives it an extra reference
    ScriptedTemplate *oldDefault = createdTemplates()[32];
    CHECK(oldDefault->getReferenceCount() == 1);
    ss->setDefaultTemplate(extra);
    CHECK(ss->getDefaultTemplate() == extra && ss->getSelectionAnimationTemplateCount() == 3 && oldDefault->getReferenceCount() == 2);
    ss->removeSelectionAnimationTemplate(extra);
    CHECK(ss->getSelectionAnimationTemplateCount() == 2 && ss->getDefaultTemplate() == nullptr);
    CHECK(extra->getReferenceCount() == 1);                                       // the vector's reference was released
    extra->release();
    oldDefault->release();                                                        // the quirk reference (the template is still owned once more by nobody: it dies with the second release)
    t->release();

    // standalone default template: "<unspecified>"
    StringSelectorSkeletalAnimationTemplate *empty = new StringSelectorSkeletalAnimationTemplate();
    empty->fetch();
    CHECK(std::strcmp(empty->getEnvironmentVariableName().getString(), "<unspecified>") == 0 && empty->getSelectionAnimationTemplateCount() == 0);
    empty->release();

    Synth::IffBuilder bad;
    bad.beginForm("SSAT"); bad.beginForm("0003"); bad.endForm(); bad.endForm();
    CHECK_THROWS(loadTemplate(bad), "unknown or unsupported StringSelectorSkeletalAnimationTemplate version [0003]");
}

// ---------------------------------------------------------------------------------------------------------------- Speed
static void testSpeed()
{
    // choices (recorded speed = cycle distance / (frames / fps)): idle 0, slow 2, fast 4 (30 frames at 30 fps = 1 s per cycle)
    Params idle; idle.cycleDistance = 0.0f; idle.translation = Vector(0.5f, 0.0f, 0.0f); idle.transformPriority = 1; idle.locomotionPriority = 1; idle.frameCount = 30;
    Params slow; slow.cycleDistance = 2.0f; slow.translation = Vector(2.0f, 0.0f, 0.0f); slow.transformPriority = 2; slow.locomotionPriority = 2; slow.frameCount = 30; slow.remainingTime = 0.0f;
    Params fast; fast.cycleDistance = 4.0f; fast.translation = Vector(4.0f, 0.0f, 0.0f); fast.transformPriority = 3; fast.locomotionPriority = 3; fast.frameCount = 30;
    testParams()[40] = idle; testParams()[41] = fast; testParams()[42] = slow;       // deliberately not sorted
    Synth::IffBuilder w;
    w.beginForm("SPAT"); w.beginForm("0000");
    w.beginChunk("INFO"); w.u8(3); w.endChunk();
    tmplTest(w, 41); tmplTest(w, 40); tmplTest(w, 42);
    w.endForm(); w.endForm();
    const SkeletalAnimationTemplate *t = loadTemplate(w);
    const SpeedSkeletalAnimationTemplate *st = dynamic_cast<const SpeedSkeletalAnimationTemplate *>(t);
    CHECK(st != nullptr && st->getSpeedChoiceCount() == 3);

    AnimationEnvironment env;
    NameListMap names(2);
    Vector &velocity = env.getVector(AnimationEnvironmentNames::locomotionVelocity());
    SkeletalAnimation *base = t->fetchSkeletalAnimation(env, names);
    SpeedSkeletalAnimation *anim = dynamic_cast<SpeedSkeletalAnimation *>(base);
    CHECK(anim != nullptr && anim->getSpeedChoiceCountForTesting() == 2);
    CHECK(anim->getSpeedChoiceForTesting(0)->getRecordedSpeed() == 2.0f && anim->getSpeedChoiceForTesting(1)->getRecordedSpeed() == 4.0f);   // sorted ascending
    CHECK(anim->getSpeedChoiceForTesting(0)->getFactorDesiredSpeedToPlaybackFps() == 15.0f);   // recorded fps / recorded speed = 30 / 2
    CHECK(anim->getTransformCount() == 2);
    ScriptedAnimation *aIdle = createdTemplates()[40]->lastCreated, *aSlow = createdTemplates()[42]->lastCreated, *aFast = createdTemplates()[41]->lastCreated;

    Quaternion q; Vector v;
    SkeletalAnimation *rep = nullptr; float rem = 0.0f;
    // idle: velocity 0 -> the idle animation is altered, the evaluation shows idle
    CHECK(anim->alterSingleCycle(0.1f, rep, rem));
    CHECK(anim->getStateForTesting() == SpeedSkeletalAnimation::S_idle && aIdle->alterCalls == 1 && aSlow->alterCalls == 0);
    anim->evaluateTransformComponents(0, q, v);
    CHECK(vecNear(v, Vector(0.5f, 0.0f, 0.0f), 1e-6));
    CHECK(anim->getTransformPriority(0) == 1 && anim->getLocomotionPriority() == 1);

    // velocity magnitude 3 (a 3-4-5 triangle scaled: (1.8, 0, 2.4)): between slow (2) and fast (4)
    velocity = Vector(1.8f, 0.0f, 2.4f);
    CHECK(anim->alterSingleCycle(0.1f, rep, rem));
    CHECK(anim->getStateForTesting() == SpeedSkeletalAnimation::S_locomoting);
    // choice 1 = slow (|2 - 3| = 1 < max), then fast has delta 1, not strictly less: stop. second = one faster = fast.
    // blend = 1 / (1 + 1) = 0.5, blended distance = 0.5 * 2 + 0.5 * 4 = 3, cycles per second = 3 / 3 = 1 -> playback fps = 1 * 30 frames
    CHECK_NEAR(aSlow->lastPlaybackFpsSet, 30.0, 1e-4);
    CHECK_NEAR(aFast->lastPlaybackFpsSet, 30.0, 1e-4);
    CHECK(aSlow->alterCalls == 1 && aFast->alterCalls == 1 && aIdle->alterCalls == 1);
    CHECK(anim->getLocomotionPriority() == 3);                                    // focus animation = the locomotion blend: max(2, 3)
    CHECK(anim->getTransformPriority(0) == 3);
    // the evaluation animation blends idle -> locomotion over 0.25 s: after 0.1 s of 0.25 s: fraction 0.4
    anim->evaluateTransformComponents(0, q, v);
    // locomotion blend of slow and fast at 0.5 = (3, 0, 0); idle (0.5) * 0.6 + 3 * 0.4 = 1.5
    CHECK_NEAR(v.x, 1.5, 1e-4);
    CHECK(anim->getCycleScaledLocomotionDistance() == 3.0f);                     // blend of 2 and 4 at 0.5

    // velocity 1: below the slowest recorded speed: only the first choice (no slower neighbour), frequency = 1 * (1 / 2)
    velocity = Vector(0.0f, 0.0f, 1.0f);
    anim->alterSingleCycle(0.1f, rep, rem);
    CHECK_NEAR(aSlow->lastPlaybackFpsSet, 15.0, 1e-4);                            // 0.5 cycles per second * 30 frames
    // very fast: above the fastest: only the last choice, no faster neighbour
    velocity = Vector(0.0f, 0.0f, 8.0f);
    anim->alterSingleCycle(0.1f, rep, rem);
    CHECK_NEAR(aFast->lastPlaybackFpsSet, 60.0, 1e-4);                            // 2 cycles per second * 30
    // back to idle
    velocity = Vector::zero;
    anim->alterSingleCycle(0.1f, rep, rem);
    CHECK(anim->getStateForTesting() == SpeedSkeletalAnimation::S_idle);
    CHECK(anim->resolveSkeletalAnimation() == aIdle);
    base->release();

    Synth::IffBuilder bad;
    bad.beginForm("SPAT"); bad.beginForm("0005"); bad.endForm(); bad.endForm();
    CHECK_THROWS(loadTemplate(bad), "unknown or unsupported SpeedSkeletalAnimationTemplate version [0005]");

    // duplicate add is refused, removal releases
    SpeedSkeletalAnimationTemplate *standalone = new SpeedSkeletalAnimationTemplate();
    standalone->fetch();
    ScriptedTemplate *x = new ScriptedTemplate(Params(), "x");
    x->fetch();
    standalone->addSpeedChoiceAnimationTemplate(x);
    standalone->addSpeedChoiceAnimationTemplate(x);
    CHECK(standalone->getSpeedChoiceCount() == 1 && x->getReferenceCount() == 2);
    standalone->removeSpeedChoiceAnimationTemplate(x);
    CHECK(standalone->getSpeedChoiceCount() == 0 && x->getReferenceCount() == 1);
    x->release();
    standalone->release();
    t->release();
}

// ---------------------------------------------------------------------------------------------------------------- Direction
static void testDirection()
{
    typedef DirectionSkeletalAnimationTemplate D;
    const float deg = D::getPiOver180();
    CHECK_NEAR(deg, 3.14159265358979 / 180.0, 1e-8);
    CHECK(D::getThetaMagnitudeEntryCount() == 7);
    const int expectedDirections[7] = { 10, 2, 6, 4, 5, 1, 9 };
    const float expectedYaws[7] = { -180.0f, -90.0f, -45.0f, 0.0f, 45.0f, 90.0f, 180.0f };
    for (int i = 0; i < 7; ++i)
    {
        CHECK(D::getThetaMagnitudeEntryEncodedDirection(i) == expectedDirections[i]);
        CHECK_NEAR(D::getThetaMagnitudeEntryYaw(i), expectedYaws[i] * deg, 1e-6);
    }
    CHECK(D::encodeDirectionInInt(D::M_zero, D::M_positive) == 4 && D::encodeDirectionInInt(D::M_positive, D::M_positive) == 5 && D::encodeDirectionInInt(D::M_negative, D::M_negative) == 10);
    D::Magnitude mx, mz;
    D::decodeDirectionFromInt(6, mx, mz);
    CHECK(mx == D::M_negative && mz == D::M_positive);
    CHECK(D::findEncodedDirectionByName("forwardRight") == 5 && D::findEncodedDirectionByName("BACKWARD") == 8 && D::findEncodedDirectionByName("left") == 2);
    CHECK_THROWS(D::findEncodedDirectionByName("sideways"), "failed to find an encoded direction match");

    // a template with forward (4), forwardRight (5) and left (2)
    for (int i = 0; i < 3; ++i)
    {
        Params p; p.translation = Vector(static_cast<float>(i + 1), 0.0f, 0.0f); p.id = 50 + i;
        testParams()[50 + i] = p;
    }
    Synth::IffBuilder w;
    w.beginForm("DRAT"); w.beginForm("0000");
    w.beginChunk("INFO"); w.u8(3); w.endChunk();
    w.beginForm("DIR "); w.beginChunk("INFO"); w.u8(4); w.endChunk(); tmplTest(w, 50); w.endForm();
    w.beginForm("DIR "); w.beginChunk("INFO"); w.u8(5); w.endChunk(); tmplTest(w, 51); w.endForm();
    w.beginForm("DIR "); w.beginChunk("INFO"); w.u8(2); w.endChunk(); tmplTest(w, 52); w.endForm();
    w.endForm(); w.endForm();
    const SkeletalAnimationTemplate *t = loadTemplate(w);
    const D *dt = dynamic_cast<const D *>(t);
    CHECK(dt != nullptr);
    CHECK(dt->getSupportedLocomotionDirections() == 0xff);                       // the original ORs the bit of every slot, null or not
    int i1 = -9, i2 = -9; float blend = -1.0f;
    dt->getClosestAvailableEncodedDirections(0.0f, i1, i2, blend);              // exactly forward
    // closest = forward (yaw 0); closest yaw (0) <= target (0): look upwards: forwardRight at 45 degrees; blend = 0 / (0 + 45 deg) = 0
    CHECK(i1 == 4 && i2 == 5 && blend == 0.0f);
    dt->getClosestAvailableEncodedDirections(22.5f * deg, i1, i2, blend);
    CHECK(i1 == 4 && i2 == 5);                                                   // |22.5 - 0| == |22.5 - 45|: the first entry wins (strictly less)
    CHECK_NEAR(blend, 0.5, 1e-5);
    dt->getClosestAvailableEncodedDirections(-30.0f * deg, i1, i2, blend);
    // distances: forward 30, left (-90) 60: closest forward; closest yaw 0 > target -> lower side: -45 (forwardLeft, 6) absent, -90 (left, 2): blend = 30 / (30 + 60)
    CHECK(i1 == 4 && i2 == 2);
    CHECK_NEAR(blend, 1.0 / 3.0, 1e-5);
    dt->getClosestAvailableEncodedDirections(170.0f * deg, i1, i2, blend);       // beyond the last available entry: only one blend
    CHECK(i1 == 5 && i2 == 5 && blend == 0.0f);
    dt->getClosestAvailableEncodedDirections(400.0f * deg, i1, i2, blend);       // clamped to +180
    CHECK(i1 == 5);
    D *emptyTemplate = new D();
    emptyTemplate->fetch();
    emptyTemplate->getClosestAvailableEncodedDirections(1.0f, i1, i2, blend);
    CHECK(i1 == 0 && i2 == 0 && blend == 0.0f);

    // runtime: target direction (1, 0, 1) = 45 degrees -> forwardRight; the current angle moves at most 4 pi per second
    AnimationEnvironment env;
    NameListMap names(2);
    Vector &target = env.getVector(AnimationEnvironmentNames::targetDirection());
    SkeletalAnimation *anim = t->fetchSkeletalAnimation(env, names);
    DirectionSkeletalAnimation *da = dynamic_cast<DirectionSkeletalAnimation *>(anim);
    CHECK(da != nullptr && da->getFirstNonNullIndexForTesting() == 2 && da->getCurrentTheta() == 0.0f);
    CHECK(anim->getTransformCount() == 2);
    target = Vector(1.0f, 0.0f, 1.0f);
    SkeletalAnimation *rep = nullptr; float rem = 7.0f;
    CHECK(anim->alterSingleCycle(0.01f, rep, rem));
    // step limit 4 pi * 0.01 = 0.1257 rad: the angle only moves partway towards 45 degrees (0.7854 rad)
    CHECK_NEAR(da->getCurrentTheta(), 4.0 * 3.14159265358979 * 0.01, 1e-5);
    CHECK(rem == 0.0f);                                                          // the first animation's remaining time (scripted 0)
    for (int i = 0; i < 20; ++i) anim->alterSingleCycle(0.01f, rep, rem);
    CHECK_NEAR(da->getCurrentTheta(), 0.78539816, 1e-5);                         // reached the target
    Quaternion q; Vector v;
    anim->evaluateTransformComponents(0, q, v);
    // theta = 45 degrees: pure forwardRight (translation x = 2); blend factor 0
    CHECK_NEAR(v.x, 2.0, 1e-4);
    // behind the character: -174 degrees wraps (below -165 degrees it becomes positive) to 186 degrees
    target = Vector(-0.1f, 0.0f, -1.0f);
    for (int i = 0; i < 400; ++i) anim->alterSingleCycle(0.01f, rep, rem);
    CHECK(da->getCurrentTheta() > 3.0f);
    anim->release();
    t->release();

    // no templates: alter reports death with zero remaining time
    SkeletalAnimation *dead = emptyTemplate->fetchSkeletalAnimation(env, names);
    rem = 3.0f;
    CHECK(!dead->alterSingleCycle(0.1f, rep, rem) && rem == 0.0f);
    dead->release(); emptyTemplate->release();

    Synth::IffBuilder bad;
    bad.beginForm("DRAT"); bad.beginForm("0004"); bad.endForm(); bad.endForm();
    CHECK_THROWS(loadTemplate(bad), "unknown or unsupported DirectionSkeletalAnimationTemplate version [0004]");
    Synth::IffBuilder range;
    range.beginForm("DRAT"); range.beginForm("0000"); range.beginChunk("INFO"); range.u8(1); range.endChunk();
    range.beginForm("DIR "); range.beginChunk("INFO"); range.u8(16); range.endChunk(); range.endForm(); range.endForm(); range.endForm();
    CHECK_THROWS(loadTemplate(range), "out of range");
}

// ---------------------------------------------------------------------------------------------------------------- ActionGenerator
static int g_playedActions = 0;
static std::string g_lastActionName;
static void hookPlayAction(SkeletalAppearance2 *, const CrcLowerString &name) { ++g_playedActions; g_lastActionName = name.getString(); }
static bool hookAlways(SkeletalAppearance2 *) { return false; }
static int g_frame = 100;
static int hookFrame() { return g_frame; }

static void testActionGenerator()
{
    Params loop; loop.translation = Vector(9.0f, 0.0f, 0.0f); loop.transformPriority = 2; loop.remainingTime = 0.0f;
    testParams()[60] = loop;
    Synth::IffBuilder w;
    w.beginForm("AGAT"); w.beginForm("0000");
    w.beginChunk("INFO"); w.f32(2.0f); w.f32(6.0f); w.endChunk();
    w.beginChunk("ACTN"); w.i16(3); w.str("Wave"); w.f32(1.0f); w.str("Bow"); w.f32(3.0f); w.str("Sneeze"); w.f32(0.0f); w.endChunk();
    w.beginForm("LOOP"); tmplTest(w, 60); w.endForm();
    w.endForm(); w.endForm();
    Random::setSeed(1234);
    const SkeletalAnimationTemplate *t = loadTemplate(w);
    ActionGeneratorSkeletalAnimationTemplate *ag = const_cast<ActionGeneratorSkeletalAnimationTemplate *>(dynamic_cast<const ActionGeneratorSkeletalAnimationTemplate *>(t));
    CHECK(ag != nullptr && ag->getActionCount() == 3);
    CHECK(ag->getMinActionElapsedTime() == 2.0f && ag->getMaxActionElapsedTime() == 6.0f);
    CHECK(std::strcmp(ag->getActionName(0).getString(), "wave") == 0 && std::strcmp(ag->getActionName(2).getString(), "sneeze") == 0);   // lower cased
    // percentiles: weights 1, 3, 0 of total 4 -> multiplier 25: 25, 100, 100
    CHECK(ag->getActionData(0)->getMaxPercentileRoll() == 25.0f && ag->getActionData(1)->getMaxPercentileRoll() == 100.0f && ag->getActionData(2)->getMaxPercentileRoll() == 100.0f);
    CHECK(ag->getRelativeWeight(CrcLowerString("bow")) == 3.0f && ag->getRelativeWeight(CrcLowerString("missing")) == 0.0f);
    ag->setRelativeWeight(CrcLowerString("wave"), 3.0f);                          // 3, 3, 0 -> 50, 100, 100
    CHECK_NEAR(ag->getActionData(0)->getMaxPercentileRoll(), 50.0, 1e-4);
    CHECK_NEAR(ag->getActionData(1)->getMaxPercentileRoll(), 100.0, 1e-4);
    ag->addNewAction(CrcLowerString("wave"), 5.0f);                              // duplicate: ignored
    CHECK(ag->getActionCount() == 3);
    ag->addNewAction(CrcLowerString("jump"), 6.0f);                              // 3,3,0,6 -> 25,50,50,100
    CHECK(ag->getActionCount() == 4);
    CHECK_NEAR(ag->getActionData(3)->getMaxPercentileRoll(), 100.0, 1e-4);
    CHECK_NEAR(ag->getActionData(0)->getMaxPercentileRoll(), 25.0, 1e-4);
    ag->changeActionName(CrcLowerString("jump"), CrcLowerString(""));            // empty replacement ignored
    CHECK(std::strcmp(ag->getActionName(3).getString(), "jump") == 0);
    ag->changeActionName(CrcLowerString("jump"), CrcLowerString("hop"));
    CHECK(std::strcmp(ag->getActionName(3).getString(), "hop") == 0);
    ag->removeAction(CrcLowerString("hop"));
    CHECK(ag->getActionCount() == 3);
    CHECK_NEAR(ag->getActionData(1)->getMaxPercentileRoll(), 100.0, 1e-4);
    ag->setRelativeWeight(CrcLowerString("wave"), 1.0f);
    CHECK(ag->getActionData(0)->getMaxPercentileRoll() == 25.0f);

    // the random draws of a fixed seed reproduce: compare with a generator of the same seed
    {
        Random::setSeed(777);
        RandomGenerator ref(777);
        for (int i = 0; i < 50; ++i)
        {
            const double expected = static_cast<double>(ref.random());
            const float seconds = ag->getElapsedTimeUntilNextAction();
            const double manual = (6.0 - 2.0) * expected * static_cast<double>(4.656612873077393e-10f) + 2.0;
            CHECK(std::fabs(static_cast<double>(seconds) - manual) < 1e-6);
            CHECK(seconds >= 2.0f && seconds <= 6.0f);
        }
        // action selection: the draw rolls 100 * u in [0, 100): <= 25 -> wave (first entry), else bow
        Random::setSeed(5);
        RandomGenerator ref2(5);
        int waves = 0, bows = 0;
        for (int i = 0; i < 400; ++i)
        {
            const float roll = static_cast<float>(static_cast<double>(ref2.random()) * static_cast<double>(4.6566128730773926e-08f));
            const char *expectedName = !(25.0f < roll) ? "wave" : (!(100.0f < roll) ? "bow" : "");
            const char *got = ag->randomSelectActionName().getString();
            CHECK(std::strcmp(got, expectedName) == 0);
            if (std::strcmp(got, "wave") == 0) ++waves; else ++bows;
        }
        CHECK(waves > 40 && waves < 160 && bows > 240);                           // ~25 % / ~75 %
    }

    // runtime
    SkeletalAppearanceHooks hooks;
    hooks.playAction = hookPlayAction;
    hooks.getAlwaysPlayActionGeneratorAnimations = hookAlways;
    hooks.getGraphicsFrameNumber = hookFrame;
    SkeletalAppearanceHooks::install(hooks);
    AnimationEnvironment env;
    NameListMap names(1);
    Random::setSeed(99);
    SkeletalAnimation *anim = t->fetchSkeletalAnimation(env, names);
    ActionGeneratorSkeletalAnimation *aga = dynamic_cast<ActionGeneratorSkeletalAnimation *>(anim);
    CHECK(aga != nullptr && aga->getCountdownToNextAction() >= 2.0f && aga->getCountdownToNextAction() <= 6.0f);
    CHECK(anim->resolveSkeletalAnimation() == createdTemplates()[60]->lastCreated);
    CHECK(anim->getTransformCount() == 1 && anim->getTransformPriority(0) == 2);
    // without an appearance nothing is played, but the countdown restarts
    g_playedActions = 0;
    SkeletalAnimation *rep = nullptr; float rem = 0.0f;
    CHECK(anim->alterSingleCycle(7.0f, rep, rem));                               // countdown expires
    CHECK(g_playedActions == 0 && aga->getCountdownToNextAction() >= 2.0f && aga->getCountdownToNextAction() <= 6.0f);
    // with an appearance that was visible recently an action is played
    SkeletalAppearance2 *fake = reinterpret_cast<SkeletalAppearance2 *>(0x1000);
    env.setSkeletalAppearance(*fake);
    env.setMostRecentVisibleGraphicsFrameNumber(90);                              // frame 100 - 90 = 10 <= 30
    CHECK(anim->alterSingleCycle(7.0f, rep, rem));
    CHECK(g_playedActions == 1 && !g_lastActionName.empty());
    // not visible for a long time (100 - 10 = 90 > 30): skipped
    env.setMostRecentVisibleGraphicsFrameNumber(10);
    CHECK(anim->alterSingleCycle(7.0f, rep, rem));
    CHECK(g_playedActions == 1);
    // never rendered: skipped
    env.setMostRecentVisibleGraphicsFrameNumber(std::numeric_limits<int>::min());
    CHECK(anim->alterSingleCycle(7.0f, rep, rem));
    CHECK(g_playedActions == 1);
    SkeletalAppearanceHooks::remove();
    anim->release();

    // setLoopingSkeletalAnimationTemplate / fetch counts
    ScriptedTemplate *loopT = createdTemplates()[60];
    const int before = loopT->getReferenceCount();
    ag->setLoopingSkeletalAnimationTemplate(loopT);                              // same template: fetch then release
    CHECK(loopT->getReferenceCount() == before);
    t->release();

    Synth::IffBuilder bad;
    bad.beginForm("AGAT"); bad.beginForm("0001"); bad.endForm(); bad.endForm();
    CHECK_THROWS(loadTemplate(bad), "ActionGeneratorSkeletalAnimationTemplate version [0001] unsupported");
    // no looping animation: the generator evaluates to identity
    Synth::IffBuilder noLoop;
    noLoop.beginForm("AGAT"); noLoop.beginForm("0000"); noLoop.beginChunk("INFO"); noLoop.f32(1.0f); noLoop.f32(2.0f); noLoop.endChunk(); noLoop.endForm(); noLoop.endForm();
    const SkeletalAnimationTemplate *t2 = loadTemplate(noLoop);
    SkeletalAnimation *a2 = t2->fetchSkeletalAnimation(env, names);
    Quaternion q; Vector v;
    a2->evaluateTransformComponents(0, q, v);
    CHECK(vecNear(v, Vector::zero, 0.0) && a2->getTransformCount() == 0 && a2->getTransformPriority(0) == 0 && a2->getRecordedFramesPerSecond() == 0.0f);
    CHECK(a2->alterSingleCycle(0.1f, rep, rem) && rem == 0.0f && a2->resolveSkeletalAnimation() == nullptr);
    a2->release(); t2->release();
}

// ---------------------------------------------------------------------------------------------------------------- TransformMask / priority map / Proxy / MaskedPriority
static void testMasksAndProxy()
{
    // animation/priority_map.iff-like file
    {
        Synth::IffBuilder w;
        w.beginForm("APRM"); w.beginForm("0000"); w.beginChunk("INFO");
        w.str("Base"); w.i16(2); w.str("Combat"); w.i16(5); w.str("Base"); w.i16(9); w.str("Emote"); w.i16(-3);
        w.endChunk(); w.endForm(); w.endForm();
        g_files["animation/test_priority_map.iff"] = w.bytes();
    }
    AnimationPriorityMap::remove();
    AnimationPriorityMap::install("animation/test_priority_map.iff");
    CHECK(AnimationPriorityMap::getPriorityGroupCount() == 3);                     // the duplicate "base" is ignored
    CHECK(AnimationPriorityMap::getPriorityValue(CrcLowerString("base")) == 2);    // first wins
    CHECK(AnimationPriorityMap::getPriorityValue(CrcLowerString("combat")) == 5);
    CHECK(AnimationPriorityMap::getPriorityValue(CrcLowerString("emote")) == -3);
    CHECK(AnimationPriorityMap::getPriorityValue(CrcLowerString("unknown")) == 0);
    int sum = 0;
    for (int i = 0; i < 3; ++i) sum += AnimationPriorityMap::getPriorityGroupPriority(i);
    CHECK(sum == 4);
    CHECK(AnimationPriorityMap::getPriorityValue(AnimationPriorityMap::getPriorityGroupName(0)) == AnimationPriorityMap::getPriorityGroupPriority(0));

    // transform mask file: "arm_l" and "hand_l" are in the in-group
    {
        Synth::IffBuilder w;
        w.beginForm("XFMS"); w.beginForm("0000"); w.beginChunk("INGR"); w.i16(3); w.str("Arm_L"); w.str("hand_l"); w.str("arm_l"); w.endChunk(); w.endForm(); w.endForm();
        g_files["appearance/mask/left_arm.iff"] = w.bytes();
    }
    const TransformMask *mask = TransformMaskList::fetch(CrcLowerString("appearance/mask/left_arm.iff"));
    CHECK(mask->getReferenceCount() == 1 && mask->getInGroupTransformCount() == 2);
    CHECK(mask->isTransformWithinInGroup(CrcLowerString("arm_l")) && mask->isTransformWithinInGroup(CrcLowerString("hand_l")) && !mask->isTransformWithinInGroup(CrcLowerString("leg_l")));
    const TransformMask *same = TransformMaskList::fetch(CrcLowerString("appearance/mask/left_arm.iff"));
    CHECK(same == mask && mask->getReferenceCount() == 2 && TransformMaskList::getNamedMaskCount() == 1);
    const TransformMask *missing = TransformMaskList::fetch(CrcLowerString("appearance/mask/none.iff"));
    CHECK(missing->getInGroupTransformCount() == 0 && missing->getName().getString()[0] == '\0' && missing->getReferenceCount() >= 2);   // the shared default
    NameListMap map3;
    map3.add("leg_l"); map3.add("arm_l"); map3.add("hand_l"); map3.add("head");
    std::vector<int> priorities(9, 77);
    mask->fillTransformPriorityVector(map3, 6, -1, priorities);
    CHECK(priorities.size() == 4 && priorities[0] == -1 && priorities[1] == 6 && priorities[2] == 6 && priorities[3] == -1);
    missing->release();
    same->release();

    // proxy over a TEST template stored in a file, with a masked priority
    Params base; base.transformCount = 4; base.transformPriority = 1; base.locomotionPriority = 1; base.translation = Vector(5.0f, 0.0f, 0.0f);
    testParams()[70] = base;
    {
        Synth::IffBuilder w;
        tmplTest(w, 70);
        g_files["appearance/animation/target_a.iff"] = w.bytes();
    }
    {
        Synth::IffBuilder w;
        w.beginForm("PXAT"); w.beginForm("0000");
        w.beginChunk("INFO"); w.str("appearance/animation/target_a.iff"); w.endChunk();
        w.beginChunk("PPTR"); w.str("Combat"); w.str("appearance/mask/left_arm.iff"); w.str("base"); w.str("emote"); w.endChunk();
        w.endForm(); w.endForm();
        const SkeletalAnimationTemplate *t = loadTemplate(w);
        const ProxySkeletalAnimationTemplate *pt = dynamic_cast<const ProxySkeletalAnimationTemplate *>(t);
        CHECK(pt != nullptr && pt->hasMaskedPriority() && !pt->hasUniformPriority() && !pt->hasNoAssignedPriority());
        CHECK(std::strcmp(pt->getTargetAnimationTemplateName().getString(), "appearance/animation/target_a.iff") == 0);
        CrcLowerString m, i, o, l;
        pt->getMaskedPriority(m, i, o, l);
        CHECK(std::strcmp(m.getString(), "appearance/mask/left_arm.iff") == 0 && std::strcmp(i.getString(), "base") == 0 && std::strcmp(o.getString(), "emote") == 0 && std::strcmp(l.getString(), "combat") == 0);
        AnimationEnvironment env;
        SkeletalAnimation *anim = t->fetchSkeletalAnimation(env, map3);
        CHECK(anim != nullptr && anim->getReferenceCount() == 1);
        // transform priorities: in group (arm_l, hand_l) = priority("base") = 2, out of group = priority("emote") = -3; locomotion = priority("combat") = 5
        CHECK(anim->getTransformPriority(0) == -3 && anim->getTransformPriority(1) == 2 && anim->getTransformPriority(2) == 2 && anim->getTransformPriority(3) == -3);
        CHECK(anim->getLocomotionPriority() == 5);
        Quaternion q; Vector v;
        anim->evaluateTransformComponents(1, q, v);
        CHECK(vecNear(v, base.translation, 0.0));
        CHECK(anim->getTransformCount() == 4);
        SkeletalAnimation *inner = anim->resolveSkeletalAnimation();
        CHECK(inner != nullptr && inner != anim && inner->getLocomotionPriority() == 1);   // the wrapped animation keeps its own values
        anim->release();
        t->release();
    }
    // uniform priority and "no priority"
    {
        Synth::IffBuilder w;
        w.beginForm("PXAT"); w.beginForm("0000");
        w.beginChunk("INFO"); w.str("appearance/animation/target_a.iff"); w.endChunk();
        w.beginChunk("PUNF"); w.str("combat"); w.str("emote"); w.endChunk();
        w.endForm(); w.endForm();
        const SkeletalAnimationTemplate *t = loadTemplate(w);
        const ProxySkeletalAnimationTemplate *pt = dynamic_cast<const ProxySkeletalAnimationTemplate *>(t);
        CHECK(pt->hasUniformPriority());
        AnimationEnvironment env;
        SkeletalAnimation *anim = t->fetchSkeletalAnimation(env, map3);
        CHECK(anim->getTransformPriority(3) == -3 && anim->getLocomotionPriority() == 5);        // transform "emote" -3, locomotion "combat" 5
        anim->release();
        t->release();
        Synth::IffBuilder n;
        n.beginForm("PXAT"); n.beginForm("0000"); n.beginChunk("INFO"); n.str("appearance/animation/target_a.iff"); n.endChunk(); n.endForm(); n.endForm();
        const SkeletalAnimationTemplate *t2 = loadTemplate(n);
        const ProxySkeletalAnimationTemplate *p2 = dynamic_cast<const ProxySkeletalAnimationTemplate *>(t2);
        CHECK(p2->hasNoAssignedPriority());
        SkeletalAnimation *a2 = t2->fetchSkeletalAnimation(env, map3);
        CHECK(a2 != nullptr && a2->getTransformPriority(0) == 1);
        a2->release();
        p2->garbageCollect();
        t2->release();
        // missing target file: no animation
        Synth::IffBuilder m;
        m.beginForm("PXAT"); m.beginForm("0000"); m.beginChunk("INFO"); m.str("appearance/animation/does_not_exist.iff"); m.endChunk(); m.endForm(); m.endForm();
        const SkeletalAnimationTemplate *t3 = loadTemplate(m);
        CHECK(t3->fetchSkeletalAnimation(env, map3) == nullptr);
        t3->release();
        // authoring setters
        ProxySkeletalAnimationTemplate *px = new ProxySkeletalAnimationTemplate();
        px->fetch();
        px->setTargetAnimationTemplateName(CrcLowerString("appearance/animation/target_a.iff"));
        px->setUniformPriority(CrcLowerString("combat"), CrcLowerString("base"));
        CHECK(px->hasUniformPriority());
        px->setMaskedPriority(CrcLowerString("appearance/mask/left_arm.iff"), CrcLowerString("base"), CrcLowerString("emote"), CrcLowerString("combat"));
        CHECK(px->hasMaskedPriority());
        px->setHasNoAssignedPriority();
        CHECK(px->hasNoAssignedPriority());
        px->release();
    }
    // unsupported factory type: no factory (the strict form exit of this implementation then reports the unread chunk)
    {
        Synth::IffBuilder w;
        w.beginForm("PXAT"); w.beginForm("0000");
        w.beginChunk("INFO"); w.str("appearance/animation/target_a.iff"); w.endChunk();
        w.beginChunk("ZZZZ"); w.u8(0); w.endChunk();
        w.endForm(); w.endForm();
        Iff iff(w.bytes());
        CHECK_THROWS(SkeletalAnimationTemplateList::fetch(iff), "unconsumed");
    }
    {
        Synth::IffBuilder b;
        b.beginForm("PXAT"); b.beginForm("0009"); b.endForm(); b.endForm();
        CHECK_THROWS(loadTemplate(b), "unsupported ProxySkeletalAnimationTemplate format [0009]");
    }
    mask->release();

    // SinglePriority directly
    ScriptedAnimation *inner = makeAnim(base);
    SinglePrioritySkeletalAnimation *single = new SinglePrioritySkeletalAnimation(*inner, 11, 22);
    single->fetch();
    CHECK(inner->getReferenceCount() == 2 && single->getTransformPriority(123) == 11 && single->getLocomotionPriority() == 22 && single->resolveSkeletalAnimation() == inner);
    CHECK(single->getTransformCount() == 4 && single->getFrameCount() == 30);
    single->release(); inner->release();
}

// ---------------------------------------------------------------------------------------------------------------- main
int main()
{
    PerThreadData::install();
    Random::install(1);
    SkelIff::setFileReader(mapReader);
    SetupClientSkeletalAnimation::Data data;
    SetupClientSkeletalAnimation::install(data);
    CHECK(SkeletalAnimationTemplateList::registerCreateFunction(TAG_STR("TEST"), createTestTemplate));
    CHECK(SkeletalAnimationTemplateList::hasCreateFunction(TAG(Y, W, A, T)) && SkeletalAnimationTemplateList::hasCreateFunction(TAG(P, X, A, T)));

    testEnvironment();
    testSkeletalAnimationBase();
    testTimedBlend();
    testControlledBlend();
    testBlendData();
    testPriorityBlend();
    testYaw();
    testTimeScale();
    testStringSelector();
    testSpeed();
    testDirection();
    testActionGenerator();
    testMasksAndProxy();

    SkeletalAnimationTemplateList::deregisterCreateFunction(TAG_STR("TEST"));
    SetupClientSkeletalAnimation::remove();
    PerThreadData::remove();
    std::printf("%s: %d checks, %d failures\n", g_failures ? "FAILED" : "PASSED", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
