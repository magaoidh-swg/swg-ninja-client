// controller_unit_test -- behavioural tests of the animation controller layer.
//
// The expectations are the behaviour of the original controllers.  The controllers run on CycleAnimation test doubles
// (ControllerTestSupport.h) and on SYNTHETIC .ash / .lat / mapper files.
#include "AlignmentTransformModifier.h"
#include "AnimationControllerHooks.h"
#include "AnimationEnvironment.h"
#include "AnimationHeldItemMapper.h"
#include "AnimationMessageAction.h"
#include "AnimationMessageActionTemplate.h"
#include "AnimationNotification.h"
#include "AnimationPostureMapper.h"
#include "AnimationState.h"
#include "AnimationStateHierarchyTemplate.h"
#include "AnimationStateNameIdManager.h"
#include "AnimationStatePath.h"
#include "CallbackAnimationNotification.h"
#include "CompressedQuaternion.h"
#include "ConfigClientSkeletalAnimation.h"
#include "ConfigFile.h"
#include "ControllerTestSupport.h"
#include "DebugFlags.h"
#include "EditableMovementAnimationAction.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "LogicalAnimationTableTemplate.h"
#include "LogicalAnimationTableTemplateList.h"
#include "LookAtTransformModifier.h"
#include "Object.h"
#include "PerThreadData.h"
#include "PlaybackScript.h"
#include "PlaybackScriptTemplate.h"
#include "SetupAnimationControllers.h"
#include "SetupClientSkeletalAnimation.h"
#include "SetupStateGraph.h"
#include "ShowAttachedObjectAction.h"
#include "ShowAttachedObjectActionTemplate.h"
#include "SkeletalAnimationDebugging.h"
#include "SkeletonTemplate.h"
#include "StateGraphSynth.h"
#include "StateHierarchyAnimationController.h"
#include "TargetPitchTransformModifier.h"
#include "TrackAnimationController.h"
#include "Transform.h"
#include "TransformAnimationController.h"
#include "TransformAnimationResolver.h"
#include "ZeroTranslationTransformModifier.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

using namespace ControllerTest;

static int g_failures = 0;
static int g_checks = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_failures; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_NEAR(a, b) do { ++g_checks; const double aa = (a), bb = (b); if (!(std::fabs(aa - bb) <= 1e-5)) { ++g_failures; std::printf("FAIL %s:%d  %s (%g) != %s (%g)\n", __FILE__, __LINE__, #a, aa, #b, bb); } } while (0)
#define CHECK_THROWS_FATAL(expr, text) do { ++g_checks; bool threw = false; std::string what; try { expr; } catch (const FatalException &e) { threw = true; what = e.what(); } \
    if (!threw || what.find(text) == std::string::npos) { ++g_failures; std::printf("FAIL %s:%d  expected Fatal containing \"%s\" from %s (got \"%s\")\n", __FILE__, __LINE__, text, #expr, what.c_str()); } } while (0)

static bool quatEq(const Quaternion &a, const Quaternion &b) { return a.w == b.w && a.x == b.x && a.y == b.y && a.z == b.z; }
static bool vecEq(const Vector &a, const Vector &b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

// ---------------------------------------------------------------------------------------------------------------------------------- shared rigs
static CycleAnimation *makeAnim(const Params &p)
{
    CycleAnimation *const a = new CycleAnimation(p);
    a->fetch();
    return a;
}

static Params baseParams()
{
    Params p;
    p.cycleLength = 1.0f;
    p.rotation = Quaternion(0.5f, 0.5f, 0.5f, 0.5f);
    p.translation = Vector(1.0f, 2.0f, 3.0f);
    p.locoRotation = Quaternion::identity;
    p.locoTranslation = Vector(0.5f, 0.0f, 0.0f);
    return p;
}

struct Rig
{
    AnimationEnvironment env;
    NamesMap map;
    TrackAnimationController controller;
    AnimationTrackId loop, add, action, addCombiner, actionCombiner, logicalRoot, logicalPrimary;
    explicit Rig(int transforms = 4, int channel = 0) : map(transforms), controller(env, &map, channel)
    {
        loop = TrackAnimationController::getLoopTrackId();
        add = TrackAnimationController::getAddTrackId();
        action = TrackAnimationController::getActionTrackId();
        addCombiner = TrackAnimationController::getAddCombinerTrackId();
        actionCombiner = TrackAnimationController::getActionCombinerTrackId();
        logicalRoot = TrackAnimationController::getLogicalRootTrackId();
        logicalPrimary = TrackAnimationController::getLogicalPrimaryTrackId();
    }
    const void *trackOf(const AnimationTrackId &id) const { return controller.getTrackConstPtr(id); }
};

typedef TrackAnimationController TAC;

// ---------------------------------------------------------------------------------------------------------------------------------- configuration
static void testConfig()
{
    // defaults (SetupAnimationControllers::install ran with a null config)
    CHECK(ConfigClientSkeletalAnimation::getControllerMaxChannelCount() == 0xf);
    CHECK(ConfigClientSkeletalAnimation::getAllowSameTrackTrumping());
    CHECK(ConfigClientSkeletalAnimation::getFreeShaderPrimitiveFrameCount() == 0x1c2);
    CHECK(ConfigClientSkeletalAnimation::getLookAtYawClampDegrees() == 70.0f && ConfigClientSkeletalAnimation::getTargetPitchClampDegrees() == 45.0f);
    CHECK(ConfigClientSkeletalAnimation::getMaxHeadTurnSpeed() == 600.0f);
    CHECK(ConfigClientSkeletalAnimation::getLodManagerFirstLodCount() == 2.5f && ConfigClientSkeletalAnimation::getLodManagerEveryOtherFrameSkinningCharacterCount() == 10);

    ConfigFile cfg;
    cfg.loadString("[ClientSkeletalAnimation]\nfreeShaderPrimitiveFrameCount=77\nnoRenderScreenFraction=0.5\nmaxHeadTurnSpeed=10\nmaxHeadTurnSpeed=20\nallowSameTrackTrumping=false\n"
                   "controllerMaxChannelCount=3\nanimationMaxValidReferenceCount=9\nskipActionGenerationFrameCount=5\nlogStateTraversal=1\n",
                   ".");
    ConfigClientSkeletalAnimation::remove();
    ConfigClientSkeletalAnimation::install(&cfg, 700);
    CHECK(ConfigClientSkeletalAnimation::getFreeShaderPrimitiveFrameCount() == 77);
    CHECK(ConfigClientSkeletalAnimation::getNoRenderScreenFraction() == 0.5f);
    CHECK(ConfigClientSkeletalAnimation::getMaxHeadTurnSpeed() == 20.0f);       // the last value of a repeated key wins
    CHECK(!ConfigClientSkeletalAnimation::getAllowSameTrackTrumping());
    CHECK(ConfigClientSkeletalAnimation::getControllerMaxChannelCount() == 3);
    CHECK(ConfigClientSkeletalAnimation::getAnimationMaxValidReferenceCount() == 9);
    CHECK(SkeletalAnimation::getMaxValidReferenceCount() == 15);              // SkeletalAnimation::install takes the value separately
    CHECK(ConfigClientSkeletalAnimation::getLogStateTraversal());
    // the free shader primitive default follows the memory class (> 300 -> 900, > 600 -> 9000)
    ConfigFile empty;
    ConfigClientSkeletalAnimation::remove();
    ConfigClientSkeletalAnimation::install(&empty, 200);
    CHECK(ConfigClientSkeletalAnimation::getFreeShaderPrimitiveFrameCount() == 0x1c2);
    ConfigClientSkeletalAnimation::remove();
    ConfigClientSkeletalAnimation::install(&empty, 400);
    CHECK(ConfigClientSkeletalAnimation::getFreeShaderPrimitiveFrameCount() == 900);
    ConfigClientSkeletalAnimation::remove();
    ConfigClientSkeletalAnimation::install(&empty, 700);
    CHECK(ConfigClientSkeletalAnimation::getFreeShaderPrimitiveFrameCount() == 9000);
    ConfigClientSkeletalAnimation::remove();
    ConfigClientSkeletalAnimation::install(nullptr, 0);
}

// ---------------------------------------------------------------------------------------------------------------------------------- track registry
static void testTrackRegistry()
{
    // the registration order defines the ids
    CHECK(TAC::getLogicalTrackTemplateCount() == 2 && TAC::getPhysicalTrackTemplateCount() == 5 && TAC::getTrackTemplateCount() == 7);
    struct { const char *name; int id; } expected[] = { {"logical_root", 0}, {"logical_primary", 1}, {"loop", 2}, {"add", 3}, {"action", 4}, {"action_combiner", 5}, {"add_combiner", 6} };
    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); ++i)
    {
        AnimationTrackId id;
        CHECK(TAC::getTrackIdByName(CrcLowerString(expected[i].name), id) && id.getTrackIdValue() == expected[i].id);
    }
    AnimationTrackId missing(AnimationTrackId::cms_invalid);
    CHECK(!TAC::getTrackIdByName(CrcLowerString("nothing"), missing) && missing == AnimationTrackId::cms_invalid);
    CHECK(TAC::getLoopTrackId().getTrackIdValue() == 2 && TAC::getAddCombinerTrackId().getTrackIdValue() == 6);
    // the track templates: logical tracks resolve through a resolver, physical ones have an index
    CHECK(TAC::getTrackTemplate(0).hasTrackIndexResolver() && TAC::getTrackTemplate(0).getTrackIndexResolverIndex() == 0);
    CHECK(TAC::getTrackTemplate(1).hasTrackIndexResolver() && TAC::getTrackTemplate(1).getTrackIndexResolverIndex() == 1);
    CHECK(!TAC::getTrackTemplate(2).hasTrackIndexResolver() && TAC::getTrackTemplate(2).getPhysicalTrackIndex() == 0);
    CHECK(!TAC::getTrackTemplate(6).hasTrackIndexResolver() && TAC::getTrackTemplate(6).getPhysicalTrackIndex() == 4);
    CHECK(std::strcmp(TAC::getTrackTemplate(5).getTrackName().getString(), "action_combiner") == 0);
}

// ---------------------------------------------------------------------------------------------------------------------------------- base controller
static int g_callbackCount = 0;
static std::vector<std::string> g_callbackLog;
static void messageCallback(void *context, const CrcLowerString &name, const TransformAnimationController *controller)
{
    ++g_callbackCount;
    g_callbackLog.push_back(std::string(static_cast<const char *>(context)) + ":" + name.getString());
    CHECK(controller != nullptr);
}

static void testBaseController()
{
    Rig rig;
    TAC &c = rig.controller;
    CHECK(c.asTrackAnimationController() == &c && c.asStateHierarchyAnimationController() == nullptr);
    CHECK(c.createBookmark() == nullptr);
    c.applyBookmark(nullptr);
    CHECK(c.getChannel() == 0 && c.isObjectLevelDebuggingEnabled());           // no focus object -> every object

    // listener ids start at 1 and only grow, the list is sorted by id (removal is a lower_bound)
    static const char *const a = "a", *const b = "b", *const d = "d";
    const int id1 = c.addAnimationMessageListener(messageCallback, const_cast<char *>(a));
    const int id2 = c.addAnimationMessageListener(messageCallback, const_cast<char *>(b));
    const int id3 = c.addAnimationMessageListener(messageCallback, const_cast<char *>(d));
    CHECK(id1 == 1 && id2 == 2 && id3 == 3);
    c.removeAnimationMessageListener(2);
    c.removeAnimationMessageListener(2);          // already removed: nothing happens
    c.removeAnimationMessageListener(99);
    const int id4 = c.addAnimationMessageListener(messageCallback, const_cast<char *>(b));
    CHECK(id4 == 4);

    // TransformBookmark
    TransformAnimationController::TransformBookmark bookmark(2);
    CHECK(bookmark.getTransformCount() == 0);
    bookmark.addTransform(CrcLowerString("Hip"), Quaternion(0.5f, 0.5f, 0.5f, 0.5f), Vector(1, 2, 3));
    bookmark.addTransform(CrcLowerString("knee"), Quaternion::identity, Vector(4, 5, 6));
    CHECK(bookmark.getTransformCount() == 2 && std::strcmp(bookmark.getTransformName(0).getString(), "hip") == 0);
    CHECK(vecEq(bookmark.getTranslation(1), Vector(4, 5, 6)) && quatEq(bookmark.getRotation(0), Quaternion(0.5f, 0.5f, 0.5f, 0.5f)));

    // the object level debugging switch (SkeletalAnimationDebugging): with a focus object the controller is only enabled for its owner
    Object focus;
    SkeletalAnimationDebugging::setFocusObject(&focus);
    CHECK(SkeletalAnimationDebugging::getFocusObject() == &focus);
    CHECK(!c.isObjectLevelDebuggingEnabled());                                  // no skeletal appearance in the environment
    SkeletalAnimationDebugging::setFocusObject(nullptr);
    CHECK(c.isObjectLevelDebuggingEnabled());
}

// ---------------------------------------------------------------------------------------------------------------------------------- tracks
static void testLoopTrack()
{
    Rig rig;
    TAC &c = rig.controller;
    // a fresh controller: every track idle, nothing to evaluate -> the identity / zero defaults of the most recent arrays
    CHECK(c.isTrackIdle(rig.loop) && c.isTrackIdle(rig.add) && c.isTrackIdle(rig.action));
    CHECK(c.getMostRecentlyCompletedAnimationId(rig.loop) == -2);                    // currentAnimationId (-1) - 1
    // logical_primary points at loop, logical_root at logical_primary
    CHECK(rig.trackOf(rig.logicalPrimary) == rig.trackOf(rig.loop) && rig.trackOf(rig.logicalRoot) == rig.trackOf(rig.loop));
    Quaternion q; Vector t;
    c.evaluateTransformComponents(1, q, t);
    CHECK(quatEq(q, Quaternion::identity) && vecEq(t, Vector(0, 0, 0)));

    CycleAnimation *A = makeAnim(baseParams());
    const int id = c.playAnimation(rig.loop, A, TAC::PM_immediate, true, TAC::BM_noBlend, 0.0f, nullptr);
    CHECK(id == 0);
    CHECK(!c.isTrackIdle(rig.loop));
    int playing = -1;
    CHECK(c.getCurrentlyPlayingAnimationId(rig.loop, playing) && playing == 0);
    CHECK(A->getReferenceCount() == 2);
    CHECK(c.getTrackLocomotionPriority(rig.loop) == 0 && c.getTrackLocomotionPriority(rig.add) == std::numeric_limits<int>::min());
    CHECK(c.doesTrackHaveLocomotionPriority(rig.loop));

    c.alter(0.25f);                                                                   // Track::alter
    CHECK(A->alterCalls == 1 && A->lastDeltaTime == 0.25f && A->startNewCycleCalls == 0);
    c.evaluateTransformComponents(2, q, t);                                           // the animation
    CHECK(quatEq(q, Quaternion(0.5f, 0.52f, 0.5f, 0.5f)) && vecEq(t, Vector(3.0f, 2.0f, 3.125f)));
    Quaternion lq; Vector lt;
    c.getObjectLocomotion(lq, lt);                                                    // this frame's scaled locomotion
    CHECK(quatEq(lq, Quaternion::identity) && vecEq(lt, Vector(0.5f, 0.0f, 0.25f)));

    // a cycle ends inside the step: the remaining time restarts the cycle (loop, empty queue) and the locomotion adds up
    c.alter(1.0f);
    CHECK(A->alterCalls == 3 && A->startNewCycleCalls == 1 && A->completedCycles == 1);
    c.getObjectLocomotion(lq, lt);
    CHECK(vecEq(lt, Vector(1.0f, 0.0f, 1.25f)));

    // playing the same animation again does nothing and returns the current id
    CHECK(c.playAnimation(rig.loop, A, TAC::PM_queue, true, TAC::BM_noBlend, 0.0f, nullptr) == 0 && A->getReferenceCount() == 2);

    c.stopAnimation(rig.loop);
    CHECK(c.isTrackIdle(rig.loop) && A->getReferenceCount() == 1);
    CHECK(!c.getCurrentlyPlayingAnimationId(rig.loop, playing) && playing == 0);
    CHECK(c.getMostRecentlyCompletedAnimationId(rig.loop) == -1);                    // the id stays 0: 0 - 1
    // the track keeps its last transforms
    c.evaluateTransformComponents(2, q, t);
    CHECK(quatEq(q, Quaternion(0.5f, 0.52f, 0.5f, 0.5f)));
    A->release();
}

static void testQueueAndIds()
{
    Rig rig;
    TAC &c = rig.controller;
    Params pa = baseParams(); pa.cycleLength = 0.5f; pa.id = 1;
    Params pb = baseParams(); pb.cycleLength = 0.5f; pb.id = 2; pb.rotation = Quaternion(1, 0, 0, 0);
    Params pc = baseParams(); pc.cycleLength = 0.5f; pc.id = 3; pc.rotation = Quaternion(0, 1, 0, 0);
    CycleAnimation *A = makeAnim(pa), *B = makeAnim(pb), *C = makeAnim(pc);
    CHECK(c.playAnimation(rig.loop, A, TAC::PM_queue, false, TAC::BM_noBlend, 0.0f, nullptr) == 0);      // empty track + empty queue: plays now
    CHECK(c.playAnimation(rig.loop, B, TAC::PM_queue, false, TAC::BM_noBlend, 0.0f, nullptr) == 1);      // queued
    CHECK(c.playAnimation(rig.loop, C, TAC::PM_queue, false, TAC::BM_noBlend, 0.0f, nullptr) == 2);
    CHECK(B->getReferenceCount() == 2 && C->getReferenceCount() == 2);
    c.alter(0.6f);          // A: 0.5 consumed, 0.1 remains, the queue is not empty -> next entry
    CHECK(A->alterCalls == 1 && A->getReferenceCount() == 1);
    CHECK(B->alterCalls == 1 && B->lastDeltaTime > 0.0999f && B->lastDeltaTime < 0.1001f);
    int playing = -1;
    CHECK(c.getCurrentlyPlayingAnimationId(rig.loop, playing) && playing == 1);
    CHECK(c.getMostRecentlyCompletedAnimationId(rig.loop) == 0);
    c.alter(1.0f);          // B ends after 0.4, C gets the remaining 0.6 and ends after 0.5 with 0.1 left; the queue is empty -> idle
    CHECK(c.isTrackIdle(rig.loop));                                                    // post enter idle hook
    CHECK(!c.getCurrentlyPlayingAnimationId(rig.loop, playing));
    CHECK(playing == 3);                                                               // transitionToNextQueueEntry sets the id to the next id
    CHECK(c.getMostRecentlyCompletedAnimationId(rig.loop) == 2);
    CHECK(B->getReferenceCount() == 1 && C->getReferenceCount() == 1);

    // PM_immediate replaces the current animation and ejects the queue entries
    CycleAnimation *D = makeAnim(pa), *E = makeAnim(pb), *F = makeAnim(pc);
    CHECK(c.playAnimation(rig.loop, D, TAC::PM_queue, true, TAC::BM_noBlend, 0.0f, nullptr) == 3);
    CHECK(c.playAnimation(rig.loop, E, TAC::PM_queue, true, TAC::BM_noBlend, 0.0f, nullptr) == 4);
    CHECK(E->getReferenceCount() == 2);
    CHECK(c.playAnimation(rig.loop, F, TAC::PM_immediate, true, TAC::BM_noBlend, 0.0f, nullptr) == 5);
    CHECK(D->getReferenceCount() == 1 && E->getReferenceCount() == 1 && F->getReferenceCount() == 2);
    CHECK(c.getCurrentlyPlayingAnimationId(rig.loop, playing) && playing == 5);
    for (CycleAnimation *a : { A, B, C, D, E, F })
        a->release();
}

static void testBlendedPlay()
{
    // BM_linearBlend with a running animation wraps both in a TimedBlendSkeletalAnimation
    Rig rig;
    TAC &c = rig.controller;
    Params p1 = baseParams(); p1.cycleLength = 10.0f;
    Params p2 = baseParams(); p2.cycleLength = 10.0f; p2.rotation = Quaternion(1, 0, 0, 0); p2.translation = Vector(10, 10, 10);
    CycleAnimation *A = makeAnim(p1), *B = makeAnim(p2);
    c.playAnimation(rig.loop, A, TAC::PM_immediate, true, TAC::BM_noBlend, 0.0f, nullptr);
    c.alter(0.1f);
    CHECK(c.playAnimation(rig.loop, B, TAC::PM_immediate, true, TAC::BM_linearBlend, 0.5f, nullptr) == 1);
    CHECK(A->getReferenceCount() == 2 && B->getReferenceCount() == 2);          // test + the blend (A: the track's reference to the old current animation is released)
    c.alter(0.25f);
    CHECK(A->alterCalls == 2 && B->alterCalls == 1);
    Quaternion q; Vector t;
    c.evaluateTransformComponents(0, q, t);
    // half way (0.25 / 0.5): the translation is the average of 1 + 0.5 * position and 10
    CHECK_NEAR(t.x, 0.5 * 1.0 + 0.5 * 10.0);
    c.alter(1.0f);                                                              // the blend ends, B plays alone
    c.evaluateTransformComponents(0, q, t);
    CHECK_NEAR(t.x, 10.0);
    A->release();
    B->release();
}

// ---------------------------------------------------------------------------------------------------------------------------------- notifications and messages
static void testNotifications()
{
    Rig rig(4, 2);
    TAC &c = rig.controller;
    CHECK(c.getChannel() == 2);
    Params pa = baseParams(); pa.cycleLength = 0.5f;
    Params pb = baseParams(); pb.cycleLength = 0.5f;
    CycleAnimation *A = makeAnim(pa), *B = makeAnim(pb);

    CallbackAnimationNotification &nA = *new CallbackAnimationNotification, &nB = *new CallbackAnimationNotification;
    nA.fetch(); nB.fetch();
    nA.setChannelCountForTesting(3);
    nB.setChannelCountForTesting(3);
    CHECK(nA.getChannelCount() == 3 && nA.getState(2) == AnimationNotification::NS_noAnimationAttached);
    CHECK(c.playAnimation(rig.loop, A, TAC::PM_immediate, false, TAC::BM_noBlend, 0.0f, &nA) == 0);                 // playNow -> NS_playInProgress
    CHECK(nA.getState(2) == AnimationNotification::NS_playInProgress && !nA.isAnimationDone(2));
    CHECK(A->getReferenceCount() == 3);                                           // test, the track and the notification's channel
    CHECK(c.playAnimation(rig.loop, B, TAC::PM_queue, false, TAC::BM_noBlend, 0.0f, &nB) == 1);
    CHECK(nB.getState(2) == AnimationNotification::NS_inQueue);
    CHECK(nB.fetchAnimation(2) == B);
    B->release();                                                                  // the reference fetchAnimation handed out
    c.alter(0.6f);
    CHECK(nA.getState(2) == AnimationNotification::NS_stoppedNormal && nA.isAnimationDone(2));
    CHECK(nB.getState(2) == AnimationNotification::NS_playInProgress);
    c.stopAnimation(rig.loop);
    CHECK(nB.getState(2) == AnimationNotification::NS_stoppedExplicitlyStopped);

    // interrupted / ejected / trumped
    CycleAnimation *C = makeAnim(pa), *D = makeAnim(pa), *E = makeAnim(pa);
    CallbackAnimationNotification &nC = *new CallbackAnimationNotification, &nD = *new CallbackAnimationNotification, &nE = *new CallbackAnimationNotification;
    nC.fetch(); nD.fetch(); nE.fetch();
    nC.setChannelCountForTesting(3); nD.setChannelCountForTesting(3); nE.setChannelCountForTesting(3);
    c.playAnimation(rig.loop, C, TAC::PM_immediate, true, TAC::BM_noBlend, 0.0f, &nC);
    c.playAnimation(rig.loop, D, TAC::PM_queue, true, TAC::BM_noBlend, 0.0f, &nD);
    CHECK(nD.getState(2) == AnimationNotification::NS_inQueue);
    c.playAnimation(rig.loop, E, TAC::PM_immediate, true, TAC::BM_noBlend, 0.0f, &nE);
    CHECK(nC.getState(2) == AnimationNotification::NS_stoppedInterrupted);
    CHECK(nD.getState(2) == AnimationNotification::NS_stoppedEjectedFromQueue);
    CHECK(nE.getState(2) == AnimationNotification::NS_playInProgress);
    CHECK(AnimationNotification::getStateName(AnimationNotification::NS_stoppedSameTrackTrumped) == std::string("NS_stoppedSameTrackTrumped"));
    CHECK_THROWS_FATAL(AnimationNotification::getStateName(static_cast<AnimationNotification::NotificationState>(11)), "getStateName(): state [11] out of valid range [0..11)");

    // releasing a notification detaches the animation (ChannelData destructor)
    CHECK(E->getNotification() == &nE);
    nE.release();
    nC.release(); nD.release(); nA.release(); nB.release();
    A->release(); C->release(); D->release(); E->release();
}

static std::vector<std::string> g_notifyLog;
static void notifyCallback(void *context, int channel, const CrcString &message, float elapsed)
{
    g_notifyLog.push_back(std::string(static_cast<const char *>(context)) + "/" + std::to_string(channel) + "/" + message.getString() + "/" + std::to_string(static_cast<int>(elapsed * 10.0f)));
}

static void testMessages()
{
    // the notification gets every signaled message first, then every callback is called with every message (callbacks outermost)
    Rig rig(4, 1);
    TAC &c = rig.controller;
    Params p = baseParams();
    p.cycleLength = 10.0f;
    p.messageNames = { "step", "Hit", "other" };
    p.signalEveryAlter = 1;                   // two messages per alter: index alterCalls % 3 and (alterCalls + 1) % 3
    CycleAnimation *A = makeAnim(p);
    CallbackAnimationNotification &n = *new CallbackAnimationNotification;
    n.fetch();
    n.setChannelCountForTesting(2);
    static const char *const tag = "n";
    n.addCallback(notifyCallback, const_cast<char *>(tag));
    g_callbackLog.clear();
    g_notifyLog.clear();
    g_callbackCount = 0;
    static const char *const l1 = "L1", *const l2 = "L2";
    c.addAnimationMessageListener(messageCallback, const_cast<char *>(l1));
    c.addAnimationMessageListener(messageCallback, const_cast<char *>(l2));
    c.playAnimation(rig.loop, A, TAC::PM_immediate, true, TAC::BM_noBlend, 0.0f, &n);
    c.alter(0.5f);                            // alter call 1: messages index 1 ("hit"), 2 ("other")
    CHECK(g_notifyLog.size() == 2 && g_notifyLog[0] == "n/1/hit/10" && g_notifyLog[1] == "n/1/other/5");       // elapsed time = alterCalls, 0.5 * alterCalls (x10)
    CHECK(g_callbackLog.size() == 4);
    CHECK(g_callbackLog[0] == "L1:hit" && g_callbackLog[1] == "L1:other" && g_callbackLog[2] == "L2:hit" && g_callbackLog[3] == "L2:other");
    // a message callback of the notification is removed with removeCallback; removing an unknown pair removes the LAST entry (the erase at end)
    CHECK(n.getCallbackCount() == 1);
    n.removeCallback(notifyCallback, const_cast<char *>("nonexistent"));
    CHECK(n.getCallbackCount() == 0);
    c.alter(0.5f);
    CHECK(g_notifyLog.size() == 2);
    c.stopAnimation(rig.loop);
    n.release();
    A->release();
}

// ---------------------------------------------------------------------------------------------------------------------------------- combiners
static void testAddCombiner()
{
    Rig rig;
    TAC &c = rig.controller;
    Params pl = baseParams(); pl.cycleLength = 100.0f;
    Params pd = baseParams(); pd.cycleLength = 100.0f; pd.rotation = Quaternion(0.0f, 1.0f, 0.0f, 0.0f); pd.translation = Vector(10, 20, 30); pd.locoTranslation = Vector(0, 1, 0);
    CycleAnimation *L = makeAnim(pl), *D = makeAnim(pd);
    c.playAnimation(rig.loop, L, TAC::PM_immediate, true, TAC::BM_noBlend, 0.0f, nullptr);
    CHECK(rig.trackOf(rig.logicalRoot) == rig.trackOf(rig.loop));
    // the add track leaves idle: logical_root maps to the add combiner (pre-exit-idle action registered by install)
    c.playAnimation(rig.add, D, TAC::PM_immediate, true, TAC::BM_noBlend, 0.0f, nullptr);
    CHECK(!c.isTrackIdle(rig.add));
    CHECK(rig.trackOf(rig.logicalRoot) == rig.trackOf(rig.addCombiner));
    CHECK(rig.trackOf(rig.logicalPrimary) == rig.trackOf(rig.loop));
    c.alter(0.1f);                                                                  // AddAnimation::alterSingleCycle alters both tracks
    CHECK(L->alterCalls == 1 && D->alterCalls == 1);
    Quaternion q, ql, qd; Vector t, tl, td;
    c.evaluateTransformComponents(3, q, t);                                         // rotation = addRotation * rotation, translation = base + add
    L->evaluateTransformComponents(3, ql, tl);
    D->evaluateTransformComponents(3, qd, td);
    CHECK(quatEq(q, qd * ql));
    CHECK(vecEq(t, Vector(td.x + tl.x, td.y + tl.y, td.z + tl.z)));
    Quaternion lq; Vector lt;
    c.getObjectLocomotion(lq, lt);                                                  // the scaled locomotion of both
    CHECK_NEAR(lt.y, 1.0);
    // the add animation ends: the track returns to idle and logical_root to logical_primary (post-enter-idle action)
    c.stopAnimation(rig.add);
    CHECK(c.isTrackIdle(rig.add) && rig.trackOf(rig.logicalRoot) == rig.trackOf(rig.loop));
    L->release(); D->release();
}

static void testActionCombiner()
{
    Rig rig;
    TAC &c = rig.controller;
    Params pl = baseParams(); pl.cycleLength = 100.0f; pl.transformPriority = 0; pl.locomotionPriority = 0;
    Params px = baseParams(); px.cycleLength = 100.0f; px.transformPriority = 5; px.locomotionPriority = 5; px.rotation = Quaternion(0, 0, 1, 0); px.translation = Vector(7, 8, 9);
    CycleAnimation *L = makeAnim(pl), *X = makeAnim(px);
    c.playAnimation(rig.loop, L, TAC::PM_immediate, true, TAC::BM_noBlend, 0.0f, nullptr);
    c.playAnimation(rig.action, X, TAC::PM_immediate, false, TAC::BM_noBlend, 0.0f, nullptr);     // logical_primary -> action_combiner
    CHECK(rig.trackOf(rig.logicalPrimary) == rig.trackOf(rig.actionCombiner));
    CHECK(c.doesTrackHaveLocomotionPriority(rig.action) && !c.doesTrackHaveLocomotionPriority(rig.loop));
    for (int i = 0; i < 6; ++i)
        c.alter(0.05f);                         // 0.3 s: the blend (0.25 s) is complete, the higher priority animation wins every transform
    Quaternion q; Vector t, ox;
    c.evaluateTransformComponents(0, q, t);
    Quaternion xq; Vector xt;
    X->evaluateTransformComponents(0, xq, xt);
    CHECK(quatEq(q, xq) && vecEq(t, xt));
    Quaternion lq; Vector lt;
    c.getObjectLocomotion(lq, lt);
    CHECK_NEAR(lt.x, 0.5);                      // the combiner animation reports the locomotion of the higher priority animation
    // the action ends: the loop wins again and the action track is disabled once the blends are back on the loop
    c.stopAnimation(rig.action);
    for (int i = 0; i < 12; ++i)
        c.alter(0.05f);
    CHECK(rig.trackOf(rig.logicalPrimary) == rig.trackOf(rig.loop));
    c.evaluateTransformComponents(0, q, t);
    L->evaluateTransformComponents(0, xq, xt);
    CHECK(quatEq(q, xq) && vecEq(t, xt));
    L->release(); X->release();
}

static void testTrumping()
{
    // with allowSameTrackTrumping (config + track template) a lower priority animation cannot replace a higher one
    Rig rig;
    TAC &c = rig.controller;
    Params high = baseParams(); high.cycleLength = 100.0f; high.transformPriority = 10; high.locomotionPriority = 10;
    Params low = baseParams(); low.cycleLength = 100.0f; low.transformPriority = 1; low.locomotionPriority = 1;
    CycleAnimation *H = makeAnim(high), *Lw = makeAnim(low), *H2 = makeAnim(high);
    CallbackAnimationNotification &nL = *new CallbackAnimationNotification;
    nL.fetch();
    nL.setChannelCountForTesting(1);
    CHECK(c.playAnimation(rig.action, H, TAC::PM_immediate, true, TAC::BM_noBlend, 0.0f, nullptr) == 0);
    CHECK(c.playAnimation(rig.action, Lw, TAC::PM_immediate, true, TAC::BM_noBlend, 0.0f, &nL) == -1);
    CHECK(nL.getState(0) == AnimationNotification::NS_stoppedSameTrackTrumped);
    CHECK(Lw->getReferenceCount() == 2);                                              // test + the notification channel: the track did not take it
    int playing = -1;
    CHECK(c.getCurrentlyPlayingAnimationId(rig.action, playing) && playing == 0);
    // the loop track does not allow it
    CHECK(c.playAnimation(rig.loop, H2, TAC::PM_immediate, true, TAC::BM_noBlend, 0.0f, nullptr) == 0);
    CycleAnimation *L3 = makeAnim(low);
    CHECK(c.playAnimation(rig.loop, L3, TAC::PM_immediate, true, TAC::BM_noBlend, 0.0f, nullptr) == 1);
    // and with the config switch off the action track does not either
    ConfigClientSkeletalAnimation::setAllowSameTrackTrumping(false);
    CycleAnimation *L4 = makeAnim(low);
    CHECK(c.playAnimation(rig.action, L4, TAC::PM_immediate, true, TAC::BM_noBlend, 0.0f, nullptr) == 1);
    ConfigClientSkeletalAnimation::setAllowSameTrackTrumping(true);
    nL.release();
    H->release(); Lw->release(); H2->release(); L3->release(); L4->release();
}

static void testMisbehavingAnimation()
{
    // an animation that consumes no time is stopped (NS_stoppedMisbehaving) and replaced by the next queue entry when the track would terminate it
    Rig rig;
    TAC &c = rig.controller;
    Params bad = baseParams(); bad.cycleLength = 0.0f;
    Params good = baseParams(); good.cycleLength = 1.0f;
    CycleAnimation *Bad = makeAnim(bad), *Good = makeAnim(good);
    CallbackAnimationNotification &nBad = *new CallbackAnimationNotification;
    nBad.fetch();
    nBad.setChannelCountForTesting(1);
    c.playAnimation(rig.loop, Bad, TAC::PM_immediate, false, TAC::BM_noBlend, 0.0f, &nBad);
    c.playAnimation(rig.loop, Good, TAC::PM_queue, false, TAC::BM_noBlend, 0.0f, nullptr);
    c.alter(0.2f);
    CHECK(nBad.getState(0) == AnimationNotification::NS_stoppedMisbehaving);
    CHECK(Good->alterCalls == 0 || Good->alterCalls == 1);
    int playing = -1;
    CHECK(c.getCurrentlyPlayingAnimationId(rig.loop, playing) && playing == 1);
    // a looping misbehaving animation (keep, no progress, no queue) gets a new cycle and the step ends
    Params bad2 = baseParams(); bad2.cycleLength = 0.0f;
    CycleAnimation *Bad2 = makeAnim(bad2);
    Rig rig2;
    rig2.controller.playAnimation(rig2.loop, Bad2, TAC::PM_immediate, true, TAC::BM_noBlend, 0.0f, nullptr);
    rig2.controller.alter(0.5f);
    CHECK(Bad2->alterCalls == 1 && Bad2->startNewCycleCalls == 1);
    nBad.release();
    Bad->release(); Good->release(); Bad2->release();
}

// ---------------------------------------------------------------------------------------------------------------------------------- state hierarchy controller
static std::map<std::string, std::vector<uint8_t> > g_files;
static bool mapReader(const char *path, std::vector<uint8_t> &bytes)
{
    std::map<std::string, std::vector<uint8_t> >::const_iterator it = g_files.find(path);
    if (it == g_files.end()) return false;
    bytes = it->second;
    return true;
}

static std::map<int, Params> &testParams() { static std::map<int, Params> m; return m; }
static std::map<int, std::vector<CycleAnimation *> > g_createdAnimations;     // every animation made from a TEST template, by id (the test holds a reference)

class CycleTemplate : public SkeletalAnimationTemplate
{
public:
    CycleTemplate(const char *name, int id, const Params &p) : SkeletalAnimationTemplate(CrcLowerString(name)), m_id(id), m_params(p) {}
    virtual SkeletalAnimation *fetchSkeletalAnimation(AnimationEnvironment &, const TransformNameMap &) const
    {
        Params p = m_params;
        p.id = m_id;
        CycleAnimation *const a = new CycleAnimation(p);
        a->fetch();                                  // the caller's reference
        a->fetch();                                  // the test's reference
        g_createdAnimations[m_id].push_back(a);
        return a;
    }
protected:
    virtual ~CycleTemplate() {}
private:
    int m_id;
    Params m_params;
};

static SkeletalAnimationTemplate *createTestTemplate(const CrcLowerString &name, Iff &iff)
{
    SkelIff::enterForm(iff, TAG_STR("TEST"));
    SkelIff::enterChunk(iff, TAG_STR("INFO"));
    const int id = static_cast<int>(iff.read_int32());
    SkelIff::exitChunk(iff);
    SkelIff::exitForm(iff);
    return new CycleTemplate(name.getString(), id, testParams()[id]);
}

static std::vector<uint8_t> testAnimationForm(int id)
{
    Synth::IffBuilder w;
    w.beginForm("TEST");
    w.beginChunk("INFO");
    w.i32(id);
    w.endChunk();
    w.endForm();
    return w.bytes();
}

static int lastCreatedCount(int id) { return static_cast<int>(g_createdAnimations[id].size()); }

static StateSynth::ActionSpec action(const std::string &name, const std::string &logical, bool add = false)
{
    StateSynth::ActionSpec a;
    a.name = name; a.logical = logical; a.add = add;
    return a;
}

static void fillPath(AnimationStatePath &path, const std::vector<std::string> &names)
{
    path.clearPath();
    for (size_t i = 0; i < names.size(); ++i)
        path.appendState(AnimationStateNameIdManager::createId(CrcLowerString(names[i].c_str())));
}

// root --- standing (loop "stand") --- sitting (loop "sit") ; root.links: none ; standing.links: [root, sitting] -> transition "stand_to_sit" ; sitting.links: [root, standing] -> no transition animation
static StateSynth::AshSpec makeControllerAsh()
{
    using namespace StateSynth;
    AshSpec s;
    s.version = 2;
    s.root.name = "root";
    s.root.logical = "default";
    s.root.hasActs = true;
    s.root.actions = { action("wave", "wave"), action("salute", "salute", true) };
    s.root.hasChld = true;
    StateSpec standing; standing.name = "standing"; standing.logical = "stand"; standing.hasActs = true; standing.actions = { action("nod", "nod") };
    standing.hasLnks = true;
    LinkSpec toSit; toSit.path = { "root", "sitting" }; toSit.play = true; toSit.logical = "stand_to_sit";
    standing.links.push_back(toSit);
    StateSpec sitting; sitting.name = "sitting"; sitting.logical = "sit";
    sitting.hasLnks = true;
    LinkSpec toStand; toStand.path = { "root", "standing" }; toStand.play = false; toStand.logical = "";
    sitting.links.push_back(toStand);
    s.root.children = { standing, sitting };
    std::sort(s.root.children.begin(), s.root.children.end(), [](const StateSpec &a, const StateSpec &b) { return PersistentCrcString(a.name.c_str(), true) < PersistentCrcString(b.name.c_str(), true); });
    std::sort(s.root.actions.begin(), s.root.actions.end(), [](const ActionSpec &a, const ActionSpec &b) { return PersistentCrcString(a.name.c_str(), true) < PersistentCrcString(b.name.c_str(), true); });
    return s;
}

static void testStateHierarchy()
{
    using namespace StateSynth;
    const std::string animNames[] = { "default", "stand", "sit", "stand_to_sit", "wave", "salute", "nod" };
    std::vector<LatEntrySpec> entries;
    for (int i = 0; i < 7; ++i)
    {
        Params p = baseParams();
        p.cycleLength = (animNames[i] == "stand_to_sit") ? 0.4f : ((animNames[i] == "wave" || animNames[i] == "salute" || animNames[i] == "nod") ? 0.5f : 5.0f);
        p.locomotionPriority = (animNames[i] == "wave") ? 4 : 0;
        p.transformPriority = (animNames[i] == "wave" || animNames[i] == "stand_to_sit") ? 4 : 0;
        testParams()[100 + i] = p;
        LatEntrySpec e;
        e.name = animNames[i];
        e.animationForm = testAnimationForm(100 + i);
        entries.push_back(e);
    }
    g_files["appearance/ctl.ash"] = buildAsh(makeControllerAsh());
    g_files["appearance/ctl.lat"] = buildLat("appearance/ctl.ash", entries);
    const LogicalAnimationTableTemplate *lat = LogicalAnimationTableTemplateList::fetch(PersistentCrcString("appearance/ctl.lat", true));
    CHECK(lat != nullptr);
    const AnimationStateHierarchyTemplate *ash = lat->getHierarchyTemplate();

    AnimationEnvironment env;
    NamesMap map(4);
    AnimationStatePath initial;
    fillPath(initial, { "root", "standing" });

    // LogicalAnimationTableTemplate::createAnimationController now creates the controller through the registered factory
    TransformAnimationController *created = lat->createAnimationController(env, map, nullptr, 3, initial);
    CHECK(created != nullptr);
    StateHierarchyAnimationController *shac = created->asStateHierarchyAnimationController();
    CHECK(shac != nullptr && created->asTrackAnimationController() != nullptr && created->asTrackAnimationController() == &shac->getTrackAnimationController());
    CHECK(shac->getTrackAnimationController().getChannel() == 3);
    CHECK(lat->getReferenceCount() == 2 && ash->getReferenceCount() == 2);                  // the controller holds both
    CHECK(shac->getDestinationPath() == initial);
    // the constructor plays the loop animation of the initial state at once: "stand"
    CHECK(lastCreatedCount(101) == 1);
    int playing = -1;
    const AnimationTrackId loop = TAC::getLoopTrackId();
    CHECK(shac->getTrackAnimationController().getCurrentlyPlayingAnimationId(loop, playing) && playing == 0);
    CHECK(shac->getLoopTrackLocomotionPriority() == 0 && shac->getPlayOnceTrackLocomotionPriority() == std::numeric_limits<int>::min());
    CHECK(!shac->isPlayOnceTrackActive());

    // message listeners are forwarded to the track controller
    static const char *const lt = "x";
    CHECK(shac->addAnimationMessageListener(messageCallback, const_cast<char *>(lt)) == 1);
    shac->removeAnimationMessageListener(1);

    // ---- a state change with a link animation: stand -> sit
    AnimationStatePath sit;
    fillPath(sit, { "root", "sitting" });
    shac->setDestinationState(sit);
    CHECK(shac->getDestinationPath() == sit);
    CHECK(lastCreatedCount(103) == 1);                                                      // the transition animation "stand_to_sit" was started on the action track
    const AnimationTrackId actionTrack = TAC::getActionTrackId();
    CHECK(shac->isPlayOnceTrackActive());
    CHECK(shac->getTrackAnimationController().getCurrentlyPlayingAnimationId(actionTrack, playing) && playing == 0);
    CHECK(shac->getDeferredLoopAnimationName() != nullptr && std::strcmp(shac->getDeferredLoopAnimationName()->getString(), "sit") == 0);
    CHECK(shac->getDeferredPlayTimeRemaining() == 0.25f);                                    // BasePriorityBlendAnimation::getBlendTime
    CHECK(lastCreatedCount(102) == 0);
    shac->alter(0.1f);
    CHECK(shac->getDeferredLoopAnimationName() != nullptr && lastCreatedCount(102) == 0);
    shac->alter(0.2f);                                                                      // 0.25 - 0.3 <= 0: the "sit" loop starts now
    CHECK(shac->getDeferredLoopAnimationName() == nullptr && lastCreatedCount(102) == 1);
    CHECK(shac->getTrackAnimationController().getCurrentlyPlayingAnimationId(loop, playing) && playing == 1);
    // setting the same destination again is a no-op
    shac->setDestinationState(sit);
    CHECK(lastCreatedCount(103) == 1);

    // ---- back to standing: the link has no transition animation, only the deferred loop
    AnimationStatePath stand;
    fillPath(stand, { "root", "standing" });
    shac->setDestinationState(stand);
    CHECK(lastCreatedCount(103) == 1 && shac->getDeferredLoopAnimationName() != nullptr);
    // skipTraversal with the delay: no transition animation even though the link has one
    shac->alter(0.3f);
    CHECK(lastCreatedCount(101) == 2);
    shac->setDestinationState(sit, true, true);
    CHECK(lastCreatedCount(103) == 1 && shac->getDeferredLoopAnimationName() != nullptr && shac->getDestinationPath() == sit);
    shac->alter(0.3f);
    // skipTraversal without the delay plays the new loop immediately
    shac->setDestinationState(stand, true, false);
    CHECK(shac->getDeferredLoopAnimationName() == nullptr && lastCreatedCount(101) == 3);
    // an unknown destination state is ignored
    AnimationStatePath unknown;
    fillPath(unknown, { "root", "flying" });
    shac->setDestinationState(unknown);
    CHECK(shac->getDestinationPath() == stand);

    // ---- actions: "nod" lives in the standing state, "wave" in the root (found through the parent), salute plays on the add track
    int id = -1; bool isAdd = true;
    shac->playAction(CrcLowerString("nod"), env, id, isAdd, nullptr);
    const int nodId = id;                                                                     // the action track already played "stand_to_sit" (id 0)
    CHECK(!isAdd && lastCreatedCount(106) == 1 && nodId == 1);
    CHECK(!shac->hasActionCompleted(nodId, isAdd));
    shac->playAction(CrcLowerString("wave"), env, id, isAdd, nullptr);                      // interrupts "nod" (immediate)
    const int waveId = id;
    CHECK(!isAdd && lastCreatedCount(104) == 1 && waveId == nodId + 1);
    CHECK(shac->hasActionCompleted(nodId, false) && !shac->hasActionCompleted(waveId, false));      // animationId <= most recently completed (current id - 1)
    CHECK(shac->getPlayOnceTrackLocomotionPriority() == 4);
    int addId = -1; bool addIsAdd = false;
    shac->playAction(CrcLowerString("salute"), env, addId, addIsAdd, nullptr);
    CHECK(addIsAdd && lastCreatedCount(105) == 1 && addId == 0);
    SkeletalAnimation *forAction = shac->fetchAnimationForAction(CrcLowerString("wave"), env);
    CHECK(forAction != nullptr && lastCreatedCount(104) == 2);
    forAction->release();
    CHECK(shac->fetchAnimationForAction(CrcLowerString("unknown_action"), env) == nullptr);
    int untouchedId = 1234; bool untouchedAdd = true;
    shac->playAction(CrcLowerString("unknown_action"), env, untouchedId, untouchedAdd, nullptr);
    CHECK(untouchedId == 1234 && !untouchedAdd);                                              // lookup resets playOnAddTrack, nothing is played
    // stopAction only stops the action that is currently playing
    shac->stopAction(nodId, false);
    CHECK(shac->isPlayOnceTrackActive());
    shac->stopAction(waveId, false);
    CHECK(!shac->isPlayOnceTrackActive());
    shac->stopAction(addId, true);
    CHECK(shac->hasActionCompleted(addId, true) == false);      // stopped by hand: the current id stays, so the id is not "completed"

    // the controller drops its references with its destructor
    delete created;
    CHECK(lat->getReferenceCount() == 1 && ash->getReferenceCount() == 1);
    lat->release();
    for (std::map<int, std::vector<CycleAnimation *> >::iterator it = g_createdAnimations.begin(); it != g_createdAnimations.end(); ++it)
        for (size_t i = 0; i < it->second.size(); ++i)
            it->second[i]->release();
    g_createdAnimations.clear();
}

// ---------------------------------------------------------------------------------------------------------------------------------- mappers
static void testMappers()
{
    using namespace Synth;
    // held item map: pairs of {appearance name prefix, state name}; empty strings skip the pair; the first entry whose prefix is a substring wins
    {
        IffBuilder w;
        w.beginForm("AHIM");
        w.beginForm("0000");
        w.beginChunk("INFO");
        w.str("rifle"); w.str("holding_rifle");
        w.str(""); w.str("ignored");
        w.str("sword"); w.str("holding_sword");
        w.str("lightsaber"); w.str("");
        w.str("sw"); w.str("holding_sw");
        w.endChunk();
        w.endForm();
        w.endForm();
        g_files["animation/held_item_map.iff"] = w.bytes();
        AnimationHeldItemMapper::install("animation/held_item_map.iff");
        CHECK(AnimationHeldItemMapper::getEntryCount() == 3);
        AnimationStateNameId id;
        CHECK(AnimationHeldItemMapper::mapHeldItem("object/weapon/ranged/rifle_a280.iff", id));
        CHECK(id == AnimationStateNameIdManager::createId(CrcLowerString("holding_rifle")));
        CHECK(AnimationHeldItemMapper::mapHeldItem("weapon/sword_1h.iff", id) && id == AnimationStateNameIdManager::createId(CrcLowerString("holding_sword")));
        CHECK(AnimationHeldItemMapper::mapHeldItem("something_sw_else", id) && id == AnimationStateNameIdManager::createId(CrcLowerString("holding_sw")));
        AnimationStateNameId untouched;
        CHECK(!AnimationHeldItemMapper::mapHeldItem("pistol", untouched) && !untouched.isValid());
        AnimationHeldItemMapper::remove();
        CHECK(AnimationHeldItemMapper::getEntryCount() == 0);
        // a missing file leaves the table empty; an unsupported version is skipped with a (strict) warning
        AnimationHeldItemMapper::install("animation/missing.iff");
        CHECK(AnimationHeldItemMapper::getEntryCount() == 0 && AnimationHeldItemMapper::isInstalled());
        AnimationHeldItemMapper::remove();
        IffBuilder w2;
        w2.beginForm("AHIM"); w2.beginForm("0007"); w2.endForm(); w2.endForm();
        g_files["animation/bad_held.iff"] = w2.bytes();
        const int warnings = FoundationDebug::getWarningCount();
        AnimationHeldItemMapper::install("animation/bad_held.iff");
        CHECK(AnimationHeldItemMapper::getEntryCount() == 0 && FoundationDebug::getWarningCount() == warnings + 1);
        AnimationHeldItemMapper::remove();
    }
    // posture map: int16 count, then {int16 index, state name}
    {
        IffBuilder w;
        w.beginForm("ANPM");
        w.beginForm("0000");
        w.beginChunk("INFO");
        w.i16(5);
        w.i16(0); w.str("upright");
        w.i16(3); w.str("prone");
        w.i16(4); w.str("");
        w.endChunk();
        w.endForm();
        w.endForm();
        g_files["animation/posture_map.iff"] = w.bytes();
        AnimationPostureMapper::install("animation/posture_map.iff");
        CHECK(AnimationPostureMapper::getPostureCount() == 5);
        AnimationStateNameId id;
        CHECK(AnimationPostureMapper::mapPosture(0, id) && id == AnimationStateNameIdManager::createId(CrcLowerString("upright")));
        CHECK(AnimationPostureMapper::mapPosture(3, id) && id == AnimationStateNameIdManager::createId(CrcLowerString("prone")));
        AnimationStateNameId untouched;
        CHECK(!AnimationPostureMapper::mapPosture(1, untouched) && !AnimationPostureMapper::mapPosture(4, untouched) && !AnimationPostureMapper::mapPosture(5, untouched) &&
              !AnimationPostureMapper::mapPosture(-1, untouched) && !untouched.isValid());
        AnimationPostureMapper::remove();
        CHECK(AnimationPostureMapper::getPostureCount() == 0);
        IffBuilder w2;
        w2.beginForm("ANPM"); w2.beginForm("0003"); w2.endForm(); w2.endForm();
        g_files["animation/bad_posture.iff"] = w2.bytes();
        // an unknown version: the release build leaves the form without loading and install completes (no throw, empty table, installed)
        bool threw = false;
        try { AnimationPostureMapper::install("animation/bad_posture.iff"); } catch (const SkeletalAnimationError &) { threw = true; }
        CHECK(!threw && AnimationPostureMapper::isInstalled() && AnimationPostureMapper::getPostureCount() == 0);
        AnimationPostureMapper::remove();
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------- modifiers
struct ModifierWorld
{
    Object owner;
    Object target;
    Skeleton *skeleton = reinterpret_cast<Skeleton *>(0x1000);
    SkeletalAppearance2 *appearance = reinterpret_cast<SkeletalAppearance2 *>(0x2000);
    bool hasTargetObject = true;
    bool hasTargetPosition = false;
    Vector targetPosition_w = Vector(0, 0, 0);
    TransformAnimationResolver *resolver = nullptr;
};
static ModifierWorld *g_world = nullptr;

static SkeletalAppearance2 *hookSkeletonAppearance(const Skeleton &) { return g_world->appearance; }
static Object *hookOwner(const SkeletalAppearance2 &) { return &g_world->owner; }
static Object *hookTarget(const SkeletalAppearance2 &) { return g_world->hasTargetObject ? &g_world->target : nullptr; }
static bool hookTargetPosition(const SkeletalAppearance2 &, Vector &p) { if (!g_world->hasTargetPosition) return false; p = g_world->targetPosition_w; return true; }
static TransformAnimationResolver *hookResolver(const SkeletalAppearance2 &) { return g_world->resolver; }

static bool transformNear(const Transform &a, const Transform &b)
{
    for (int r = 0; r < 3; ++r)
        for (int cc = 0; cc < 4; ++cc)
            if (std::fabs(a.matrix[r][cc] - b.matrix[r][cc]) > 1e-4f)
                return false;
    return true;
}

static void testModifiers()
{
    ModifierWorld world;
    g_world = &world;
    AnimationControllerHooks::Hooks hooks;
    hooks.getSkeletonAppearance = hookSkeletonAppearance;
    hooks.getAppearanceOwner = hookOwner;
    hooks.getAppearanceTargetObject = hookTarget;
    hooks.getAppearanceTargetPosition_w = hookTargetPosition;
    hooks.getAppearanceAnimationResolver = hookResolver;
    AnimationControllerHooks::setHooks(hooks);
    const Skeleton &skeleton = *world.skeleton;
    PersistentCrcString name("head", true);

    // ZeroTranslation: transform_l2o = p2o * (l2p without the translation)
    {
        Transform p2o; p2o.yaw_l(0.5f); p2o.setPosition_p(1, 2, 3);
        Transform l2p; l2p.pitch_l(0.25f); l2p.setPosition_p(10, 20, 30);
        Transform out;
        ZeroTranslationTransformModifier modifier;
        CHECK(modifier.modifyTransform(0.1f, skeleton, name, p2o, l2p, out));
        Transform l2pZero = l2p;
        l2pZero.setPosition_p(0, 0, 0);
        Transform expected;
        expected.multiply(p2o, l2pZero);
        CHECK(transformNear(out, expected));
        CHECK(std::fabs(out.matrix[0][3] - 1.0f) < 1e-5f && std::fabs(out.matrix[1][3] - 2.0f) < 1e-5f && std::fabs(out.matrix[2][3] - 3.0f) < 1e-5f);
        CHECK(l2p.matrix[0][3] == 10.0f);                      // the input is untouched
    }

    // LookAt
    {
        LookAtTransformModifier::setDisableModifier(false);
        const float clampMax = LookAtTransformModifier::getYawClampMax();
        CHECK(std::fabs(clampMax - 70.0f * 0.017453292f) < 1e-5f && LookAtTransformModifier::getYawClampMin() == -clampMax);
        CHECK(std::fabs(LookAtTransformModifier::getMaxHeadTurnSpeed() - 600.0f * 0.017453292f) < 1e-3f);
        // the owner at the origin, the target 5 m to the +x side of the joint at 90 degrees from the forward (z) axis -> yaw clamped to 70 degrees, limited by the speed
        world.owner.setPosition_p(Vector(0, 0, 0));
        world.target.setPosition_p(Vector(5, 0, 0));
        Transform p2o, l2p, l2o;
        l2o.setPosition_p(0, 1, 0);
        LookAtTransformModifier modifier;
        const Transform before = l2o;
        // elapsed time of 0.01 s: 600 deg/s * 0.01 = 6 degrees max
        CHECK(modifier.modifyTransform(0.01f, skeleton, name, p2o, l2p, l2o));
        const float turn = LookAtTransformModifier::getMaxHeadTurnSpeed() * 0.01f;
        CHECK(std::fabs(modifier.getTotalYawCorrectionForTesting() - turn) < 1e-4f);
        // the joint is rotated by 0.4 of the total (the master fraction), the translation is preserved
        Transform expected = before;
        expected.yaw_l(0.4f * turn);
        expected.setPosition_p(0, 1, 0);
        CHECK(transformNear(l2o, expected));
        // a second call in the same frame reuses the correction (Os::getNumberOfUpdates did not change)
        const float totalBefore = modifier.getTotalYawCorrectionForTesting();
        Transform second = before;
        CHECK(modifier.modifyTransform(0.5f, skeleton, name, p2o, l2p, second));
        CHECK(modifier.getTotalYawCorrectionForTesting() == totalBefore);
        // a slave takes 0.6 of its master's correction
        LookAtTransformModifier slave;
        slave.setMaster(&modifier);
        Transform third = before;
        CHECK(slave.modifyTransform(0.5f, skeleton, name, p2o, l2p, third));
        Transform slaveExpected = before;
        slaveExpected.yaw_l(static_cast<float>(0.6 * static_cast<double>(totalBefore)));
        slaveExpected.setPosition_p(0, 1, 0);
        CHECK(transformNear(third, slaveExpected));
        // no target at all: nothing to look at -> the correction stays and the yaw is zero
        world.hasTargetObject = false;
        LookAtTransformModifier idle;
        Transform fourth = before;
        CHECK(idle.modifyTransform(1.0f, skeleton, name, p2o, l2p, fourth));
        CHECK(idle.getTotalYawCorrectionForTesting() == 0.0f && transformNear(fourth, before));
        // a target position without an object
        world.hasTargetPosition = true;
        world.targetPosition_w = Vector(0, 0, 5);          // straight ahead: yaw 0
        Transform fifth = before;
        LookAtTransformModifier ahead;
        CHECK(ahead.modifyTransform(1.0f, skeleton, name, p2o, l2p, fifth));
        CHECK(std::fabs(ahead.getTotalYawCorrectionForTesting()) < 1e-6f);
        // the allow function can veto the target
        world.hasTargetObject = true;
        LookAtTransformModifier::setAllowLookAtTargetFunction([](const SkeletalAppearance2 &) { return false; });
        LookAtTransformModifier vetoed;
        Transform sixth = before;
        vetoed.modifyTransform(1.0f, skeleton, name, p2o, l2p, sixth);
        CHECK(vetoed.getTotalYawCorrectionForTesting() == 0.0f);
        LookAtTransformModifier::setAllowLookAtTargetFunction(nullptr);
        // the debug flag turns the modifier off
        LookAtTransformModifier::setDisableModifier(true);
        Transform seventh = before;
        LookAtTransformModifier off;
        CHECK(!off.modifyTransform(1.0f, skeleton, name, p2o, l2p, seventh));
        LookAtTransformModifier::setDisableModifier(false);
        world.hasTargetPosition = false;
    }

    // Alignment: rotates the joint so that the joint space target direction meets the aligned direction
    {
        struct Aligner : public AlignmentTransformModifier
        {
            Vector direction_w;
            explicit Aligner(const Vector &aligned) : AlignmentTransformModifier(aligned), direction_w(0, 0, 1) {}
            virtual Vector getCurrentTargetDirection_w() const { return direction_w; }
        };
        Aligner aligner(Vector(0, 0, 1));
        CHECK(vecEq(aligner.getAlignedTargetDirection_l(), Vector(0, 0, 1)));
        Transform p2o, l2p, l2o;
        aligner.direction_w = Vector(0, 0, 1);
        CHECK(!aligner.modifyTransform(0.1f, skeleton, name, p2o, l2p, l2o));                 // already aligned: false, but transform_l2o was recomputed
        CHECK(transformNear(l2o, Transform()));
        aligner.direction_w = Vector(1, 0, 0);
        CHECK(aligner.modifyTransform(0.1f, skeleton, name, p2o, l2p, l2o));
        // after the rotation the joint-space image of the world direction lies on the aligned direction: rotating (1,0,0) by l2o^-1 gives about (0,0,1)
        const Vector image = l2o.rotate_p2l(Vector(1, 0, 0));
        CHECK(std::fabs(image.z - 1.0f) < 1e-3f && std::fabs(image.x) < 1e-3f);
        aligner.setAlignedTargetDirection_l(Vector(0, 1, 0));
        CHECK(vecEq(aligner.getAlignedTargetDirection_l(), Vector(0, 1, 0)));
    }

    AnimationControllerHooks::clearHooks();
    g_world = nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------- playback actions
static void testPlaybackActions()
{
    using namespace Synth;
    // template loaders
    {
        IffBuilder w;
        w.beginForm("SOAT");
        w.beginForm("0000");
        w.beginChunk("INFO");
        w.u8(1);
        w.u32(TAG_STR("HARD"));
        w.u8(2); w.u8(3); w.u8(4);
        w.endChunk();
        w.endForm();
        w.endForm();
        Iff iff(w.bytes());
        ShowAttachedObjectActionTemplate t(iff);
        CHECK(t.isShowCommand() && t.getHardpointNameVariable() == TAG_STR("HARD") && t.getActorIndex() == 2 && t.getHideCommandThreadIndex() == 3 && t.getHideCommandActionIndex() == 4);
        IffBuilder w2;
        w2.beginForm("SOAT"); w2.beginForm("0009"); w2.endForm(); w2.endForm();
        Iff iff2(w2.bytes());
        ShowAttachedObjectActionTemplate defaults(iff2);                    // an unsupported version leaves the defaults
        CHECK(!defaults.isShowCommand() && defaults.getHardpointNameVariable() == TAG_STR("NONE") && defaults.getActorIndex() == -1 && defaults.getHideCommandThreadIndex() == -1);

        IffBuilder w3;
        w3.beginForm("AMSG");
        w3.beginForm("0000");
        w3.beginChunk("INFO");
        w3.i16(5);
        w3.u32(TAG_STR("NAME"));
        w3.endChunk();
        w3.endForm();
        w3.endForm();
        Iff iff3(w3.bytes());
        AnimationMessageActionTemplate m(iff3);
        CHECK(m.getActorIndex() == 5 && m.getMessageNameVariable() == TAG_STR("NAME"));
        IffBuilder w4;
        w4.beginForm("AMSG"); w4.beginForm("0003"); w4.endForm(); w4.endForm();
        Iff iff4(w4.bytes());
        CHECK_THROWS_FATAL(AnimationMessageActionTemplate bad(iff4), "unsupported AnimationMessageActionTemplate version [0003]");
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------- resolver
struct ResolverHost : public TransformAnimationResolver::Host
{
    std::vector<TransformAnimationController *> created;
    std::vector<std::string> createdNames;
    std::vector<int> channels;
    std::vector<const NamesMap *> maps;
    AnimationEnvironment env;
    bool create = true;
    int fetches = 0, releases = 0, alters = 0;
    float lastAlter = 0.0f;
    int controllerCounter = 0;
    virtual bool shouldCreateAnimationController() const { return create; }
    virtual TransformAnimationController *createAnimationController(const CrcString &skeletonTemplateName, const TransformNameMap &transformNameMap, AnimationEnvironment &animationEnvironment,
                                                                    SkeletalAppearance2 *, int channel, const AnimationStatePath &) const
    {
        ResolverHost *self = const_cast<ResolverHost *>(this);
        self->createdNames.push_back(skeletonTemplateName.getString());
        self->channels.push_back(channel);
        TAC *const controller = new TAC(animationEnvironment, &transformNameMap, channel);
        // every controller plays a looping animation whose rotation identifies the skeleton
        Params p = baseParams();
        p.cycleLength = 100.0f;
        p.rotation = Quaternion(1.0f, static_cast<float>(self->created.size() + 1), 0.0f, 0.0f);
        CycleAnimation *const a = new CycleAnimation(p);
        a->fetch();
        controller->playAnimation(TAC::getLoopTrackId(), a, TAC::PM_immediate, true, TAC::BM_noBlend, 0.0f, nullptr);
        a->release();
        self->created.push_back(controller);
        return controller;
    }
    virtual AnimationEnvironment &getAnimationEnvironment() { return env; }
    virtual SkeletalAppearance2 *getSkeletalAppearance() { return nullptr; }
    virtual void fetchAppearanceTemplate() const { ++const_cast<ResolverHost *>(this)->fetches; }
    virtual void releaseAppearanceTemplate() const { ++const_cast<ResolverHost *>(this)->releases; }
    virtual void alterAppearance(float deltaTime) { ++alters; lastAlter = deltaTime; }
};

static std::vector<uint8_t> makeSkeletonFile(const std::vector<std::pair<std::string, int> > &joints)
{
    Synth::IffBuilder w;
    w.beginForm("SKTM");
    w.beginForm("0002");
    w.beginChunk("INFO");
    w.i32(static_cast<int>(joints.size()));
    w.endChunk();
    w.beginChunk("NAME");
    for (size_t i = 0; i < joints.size(); ++i)
        w.str(joints[i].first);
    w.endChunk();
    w.beginChunk("PRNT");
    for (size_t i = 0; i < joints.size(); ++i)
        w.i32(joints[i].second);
    w.endChunk();
    w.beginChunk("RPRE");
    for (size_t i = 0; i < joints.size(); ++i)
        w.quat(Quaternion::identity);
    w.endChunk();
    w.beginChunk("RPST");
    for (size_t i = 0; i < joints.size(); ++i)
        w.quat(Quaternion::identity);
    w.endChunk();
    w.beginChunk("BPTR");
    for (size_t i = 0; i < joints.size(); ++i)
        w.vec(Vector(0, static_cast<float>(i), 0));
    w.endChunk();
    w.beginChunk("BPRO");
    for (size_t i = 0; i < joints.size(); ++i)
        w.quat(Quaternion::identity);
    w.endChunk();
    w.beginChunk("JROR");
    for (size_t i = 0; i < joints.size(); ++i)
        w.i32(0);
    w.endChunk();
    w.endForm();
    w.endForm();
    return w.bytes();
}

static void testResolver()
{
    g_files["appearance/skeleton/body.skt"] = makeSkeletonFile({ { "root", -1 }, { "hip", 0 }, { "head", 1 } });
    g_files["appearance/skeleton/face.skt"] = makeSkeletonFile({ { "jaw", -1 }, { "brow", 0 } });
    const SkeletonTemplate *body = SkeletonTemplateList::fetch(PersistentCrcString("appearance/skeleton/body.skt", true));
    const SkeletonTemplate *face = SkeletonTemplateList::fetch(PersistentCrcString("appearance/skeleton/face.skt", true));
    CHECK(body && face);
    if (!body || !face)
        return;

    ResolverHost host;
    {
        TransformAnimationResolver resolver(host);
        CHECK(host.fetches == 1 && resolver.getTransformCount() == 0 && !resolver.hasAnimationController() && resolver.getSkeletonTemplateCount() == 0);
        CHECK(resolver.getAnimationController(0) == nullptr);
        CHECK(resolver.hasActionCompleted(0, false) && !resolver.isPrimaryPlayOnceTrackActive());
        CHECK(resolver.getPrimaryLoopTrackLocomotionPriority() == std::numeric_limits<int>::min());
        CHECK(resolver.getMostRecentAnimationStatePath().getPathLength() == 1);                       // the root state
        Quaternion q; Vector t;
        resolver.getTransformComponents(0, q, t);                                                    // no vectors yet: identity / zero
        CHECK(quatEq(q, Quaternion::identity) && vecEq(t, Vector(0, 0, 0)));

        // two skeletons: global indices 0..2 for the body, 3..4 for the face
        TransformAnimationResolver::SkeletonTemplateVector skeletons;
        skeletons.push_back(body);
        skeletons.push_back(face);
        resolver.specifySkeletonTemplates(skeletons);
        CHECK(resolver.getTransformCount() == 5 && resolver.getSkeletonTemplateCount() == 2 && resolver.hasAnimationController());
        CHECK(host.created.size() == 2 && host.channels[0] == 0 && host.channels[1] == 1);
        CHECK(host.createdNames[0] == "appearance/skeleton/body.skt" && host.createdNames[1] == "appearance/skeleton/face.skt");
        CHECK(resolver.getAnimationController(0) == host.created[0] && resolver.getAnimationController(1) == host.created[1] && resolver.getAnimationController(2) == nullptr);
        int index = -1;
        CHECK(resolver.findTransformIndex(PersistentCrcString("head", true), index) && index == 2);
        CHECK(resolver.findTransformIndex(PersistentCrcString("brow", true), index) && index == 4);
        CHECK(!resolver.findTransformIndex(PersistentCrcString("tail", true), index));
        CHECK(resolver.getPrimarySkeletonTransformNameMap() != nullptr && resolver.getPrimarySkeletonTransformNameMap()->getTransformCount() == 3);

        // evaluation is cached per frame (flags cleared by alter)
        resolver.alter(0.1f);
        CHECK(resolver.getMostRecentAlterElapsedTime() == 0.1f);
        resolver.getTransformComponents(1, q, t);                                                     // body joint: rotation from the body controller's animation
        CHECK(q.x > 1.009f && q.x < 1.011f);                                                          // rotation.x = 1 + 0.01 * localIndex
        Quaternion q2; Vector t2;
        resolver.getTransformComponents(3, q2, t2);                                                   // face joint 0: local index 0, rotation.x = 2
        CHECK(q2.x == 2.0f);
        // override until the next alter
        resolver.overrideTransformUntilNextAlter(1, Quaternion(0, 0, 0, 1), Vector(9, 9, 9));
        resolver.getTransformComponents(1, q, t);
        CHECK(quatEq(q, Quaternion(0, 0, 0, 1)) && vecEq(t, Vector(9, 9, 9)));
        resolver.alter(0.1f);
        resolver.getTransformComponents(1, q, t);
        CHECK(q.x > 1.009f && q.x < 1.011f);

        // copyTransformsFrom: only names present in both resolvers
        ResolverHost host2;
        {
            TransformAnimationResolver other(host2);
            TransformAnimationResolver::SkeletonTemplateVector faceOnly;
            faceOnly.push_back(face);
            other.specifySkeletonTemplates(faceOnly);
            other.overrideTransformUntilNextAlter(0, Quaternion(0, 0, 1, 0), Vector(1, 1, 1));
            resolver.copyTransformsFrom(other);
            // the values are copied into the arrays but the evaluated flags are cleared, so the next read evaluates the controller again
            resolver.getTransformComponents(3, q, t);
            CHECK(q.x == 2.0f);
            resolver.getTransformComponents(4, q, t);
            CHECK(q.x > 2.009f && q.x < 2.011f);
        }

        // actions go to the state hierarchy controller of the primary skeleton only: the test controllers are Track controllers, so nothing is played
        int id = -1; bool isAdd = false;
        resolver.playAction(CrcLowerString("wave"), id, isAdd, nullptr);
        CHECK(id == -1);
        CHECK(resolver.getPrimaryPlayOnceTrackLocomotionPriority() == std::numeric_limits<int>::min());

        // message callbacks are given to every controller, also to controllers created later
        static const char *const rc = "r";
        resolver.addAnimationCallback(messageCallback, const_cast<char *>(rc));
        resolver.addAnimationCallback(messageCallback, const_cast<char *>(rc));        // no duplicate check in the 2005 code
        // recreating the controllers
        const size_t before = host.created.size();
        resolver.recreateAnimationControllers(false);
        CHECK(host.created.size() == before + 2 && host.alters == 1 && host.lastAlter == 0.05f);
        CHECK(resolver.getAnimationController(0) == host.created[before]);
        host.create = false;
        resolver.recreateAnimationControllers(true);
        CHECK(!resolver.hasAnimationController() && host.alters == 2);
        // no controller: the object locomotion is the desired velocity (no hook installed -> zero) and the transforms are identity
        Quaternion lq; Vector lt;
        resolver.getObjectLocomotion(lq, lt, 0.5f);
        CHECK(quatEq(lq, Quaternion::identity) && vecEq(lt, Vector(0, 0, 0)));
        resolver.alter(0.1f);
        resolver.getTransformComponents(0, q, t);
        CHECK(quatEq(q, Quaternion::identity));
        // dropping one skeleton keeps the other one's data (the controller is only created for new skeletons)
        host.create = true;
        skeletons.pop_back();
        resolver.specifySkeletonTemplates(skeletons);
        CHECK(resolver.getTransformCount() == 3 && resolver.getSkeletonTemplateCount() == 1);
    }
    CHECK(host.releases == 1);
    body->release();
    face->release();
}

// ---------------------------------------------------------------------------------------------------------------------------------- main
static void runTest(void (*test)(), const char *name)
{
    std::printf("== %s\n", name);
    try
    {
        test();
    }
    catch (const std::exception &e)
    {
        ++g_failures;
        std::printf("FAIL: %s threw: %s\n", name, e.what());
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    PersistentCrcString::install();
    CrcLowerString::install();
    CompressedQuaternion::install();
    Transform::install();
    Object::install(false);
    FoundationDebug::setThrowOnFatal(true);
    SkelIff::setFileReader(mapReader);
    SetupClientSkeletalAnimation::Data data;
    SetupClientSkeletalAnimation::install(data);
    SetupStateGraph::install();
    SkeletalAnimationTemplateList::registerCreateFunction(TAG_STR("TEST"), createTestTemplate);
    SetupAnimationControllers::Data controllerData;
    controllerData.installPlaybackActions = false;
    controllerData.heldItemMapFileName = nullptr;
    controllerData.postureMapFileName = nullptr;
    SetupAnimationControllers::install(controllerData);

    runTest(testConfig, "testConfig");
    runTest(testTrackRegistry, "testTrackRegistry");
    runTest(testBaseController, "testBaseController");
    runTest(testLoopTrack, "testLoopTrack");
    runTest(testQueueAndIds, "testQueueAndIds");
    runTest(testBlendedPlay, "testBlendedPlay");
    runTest(testNotifications, "testNotifications");
    runTest(testMessages, "testMessages");
    runTest(testAddCombiner, "testAddCombiner");
    runTest(testActionCombiner, "testActionCombiner");
    runTest(testTrumping, "testTrumping");
    runTest(testMisbehavingAnimation, "testMisbehavingAnimation");
    runTest(testStateHierarchy, "testStateHierarchy");
    runTest(testMappers, "testMappers");
    runTest(testModifiers, "testModifiers");
    runTest(testPlaybackActions, "testPlaybackActions");
    runTest(testResolver, "testResolver");

    SetupAnimationControllers::remove();
    ExitChain::quit();
    PerThreadData::remove();
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
