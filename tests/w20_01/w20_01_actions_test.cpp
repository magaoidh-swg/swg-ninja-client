// w20_01_actions_test -- the runtime combat playback actions on REAL objects, scripts and templates, with expectations derived by hand from the
// behaviour of the original client:
//   bindings        the eight templates create their runtime classes once CombatActionBindings is installed (the UnreconstructedGameAction stand-in before that)
//   WaitForBolt     distance / bolt speed ('PVEL', 55 m/s), the 10 m initial wait of the .pst templates, the countdown
//   FaceTarget      a synthetic skeletal actor yaws at 2 PI rad/s towards the target until it is within 10 degrees
//   ChangeScale     the blend between the creature's scale factor and the target scale, both blend modes, the failure cases
//   HomingTarget    the TimerObject target between attacker and defender, fraction * (1 + dt)
//   ArcTarget       the arc target above the defender, its side, speed and the random side flip
//   AlignToHardpoint   the mover takes the aligner's cell and o2c * hardpoint
//   GrenadeLob      the throw message, the hand hardpoint, the drop onto the ground (two rays), the parabola, the landing quirk, the explosion
//   StartTrails / StopTrails   the trail objects of the bits, the weapon trails, stopTrails, forceTrailsOnAllActions
#include "AnimationNotification.h"
#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "CallbackAnimationNotification.h"
#include "CellProperty.h"
#include "ChangeScaleAction.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientEffectExternals.h"
#include "ClientEffectManager.h"
#include "ClientEffectTemplateList.h"
#include "ClientWorld.h"
#include "CombatActionBindings.h"
#include "CompositeMesh.h"
#include "CompressedQuaternion.h"
#include "ConfigClientGame.h"
#include "CreatureObject.h"
#include "DataTableManager.h"
#include "EffectTestSupport.h"
#include "ExitChain.h"
#include "ExtentList.h"
#include "Fatal.h"
#include "FaceTargetAction.h"
#include "GrenadeLobAction.h"
#include "HardpointObject.h"
#include "HomingTargetAction.h"
#include "IffSource.h"
#include "MemoryBlockManagedObject.h"
#include "MemoryBlockManager.h"
#include "MeshGeneratorTemplate.h"
#include "ObjectExternals.h"
#include "OcclusionZoneSet.h"
#include "PerThreadData.h"
#include "PlaySkeletalAnimationAction.h"
#include "Random.h"
#include "RandomGenerator.h"
#include "SetupAnimationControllers.h"
#include "SetupClientAnimation.h"
#include "SetupClientGamePlayback.h"
#include "SetupClientSkeletalAnimation.h"
#include "SetupStateGraph.h"
#include "SimpleDynamics.h"
#include "SkeletalAnimation.h"
#include "SkeletalAppearanceTemplate.h"
#include "Skeleton.h"
#include "StartTrailsAction.h"
#include "SwooshAppearance.h"
#include "SwooshAppearanceTemplate.h"
#include "TestHarness.h"
#include "TimerObject.h"
#include "AlignToHardpointAction.h"
#include "ArcTargetAction.h"
#include "UnreconstructedGameAction.h"
#include "W2001Support.h"
#include "WaitForBoltAction.h"
#include "WaitForBoltActionTemplate.h"
#include "World.h"
#include "../common/StubGraphicsApi.h"
#include "../communityManagers/TestTables.h"

#include <windows.h>
#include <cmath>
#include <exception>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

using namespace W2001;

#define CHECKF(cond, ...) do { ++TestHarness::checks(); if (!(cond)) { ++TestHarness::failures(); std::printf("FAIL %s:%d  %s  -- ", __FILE__, __LINE__, #cond); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

namespace
{
    std::vector<std::string> g_reports;
    void sink(int, const char *text)
    {
        g_reports.push_back(text ? text : "");
        std::printf("  [report] %s", text ? text : "");
        const size_t n = text ? std::strlen(text) : 0;
        if (!n || text[n - 1] != 10)
            std::printf("\n");
    }

    // ---- the client effect assets (as w12_02_projectile_test): one real AppearanceTemplate per name ------------------------------------------------------------------------------
    std::map<std::string, AppearanceTemplate *> g_appTemplates;
    const AppearanceTemplate *fetchApp(const char *name)
    {
        AppearanceTemplate *&t = g_appTemplates[name];
        if (!t) { t = new AppearanceTemplate(name); t->incrementReference(); }
        t->incrementReference();
        return t;
    }
    void releaseApp(const AppearanceTemplate *t) { t->decrementReference(); }
    const SoundTemplate *fetchSnd(const char *) { return nullptr; }
    void releaseSnd(const SoundTemplate *) {}
    // the grenade's event binding: "explode" -> the test effect (ClientDataFile::getEffectForEvent through the hook)
    bool effectForEvent(const Object &, const CrcString &eventType, std::string &effectName)
    {
        if (std::strcmp(eventType.getString(), "explode") == 0)
        {
            effectName = "clienteffect/w20_grenade.cef";
            return true;
        }
        return false;
    }
    std::vector<uint8_t> buildCef(const char *particleAppearance, float time)
    {
        IffBuilder b;
        b.beginForm("CLEF");
        b.beginForm("0003");
        b.beginChunk("CPAP");
        b.cstr(particleAppearance);
        b.f32(time);
        b.u8(0);
        b.f32(1.0f); b.f32(1.0f); b.f32(1.0f); b.f32(1.0f);
        b.end();
        b.end();
        b.end();
        return b.bytes();
    }

    Object *makeObject(const Vector &position)
    {
        Object *const o = new Object();
        o->setPosition_p(position);
        return o;
    }

    bool equalVector(const Vector &a, const Vector &b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

    template <class T> T *actionAt(Script &s, int thread, int index) { return dynamic_cast<T *>(s.script->getAction(thread, index)); }

    // ================================================================================================================================================================================
    void testBindings()
    {
        std::printf("-- the eight templates and their runtime classes\n");
        Object a, d;
        std::vector<Object *> actors;
        actors.push_back(&a);
        actors.push_back(&d);
        Pst p;
        std::vector<Action> thread;
        thread.push_back(grlb(0, 1, "HPNT", "GRAV", "AIRT", "SITT", "ISHT", 0, 0, "AMSG"));
        thread.push_back(htat("TTIM", "STRT", "ENDF", 0, 1));
        thread.push_back(wfbo(0, 1));
        thread.push_back(face(0, 1, "SPED", "THRS", "TTL ", "SNAP"));
        thread.push_back(scal(0, 0, "TSCL", "TDUR"));
        thread.push_back(atat("ATIM", "DMUL", "HMUL", 0, 1));
        thread.push_back(alhp(0, 1, "HPNM"));
        thread.push_back(tstr(0, "TRBF", "SWSH"));
        p.threads.push_back(thread);

        CombatActionBindings::remove();
        {
            Script s;
            makeScript(s, p, actors);
            for (int i = 0; i < 8; ++i)
                CHECKF(dynamic_cast<UnreconstructedGameAction *>(s.script->getAction(0, i)) != nullptr, "action %d without the bindings", i);
        }
        CombatActionBindings::install();
        {
            Script s;
            makeScript(s, p, actors);
            CHECK(actionAt<GrenadeLobAction>(s, 0, 0) != nullptr);
            CHECK(actionAt<HomingTargetAction>(s, 0, 1) != nullptr);
            CHECK(actionAt<WaitForBoltAction>(s, 0, 2) != nullptr);
            CHECK(actionAt<FaceTargetAction>(s, 0, 3) != nullptr);
            CHECK(actionAt<ChangeScaleAction>(s, 0, 4) != nullptr);
            CHECK(actionAt<ArcTargetAction>(s, 0, 5) != nullptr);
            CHECK(actionAt<AlignToHardpointAction>(s, 0, 6) != nullptr);
            CHECK(actionAt<StartTrailsAction>(s, 0, 7) != nullptr);
            // the constructor defaults (-9.8 gravity; 2 PI / 10 degrees / 1 s; 1.0 / 1.0 / 1.0; fraction rate 1.0)
            const GrenadeLobAction *g = actionAt<GrenadeLobAction>(s, 0, 0);
            CHECK(g && g->getState() == GrenadeLobAction::S_setupNotification && g->getYAcceleration() == -9.8f && !g->isGrenadeDeleted());
            const FaceTargetAction *f = actionAt<FaceTargetAction>(s, 0, 3);
            CHECK(f && f->getMaxRotationalSpeed() == 6.2831855f && f->getTimeToLive() == 1.0f);
            uint32_t thresholdBits = 0;
            if (f) { const float t = f->getOnTargetThresholdAngle(); std::memcpy(&thresholdBits, &t, 4); }
            CHECKF(thresholdBits == 0x3e32b8c4u, "threshold 0x%08x (PI * (1/180)f = 0x3c8efa36 times 10)", thresholdBits);
            const ChangeScaleAction *c = actionAt<ChangeScaleAction>(s, 0, 4);
            CHECK(c && c->getScaleRate() == 1.0f && c->getDuration() == 1.0f && c->getBaseScale() == 1.0f && c->getElapsedTime() == 0.0f);
            const HomingTargetAction *h = actionAt<HomingTargetAction>(s, 0, 1);
            CHECK(h && h->getDeltaTargetFractionPerTime() == 1.0f && h->getTargetFraction() == 0.0f);
        }
        // the static spin ranges of GrenadeLobAction: 180 / 720 degrees per second in radians, a third of that for the yaw
        uint32_t bits[4];
        const float ranges[4] = { GrenadeLobAction::getMinPitchSpeed(), GrenadeLobAction::getMaxPitchSpeed(), GrenadeLobAction::getMinYawSpeed(), GrenadeLobAction::getMaxYawSpeed() };
        std::memcpy(bits, ranges, sizeof(bits));
        CHECKF(bits[0] == 0x40490fdcu && bits[1] == 0x41490fdcu, "pitch range 0x%08x 0x%08x", bits[0], bits[1]);
        CHECKF(bits[2] == 0x3f860a93u && bits[3] == 0x40860a93u, "yaw range 0x%08x 0x%08x", bits[2], bits[3]);
    }

    // ================================================================================================================================================================================
    void testWaitForBolt()
    {
        std::printf("-- WaitForBoltAction\n");
        Object *const attacker = makeObject(Vector(0.0f, 0.0f, 0.0f));
        Object *const defender = makeObject(Vector(110.0f, 0.0f, 0.0f));
        std::vector<Object *> actors;
        actors.push_back(attacker);
        actors.push_back(defender);
        {
            // the .pst loader leaves subtractInitialWait true: (110 - 10) / 55
            Pst p;
            p.threads.push_back(std::vector<Action>(1, wfbo(0, 1)));
            Script s;
            makeScript(s, p, actors);
            WaitForBoltAction *const w = actionAt<WaitForBoltAction>(s, 0, 0);
            CHECK(w != nullptr);
            if (w)
            {
                CHECK(w->update(0.5f, *s.script));
                const float initial = static_cast<float>(100.0 / 55.0);
                CHECK(w->isInitialized());
                CHECKF(w->getTimeRemaining() == static_cast<float>(static_cast<double>(initial) - 0.5), "remaining %.9g", w->getTimeRemaining());
                CHECK(!w->update(1.4f, *s.script));
            }
        }
        {
            // 'PVEL' 20 m/s
            Pst p;
            p.floats.push_back(std::make_pair(std::string("PVEL"), 20.0f));
            p.threads.push_back(std::vector<Action>(1, wfbo(0, 1)));
            Script s;
            makeScript(s, p, actors);
            WaitForBoltAction *const w = actionAt<WaitForBoltAction>(s, 0, 0);
            CHECK(w && w->update(1.0f, *s.script) && w->getTimeRemaining() == 4.0f);
        }
        {
            // the programmatic template (FireSetup's shot threads) without the initial wait: 110 / 55 = 2
            WaitForBoltActionTemplate *const t = new WaitForBoltActionTemplate(0, 1, false);
            t->fetch();
            Pst p;
            p.threads.push_back(std::vector<Action>(1, timr("TIME")));
            Script s;
            makeScript(s, p, actors);
            {
                WaitForBoltAction w(*t);
                CHECK(w.update(0.0f, *s.script) && w.getTimeRemaining() == 2.0f);
                CHECK(w.update(1.5f, *s.script) && w.getTimeRemaining() == 0.5f);
                CHECK(!w.update(0.5f, *s.script) && w.getTimeRemaining() == 0.0f);
            }
            // closer than the initial wait distance: 0 seconds
            defender->setPosition_p(Vector(5.0f, 0.0f, 0.0f));
            WaitForBoltActionTemplate *const t2 = new WaitForBoltActionTemplate(0, 1, true);
            t2->fetch();
            {
                WaitForBoltAction w(*t2);
                CHECK(!w.update(0.1f, *s.script) && w.getTimeRemaining() == -0.1f);
            }
            // a missing actor ends the action without initialising it
            WaitForBoltActionTemplate *const t3 = new WaitForBoltActionTemplate(0, 7, true);
            t3->fetch();
            {
                WaitForBoltAction w(*t3);
                CHECK(!w.update(0.1f, *s.script) && !w.isInitialized());
            }
            t->release();
            t2->release();
            t3->release();
        }
        delete attacker;
        delete defender;
    }

    // ================================================================================================================================================================================
    void testFaceTarget()
    {
        std::printf("-- FaceTargetAction\n");
        Object *const rotator = makeObject(Vector(0.0f, 0.0f, 0.0f));
        SkeletalAppearance2 *const appearance = createSkeletal();
        CHECK(appearance != nullptr);
        rotator->setAppearance(appearance);
        Object *const target = makeObject(Vector(10.0f, 0.0f, 10.0f));
        Object *const plain = makeObject(Vector(0.0f, 0.0f, 0.0f));
        std::vector<Object *> actors;
        actors.push_back(rotator);
        actors.push_back(target);
        actors.push_back(plain);
        {
            Pst p;
            p.actors = 3;
            p.threads.push_back(std::vector<Action>(1, face(0, 1, "SPED", "THRS", "TTL ", "SNAP")));
            Script s;
            makeScript(s, p, actors);
            FaceTargetAction *const f = actionAt<FaceTargetAction>(s, 0, 0);
            CHECK(f != nullptr);
            if (f)
            {
                // the target is 45 degrees to the right; one frame turns at most 2 PI * 0.1
                CHECK(f->update(0.1f, *s.script));
                Transform expected;
                const float step = static_cast<float>(0.1f * static_cast<double>(6.2831855f));
                expected.yaw_l(step);
                CHECK(sameTransform(rotator->getTransform_o2p(), expected));
                CHECK(f->getTimeToLive() == 0.9f);
                // 45 - 36 = 9 degrees are left: inside the 10 degree threshold, so the action ends without turning or counting down
                const Vector local = rotator->getTransform_o2w().rotateTranslate_p2l(target->getPosition_w());
                CHECKF(std::fabs(std::atan2(local.x, local.z) - (0.78539816 - step)) < 1.0e-5, "remaining yaw %g", std::atan2(local.x, local.z));
                const Transform before = rotator->getTransform_o2p();
                CHECK(!f->update(0.1f, *s.script));
                CHECK(sameTransform(rotator->getTransform_o2p(), before));
                CHECK(f->getTimeToLive() == 0.9f);
            }
        }
        {
            // a target to the left turns the other way; the time to live from the script ends the action
            rotator->resetRotateTranslate_o2p();
            target->setPosition_p(Vector(-10.0f, 0.0f, 5.7735f));          // 60 degrees to the left
            Pst p;
            p.actors = 3;
            p.floats.push_back(std::make_pair(std::string("TTL "), 0.15f));
            p.threads.push_back(std::vector<Action>(1, face(0, 1, "SPED", "THRS", "TTL ", "SNAP")));
            Script s;
            makeScript(s, p, actors);
            FaceTargetAction *const f = actionAt<FaceTargetAction>(s, 0, 0);
            CHECK(f && f->update(0.1f, *s.script));
            const float step = -static_cast<float>(0.1f * static_cast<double>(6.2831855f));
            Transform expected;
            expected.yaw_l(step);
            CHECK(sameTransform(rotator->getTransform_o2p(), expected));
            CHECK(f && !f->update(0.1f, *s.script));                    // 24 degrees are left (less than a frame's turn): it turns onto the target, and 0.15 - 0.1 - 0.1 <= 0 ends it
            const Vector local = rotator->getTransform_o2w().rotateTranslate_p2l(target->getPosition_w());
            CHECKF(std::fabs(std::atan2(local.x, local.z)) < 1.0e-5, "remaining yaw %g", std::atan2(local.x, local.z));
        }
        {
            // the threshold from the script: 1 rad covers the 45 degrees, nothing turns
            rotator->resetRotateTranslate_o2p();
            target->setPosition_p(Vector(10.0f, 0.0f, 10.0f));
            Pst p;
            p.actors = 3;
            p.floats.push_back(std::make_pair(std::string("THRS"), 1.0f));
            p.threads.push_back(std::vector<Action>(1, face(0, 1, "SPED", "THRS", "TTL ", "SNAP")));
            Script s;
            makeScript(s, p, actors);
            FaceTargetAction *const f = actionAt<FaceTargetAction>(s, 0, 0);
            CHECK(f && !f->update(0.1f, *s.script) && f->getOnTargetThresholdAngle() == 1.0f);
            CHECK(sameTransform(rotator->getTransform_o2p(), Transform()));
        }
        {
            // a rotator without a skeletal appearance: nothing
            Pst p;
            p.actors = 3;
            p.threads.push_back(std::vector<Action>(1, face(2, 1, "SPED", "THRS", "TTL ", "SNAP")));
            Script s;
            makeScript(s, p, actors);
            FaceTargetAction *const f = actionAt<FaceTargetAction>(s, 0, 0);
            CHECK(f && !f->update(0.1f, *s.script) && !f->isInitialized());
        }
        delete rotator;
        delete target;
        delete plain;
    }

    // ================================================================================================================================================================================
    void testChangeScale()
    {
        std::printf("-- ChangeScaleAction\n");
        ClientCreatureObjectTemplate creatureTemplate("object/creature/test/shared_w20_01.iff");
        CreatureObject *const creature = new CreatureObject(&creatureTemplate);
        creature->setScaleFactor(2.0f);
        CHECK(creature->getScaleFactor() == 2.0f);
        Object *const plain = makeObject(Vector(0.0f, 0.0f, 0.0f));
        std::vector<Object *> actors;
        actors.push_back(creature);
        actors.push_back(plain);
        for (int mode = 0; mode < 2; ++mode)
        {
            Pst p;
            p.floats.push_back(std::make_pair(std::string("TSCL"), 3.0f));
            p.floats.push_back(std::make_pair(std::string("TDUR"), 2.0f));
            p.threads.push_back(std::vector<Action>(1, scal(0, mode, "TSCL", "TDUR")));
            Script s;
            makeScript(s, p, actors);
            ChangeScaleAction *const c = actionAt<ChangeScaleAction>(s, 0, 0);
            CHECK(c != nullptr);
            if (!c)
                continue;
            const Vector scaleBefore = creature->getScale();
            CHECK(c->update(0.1f, *s.script));                              // the first frame only initialises
            CHECK(c->isInitialized() && c->getElapsedTime() == 0.0f && sameVector(creature->getScale(), scaleBefore));
            CHECK(c->getBaseScale() == (mode == 0 ? 2.0f : 3.0f) && c->getScaleRate() == (mode == 0 ? 0.5f : -0.5f));
            CHECK(c->update(0.5f, *s.script));
            const float expected = mode == 0 ? 2.25f : 2.75f;
            CHECKF(sameVector(creature->getScale(), Vector(expected, expected, expected)), "mode %d scale %g", mode, creature->getScale().x);
            CHECK(!c->update(5.0f, *s.script));                             // the elapsed time stops at the duration
            CHECK(c->getElapsedTime() == 2.0f);
            const float end = mode == 0 ? 3.0f : 2.0f;
            CHECK(sameVector(creature->getScale(), Vector(end, end, end)));
        }
        {
            // a plain object is not a creature; a missing duration leaves the 0.5 default; a target scale that is not positive refuses
            Pst p;
            p.floats.push_back(std::make_pair(std::string("NEG "), -1.0f));
            p.floats.push_back(std::make_pair(std::string("TDUR"), 2.0f));
            std::vector<Action> t;
            t.push_back(scal(1, 0, "TSCL", "TDUR"));
            p.threads.push_back(t);
            p.threads.push_back(std::vector<Action>(1, scal(0, 0, "TSCL", "NONE")));
            p.threads.push_back(std::vector<Action>(1, scal(0, 0, "NEG ", "TDUR")));
            Script s;
            makeScript(s, p, actors);
            ChangeScaleAction *const notCreature = actionAt<ChangeScaleAction>(s, 0, 0);
            ChangeScaleAction *const noDuration = actionAt<ChangeScaleAction>(s, 1, 0);
            ChangeScaleAction *const negative = actionAt<ChangeScaleAction>(s, 2, 0);
            CHECK(notCreature && !notCreature->update(0.1f, *s.script) && !notCreature->isInitialized() && notCreature->getDuration() == 1.0f);
            CHECK(noDuration && !noDuration->update(0.1f, *s.script) && noDuration->getDuration() == 0.5f);
            CHECK(negative && !negative->update(0.1f, *s.script) && negative->getDuration() == 2.0f);
        }
        delete creature;
        delete plain;
    }

    // ================================================================================================================================================================================
    void testHomingTarget()
    {
        std::printf("-- HomingTargetAction\n");
        Object *const attacker = makeObject(Vector(0.0f, 0.0f, 0.0f));
        Object *const defender = makeObject(Vector(10.0f, 0.0f, 0.0f));
        std::vector<Object *> actors;
        actors.push_back(attacker);
        actors.push_back(defender);
        Pst p;
        p.floats.push_back(std::make_pair(std::string("TTIM"), 1.0f));
        p.floats.push_back(std::make_pair(std::string("STRT"), 0.25f));
        p.threads.push_back(std::vector<Action>(1, htat("TTIM", "STRT", "ENDF", 0, 1)));
        Script s;
        makeScript(s, p, actors);
        HomingTargetAction *const h = actionAt<HomingTargetAction>(s, 0, 0);
        CHECK(h != nullptr);
        if (!h)
            return;
        const int queued = World::getNumberOfQueuedObjects();
        CHECK(h->update(0.05f, *s.script));
        Object *const target = h->getTarget();
        CHECK(target != nullptr && dynamic_cast<TimerObject *>(target) != nullptr);
        CHECK(World::getNumberOfQueuedObjects() == queued + 1);
        if (TimerObject *const timer = dynamic_cast<TimerObject *>(target))
            CHECK(timer->getExpireTime() == 1.0f);
        CHECK(h->isTargetCreated() && !h->hasCreatureController());
        CHECK(h->getTargetFraction() == 0.25f && h->getDeltaTargetFractionPerTime() == 0.75f);   // (end 1 - start 0.25) / 1 s
        CHECK(target && sameVector(target->getPosition_w(), Vector(2.5f, 0.0f, 0.0f)));
        // fraction * (1 + dt) -- not fraction + delta * dt (retail)
        CHECK(h->update(0.1f, *s.script));
        const float fraction = static_cast<float>((0.1f + 1.0) * 0.25f);
        CHECK(h->getTargetFraction() == fraction);
        const float x = static_cast<float>(0.0 * static_cast<float>(1.0 - fraction) + 10.0 * fraction);
        CHECKF(target && sameVector(target->getPosition_w(), Vector(x, 0.0f, 0.0f)), "x %.9g vs %.9g", target ? target->getPosition_w().x : 0.0f, x);
        // the target dies: the action ends
        delete target;
        CHECK(!h->update(0.1f, *s.script));
        delete attacker;
        delete defender;
    }

    // ================================================================================================================================================================================
    void testArcTarget()
    {
        std::printf("-- ArcTargetAction\n");
        for (uint32_t seed = 1; seed <= 6; ++seed)
        {
            Object *const attacker = makeObject(Vector(0.0f, 0.0f, 0.0f));
            attacker->setAppearance(new TestAppearance(Vector(0.0f, 1.0f, 0.0f), 1.0f));
            Object *const defender = makeObject(Vector(0.0f, 0.0f, 10.0f));
            defender->setAppearance(new TestAppearance(Vector(0.0f, 1.0f, 0.0f), 2.0f));
            std::vector<Object *> actors;
            actors.push_back(attacker);
            actors.push_back(defender);
            Pst p;
            p.floats.push_back(std::make_pair(std::string("ATIM"), 2.0f));
            p.floats.push_back(std::make_pair(std::string("DMUL"), 3.0f));
            p.floats.push_back(std::make_pair(std::string("HMUL"), 1.5f));
            p.threads.push_back(std::vector<Action>(1, atat("ATIM", "DMUL", "HMUL", 0, 1)));
            Script s;
            makeScript(s, p, actors);
            ArcTargetAction *const a = actionAt<ArcTargetAction>(s, 0, 0);
            CHECK(a != nullptr);
            if (!a)
                continue;
            // the flip is decided by the next draw of the global generator (Random::random() % 101 > 50)
            RandomGenerator probe(seed);
            const bool flip = probe.random() % 101 > 50;
            new (Random::generator()) RandomGenerator(seed);
            CHECK(a->update(0.1f, *s.script));
            Object *const target = a->getTarget();
            TimerObject *const timer = dynamic_cast<TimerObject *>(target);
            CHECK(timer != nullptr && timer->getExpireTime() == 2.0f);
            // side = J x (defender - attacker) = (0, 1, 0) x (0, 0, 1) = (1, 0, 0); radius 2: distance 6, speed 3, height 3
            const float side = flip ? -1.0f : 1.0f;
            CHECKF(target && equalVector(target->getPosition_w(), Vector(-3.0f * side, 4.0f, 10.0f)), "seed %u flip %d position %g %g %g", seed, flip ? 1 : 0,
                   target ? target->getPosition_w().x : 0.0f, target ? target->getPosition_w().y : 0.0f, target ? target->getPosition_w().z : 0.0f);
            const SimpleDynamics *const dynamics = target ? dynamic_cast<const SimpleDynamics *>(target->getDynamics()) : nullptr;
            CHECK(dynamics && equalVector(dynamics->getCurrentVelocity_w(), Vector(3.0f * side, 0.0f, 0.0f)));   // the flipped side carries -0 components
            CHECK(a->update(0.1f, *s.script));
            delete target;
            CHECK(!a->update(0.1f, *s.script));
            delete attacker;
            delete defender;
        }
        {
            // no arc time: no target, the action ends
            Object *const attacker = makeObject(Vector(0.0f, 0.0f, 0.0f));
            Object *const defender = makeObject(Vector(0.0f, 0.0f, 10.0f));
            defender->setAppearance(new TestAppearance(Vector(0.0f, 1.0f, 0.0f), 2.0f));
            std::vector<Object *> actors;
            actors.push_back(attacker);
            actors.push_back(defender);
            Pst p;
            p.threads.push_back(std::vector<Action>(1, atat("ATIM", "DMUL", "HMUL", 0, 1)));
            Script s;
            makeScript(s, p, actors);
            ArcTargetAction *const a = actionAt<ArcTargetAction>(s, 0, 0);
            CHECK(a && !a->update(0.1f, *s.script) && a->isTargetCreated() && a->getTarget() == nullptr);
            delete attacker;
            delete defender;
        }
    }

    // ================================================================================================================================================================================
    void testAlignToHardpoint()
    {
        std::printf("-- AlignToHardpointAction\n");
        Object *const mover = makeObject(Vector(1.0f, 2.0f, 3.0f));
        Object *const aligner = makeObject(Vector(5.0f, 0.0f, 5.0f));
        aligner->yaw_o(1.5707964f);
        TestAppearance *const appearance = new TestAppearance(Vector(0.0f, 0.0f, 0.0f), 1.0f);
        Transform seat;
        seat.setPosition_p(Vector(0.0f, 1.0f, 2.0f));
        seat.yaw_l(0.25f);
        appearance->addHardpoint("seat", seat);
        aligner->setAppearance(appearance);
        std::vector<Object *> actors;
        actors.push_back(mover);
        actors.push_back(aligner);
        {
            Pst p;
            p.strings.push_back(std::make_pair(std::string("HPNM"), std::string("seat")));
            p.threads.push_back(std::vector<Action>(1, alhp(0, 1, "HPNM")));
            Script s;
            makeScript(s, p, actors);
            AlignToHardpointAction *const a = actionAt<AlignToHardpointAction>(s, 0, 0);
            CHECK(a && !a->update(0.1f, *s.script));                          // done in the frame it runs
            Transform expected;
            expected.multiply(aligner->getTransform_o2c(), seat);
            CHECK(sameTransform(mover->getTransform_o2p(), expected));
            CHECK(mover->getParentCell() == aligner->getParentCell());
        }
        {
            // no hardpoint name / an unknown hardpoint: the mover stays
            const Transform before = mover->getTransform_o2p();
            Pst p;
            p.strings.push_back(std::make_pair(std::string("HPNM"), std::string("wing")));
            std::vector<Action> t1(1, alhp(0, 1, "NONE"));
            std::vector<Action> t2(1, alhp(0, 1, "HPNM"));
            p.threads.push_back(t1);
            p.threads.push_back(t2);
            mover->setPosition_p(Vector(9.0f, 9.0f, 9.0f));
            const Transform moved = mover->getTransform_o2p();
            Script s;
            makeScript(s, p, actors);
            CHECK(!s.script->getAction(0, 0)->update(0.1f, *s.script));
            CHECK(!s.script->getAction(1, 0)->update(0.1f, *s.script));
            CHECK(sameTransform(mover->getTransform_o2p(), moved));
            (void)before;
        }
        delete mover;
        delete aligner;
    }

    // ================================================================================================================================================================================
    void testGrenadeLob()
    {
        std::printf("-- GrenadeLobAction\n");
        Object *const attacker = makeObject(Vector(0.0f, 0.0f, 0.0f));
        SkeletalAppearance2 *const appearance = createSkeletal();
        CHECK(appearance != nullptr);
        if (!appearance)
            return;
        attacker->setAppearance(appearance);
        appearance->rebuildIfDirtyAndAvailable();
        Object *const grenade = new Object();
        grenade->setAppearance(new TestAppearance(Vector(0.0f, 0.0f, 0.0f), 0.1f));
        appearance->attach(grenade, PersistentCrcString("hold_r", true));
        CHECK(appearance->findAttachedObject(PersistentCrcString("hold_r", true)) == grenade);
        Watcher<Object> grenadeWatcher(grenade);
        Object *const defender = makeObject(Vector(0.0f, 0.0f, 10.0f));
        std::vector<Object *> actors;
        actors.push_back(attacker);
        actors.push_back(defender);

        Pst p;
        p.strings.push_back(std::make_pair(std::string("HPNT"), std::string("hold_r")));
        p.strings.push_back(std::make_pair(std::string("AMSG"), std::string("throw")));
        p.strings.push_back(std::make_pair(std::string("ANIM"), std::string("throw_grenade")));
        p.floats.push_back(std::make_pair(std::string("GRAV"), -10.0f));
        p.floats.push_back(std::make_pair(std::string("AIRT"), 2.0f));
        p.floats.push_back(std::make_pair(std::string("SITT"), 0.0f));
        p.ints.push_back(std::make_pair(std::string("ISHT"), 1));
        p.threads.push_back(std::vector<Action>(1, pska(0, "ANIM")));
        p.threads.push_back(std::vector<Action>(1, grlb(0, 1, "HPNT", "GRAV", "AIRT", "SITT", "ISHT", 0, 0, "AMSG")));
        Script s;
        makeScript(s, p, actors);
        GrenadeLobAction *const g = actionAt<GrenadeLobAction>(s, 1, 0);
        PlaySkeletalAnimationAction *const animation = actionAt<PlaySkeletalAnimationAction>(s, 0, 0);
        CHECK(g != nullptr && animation != nullptr);
        if (!g || !animation)
            return;

        // 1. the notification of the throw animation; no channel yet: wait
        CHECK(g->update(0.1f, *s.script) && g->getState() == GrenadeLobAction::S_setupNotification);
        CHECK(std::strcmp(g->getThrowAnimationMessageName().getString(), "throw") == 0);
        CallbackAnimationNotification *const notification = animation->fetchNotification();
        CHECK(notification && notification->getCallbackCount() >= 1);
        notification->setChannelCountForTesting(1);
        // 2. the animation runs: wait for its "throw" message
        CHECK(g->update(0.1f, *s.script) && g->getState() == GrenadeLobAction::S_waitingForAnimation);
        CHECK(g->update(0.1f, *s.script) && g->getState() == GrenadeLobAction::S_waitingForAnimation);
        notification->handleAnimationMessage(1, CrcLowerString("throw"), 0.0f);        // another channel: ignored
        CHECK(!g->hasReceivedThrowMessage());
        notification->handleAnimationMessage(0, CrcLowerString("throw"), 0.0f);
        CHECK(g->hasReceivedThrowMessage());
        // 3. the grenade leaves the hand
        CHECK(g->update(0.0f, *s.script) && g->getState() == GrenadeLobAction::S_lobbing);
        CHECK(appearance->findAttachedObject(PersistentCrcString("hold_r", true)) == nullptr);
        CHECK(g->getGrenade() == grenade && g->getShowGrenadeDuringFlight() && grenade->isInWorld());
        CHECK(g->getExplodeEffectName() && std::strcmp(g->getExplodeEffectName()->getString(), "clienteffect/w20_grenade.cef") == 0);
        CHECK(g->getGrenadePitchSpeed() >= GrenadeLobAction::getMinPitchSpeed() && g->getGrenadePitchSpeed() < GrenadeLobAction::getMaxPitchSpeed());
        CHECK(g->getGrenadeYawSpeed() >= GrenadeLobAction::getMinYawSpeed() && g->getGrenadeYawSpeed() < GrenadeLobAction::getMaxYawSpeed());
        // the start: hold_r of the synthetic skeleton (0.5, 1, 0); the destination: within half a metre of the defender, dropped a kilometre (the world has no ground)
        CHECK(sameVector(grenade->getPosition_w(), Vector(0.5f, 1.0f, 0.0f)));
        CHECK(g->getYStartPosition() == 1.0f);
        const Vector destination = g->getGrenadeDestination();
        const float offsetX = destination.x - 0.0f, offsetZ = destination.z - 10.0f;
        CHECKF(std::sqrt(offsetX * offsetX + offsetZ * offsetZ) <= 0.5f + 1.0e-6f, "offset %g %g", offsetX, offsetZ);
        CHECK(destination.y == -999.0f);                                             // (0 + 1) - 1000
        CHECK(g->getGrenadeDestinationCell() == defender->getParentCell());
        // the parabola: x / z per second, y0 = dy / T - T * a / 2 = -1000 / 2 + 10 = -490
        const float vx = static_cast<float>(0.5 * static_cast<float>(destination.x - 0.5));
        const float vz = static_cast<float>(0.5 * static_cast<float>(destination.z - 0.0));
        CHECK(g->getXzVelocity().x == vx && g->getXzVelocity().y == 0.0f && g->getXzVelocity().z == vz);
        CHECK(g->getYStartVelocity() == -490.0f);
        // 4. flight: 0.75 s steps
        CHECK(g->update(0.75f, *s.script));
        {
            const Vector at = grenade->getPosition_w();
            const float height = static_cast<float>(((-10.0 * 0.75) + -980.0) * 0.75 * 0.5);
            CHECK(at.y == static_cast<float>(height + 1.0) && at.x == static_cast<float>(0.5 + static_cast<float>(0.75 * vx)));
            CHECK(!sameTransform(grenade->getTransform_o2p(), Transform()) || g->getGrenadePitchSpeed() == 0.0f);   // it spins
        }
        CHECK(g->update(0.75f, *s.script) && g->getState() == GrenadeLobAction::S_lobbing);
        // the last 0.5 s of the 2 s flight in a 0.75 s frame: landed -- put on the destination, then moved one more step (retail quirk)
        CHECK(g->update(0.75f, *s.script) && g->getState() == GrenadeLobAction::S_landed);
        CHECK(g->getAccumulatedFlyTime() == 2.0f);
        {
            const Vector at = grenade->getPosition_w();
            CHECKF(at.x == static_cast<float>(destination.x + static_cast<float>(0.5 * vx)), "landed x %.9g vs destination %.9g", at.x, destination.x);
            CHECK(at.y == -999.0f);
        }
        // 5. the explosion where it landed (in the destination cell's space: the world cell, so the destination itself); the grenade is killed
        const int managed = ClientEffectManager::getManagedParticleSystemCount();
        CHECK(!g->update(0.1f, *s.script));
        CHECK(g->isGrenadeDeleted());
        CHECKF(ClientEffectManager::getManagedParticleSystemCount() == managed + 1, "%d particle systems (before %d)", ClientEffectManager::getManagedParticleSystemCount(), managed);
        if (ClientEffectManager::getManagedParticleSystemCount() == managed + 1)
            CHECK(sameVector(ClientEffectManager::getManagedParticleSystemObject(managed)->getPosition_w(), destination));
        ClientEffectManager::sendHeartbeat(1.0e6f);
        notification->release();
        delete grenade;
        CHECK(grenadeWatcher.getPointer() == nullptr);

        // cleanup before the throw: the grenade still on the hand is detached and deleted
        {
            Object *const second = new Object();
            second->setAppearance(new TestAppearance(Vector(0.0f, 0.0f, 0.0f), 0.1f));
            appearance->attach(second, PersistentCrcString("hold_r", true));
            Watcher<Object> secondWatcher(second);
            Script s2;
            makeScript(s2, p, actors);
            GrenadeLobAction *const g2 = actionAt<GrenadeLobAction>(s2, 1, 0);
            CHECK(g2 && g2->update(0.1f, *s2.script));
            if (g2)
                g2->cleanup(*s2.script);
            CHECK(secondWatcher.getPointer() == nullptr && g2 && g2->isGrenadeDeleted());
            CHECK(appearance->findAttachedObject(PersistentCrcString("hold_r", true)) == nullptr);
        }
        // the throw animation thread / message variable missing: the action ends
        {
            Pst q = p;
            q.threads[1] = std::vector<Action>(1, grlb(0, 1, "HPNT", "GRAV", "AIRT", "SITT", "ISHT", 0, 0, "NONE"));
            Script s3;
            makeScript(s3, q, actors);
            GrenadeLobAction *const g3 = actionAt<GrenadeLobAction>(s3, 1, 0);
            CHECK(g3 && !g3->update(0.1f, *s3.script));
            q.threads[1] = std::vector<Action>(1, grlb(0, 1, "HPNT", "GRAV", "AIRT", "SITT", "ISHT", 1, 0, "AMSG"));   // thread 1 action 0 is the GRLB itself
            Script s4;
            makeScript(s4, q, actors);
            GrenadeLobAction *const g4 = actionAt<GrenadeLobAction>(s4, 1, 0);
            CHECK(g4 && !g4->update(0.1f, *s4.script));
        }
        delete attacker;
        delete defender;
    }

    // ================================================================================================================================================================================
    void testTrails()
    {
        std::printf("-- StartTrailsAction and StopTrails\n");
        Object *const actor = makeObject(Vector(0.0f, 0.0f, 0.0f));
        TestAppearance *const appearance = new TestAppearance(Vector(0.0f, 1.0f, 0.0f), 1.0f);
        appearance->addHardpoint("tr1s", Transform());
        appearance->addHardpoint("tr1e", Transform());
        appearance->addHardpoint("tr2s", Transform());       // the second weapon trail has no end: a one point swoosh
        actor->setAppearance(appearance);
        std::vector<Object *> actors;
        actors.push_back(actor);
        actors.push_back(actor);

        // bits 0 (left ankle), 3 (right hand) and 4 (the weapon) -> 2 + 2 trails; then the StopTrails thread
        Pst p;
        p.ints.push_back(std::make_pair(std::string("TRBF"), 0x19));
        p.threads.push_back(std::vector<Action>(1, tstr(0, "TRBF", "SWSH")));
        p.threads.push_back(std::vector<Action>(1, tstp(0, 0)));
        Script s;
        makeScript(s, p, actors);
        StartTrailsAction *const t = actionAt<StartTrailsAction>(s, 0, 0);
        CHECK(t != nullptr);
        if (!t)
            return;
        const int children = actor->getNumberOfChildObjects();
        CHECK(!t->update(0.1f, *s.script));                                       // starts the trails and is done
        CHECK(t->hasTrailList() && t->getTrailCount() == 4);
        CHECK(actor->getNumberOfChildObjects() == children + 4);
        for (int i = 0; i < t->getTrailCount(); ++i)
        {
            Object *const trail = t->getTrailObject(i);
            SwooshAppearance *const swoosh = trail ? SwooshAppearance::asSwooshAppearance(trail->getAppearance()) : nullptr;
            CHECKF(swoosh != nullptr, "trail %d", i);
            CHECK(trail && trail->getAttachedTo() == actor);
        }
        // the StopTrails template of the same script stops them (GamePlaybackServices::stopTrails ->)
        CHECK(!s.script->getAction(1, 0)->update(0.1f, *s.script));
        CHECK(!t->hasTrailList() && t->getTrailCount() == 0);

        // no bits: nothing; forceTrailsOnAllActions: every trail the actor can carry (four body hardpoints + two weapon trails)
        {
            Pst q;
            q.threads.push_back(std::vector<Action>(1, tstr(0, "TRBF", "SWSH")));
            Script s2;
            makeScript(s2, q, actors);
            StartTrailsAction *const t2 = actionAt<StartTrailsAction>(s2, 0, 0);
            CHECK(t2 && !t2->update(0.1f, *s2.script) && !t2->hasTrailList());
            ConfigClientGame::setForceTrailsOnAllActions(true);
            Script s3;
            makeScript(s3, q, actors);
            StartTrailsAction *const t3 = actionAt<StartTrailsAction>(s3, 0, 0);
            CHECK(t3 && !t3->update(0.1f, *s3.script) && t3->hasTrailList() && t3->getTrailCount() == 6);
            ConfigClientGame::setForceTrailsOnAllActions(false);
        }
        delete actor;
    }
}

static int runAll();

static LONG WINAPI crashFilter(EXCEPTION_POINTERS *info)
{
    std::printf("CRASH exception %08lx at %p\n", info->ExceptionRecord->ExceptionCode, info->ExceptionRecord->ExceptionAddress);
    std::fflush(stdout);
    TerminateProcess(GetCurrentProcess(), 9u);
    return EXCEPTION_EXECUTE_HANDLER;
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    SetUnhandledExceptionFilter(crashFilter);
    std::set_terminate([]() { std::printf("TERMINATE (uncaught exception / abort)\n"); std::fflush(stdout); TerminateProcess(GetCurrentProcess(), 8u); });
    try
    {
        return runAll();
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION: %s\n", e.what());
    }
    std::fflush(stdout);
    TerminateProcess(GetCurrentProcess(), 1u);
    return 1;
}

static int runAll()
{
    FoundationDebug::setReportSink(&sink);
    FoundationDebug::setThrowOnFatal(true);
    std::printf("setup\n");
    PerThreadData::install();
    Random::install(1);
    PersistentCrcString::install();
    CrcLowerString::install();
    CompressedQuaternion::install();
    Transform::install();
    Transform::useSseMultiply(false);
    ExtentList::install();
    MemoryBlockManager::install(false);
    StubGraphicsApi::install();
    ObjectExternals::resetHooks();
    ObjectExternals::hooks().alterSchedulerSchedule = [](Object *) {};
    ObjectExternals::hooks().alterSchedulerRemoveObject = [](Object *) {};
    ObjectExternals::hooks().cellPropertyGetOwner = [](const CellProperty *cell) { return &const_cast<CellProperty *>(cell)->getOwner(); };
    ObjectExternals::hooks().getWorldCellProperty = &CellProperty::getWorldCellProperty;
    Object::install(true);
    CellProperty::install();
    MemoryBlockManagedObject::install();
    HardpointObject::install();
    TimerObject::install();
    ClientWorld::install(&ClientWorld::defaultCollisionDetectionFunction);
    ConfigClientGame::installDefaults();
    std::printf("setup: objects\n");

    // the synthetic skeleton (appearance_unit_test's setup)
    registerSyntheticSkeleton();
    SkelIff::setFileReader(&mapReader);
    static AppearanceTemplateList::FileProvider provider;
    provider.exists = &mapExists;
    provider.readFile = &mapReader;
    provider.isLoggingFiles = nullptr;
    provider.touchFile = nullptr;
    AppearanceTemplateList::setFileProvider(&provider);
    AppearanceTemplateList::install(false, false);
    Appearance::install();
    SetupClientSkeletalAnimation::Data skeletalData;
    SetupClientSkeletalAnimation::install(skeletalData);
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
    std::printf("setup: skeletal\n");

    // the swoosh tables (empty) for SwooshAppearanceTemplate::install
    static CmTables::MapProvider tables;
    {
        std::vector<std::string> cols, types;
        cols.push_back("ObjectTemplateName"); cols.push_back("SwooshName"); cols.push_back("UseObjectHue");
        types.push_back("s"); types.push_back("s"); types.push_back("i");
        tables.files["datatables/weapon/swoosh.iff"] = CmTables::simpleTable(cols, types, std::vector<std::vector<std::string> >());
        std::vector<std::string> hueCols, hueTypes;
        hueCols.push_back("HueMin"); hueCols.push_back("HueMax"); hueCols.push_back("Red"); hueCols.push_back("Green"); hueCols.push_back("Blue");
        hueTypes.push_back("f"); hueTypes.push_back("f"); hueTypes.push_back("i"); hueTypes.push_back("i"); hueTypes.push_back("i");
        tables.files["datatables/weapon/swoosh_hue.iff"] = CmTables::simpleTable(hueCols, hueTypes, std::vector<std::vector<std::string> >());
    }
    IffSource::setProvider(&tables);
    DataTableManager::install(false);   // the data table cell pools
    SwooshAppearance::install();
    SwooshAppearanceTemplate::install();
    std::printf("setup: swoosh\n");

    // the playback scripts, the client effects
    LooseFiles files("swg_w20_01_actions_test");
    files.write("clienteffect/w20_grenade.cef", buildCef("appearance/pt_w20_grenade.prt", 2.0f));
    SetupClientAnimation::install(nullptr, &files.vfs());
    SetupClientGamePlayback::install(false);
    AnimationNotification::install();
    CallbackAnimationNotification::install();
    SkeletalAnimation::install(15);
    ClientEffectTemplateList::setFileSystem(&files.vfs());
    ClientEffectTemplateList::install();
    ClientEffectManager::install();
    ClientEffectExternals::resetHooks();
    ClientEffectExternals::hooks().fetchAppearanceTemplate = &fetchApp;
    ClientEffectExternals::hooks().releaseAppearanceTemplate = &releaseApp;
    ClientEffectExternals::hooks().fetchSoundTemplate = &fetchSnd;
    ClientEffectExternals::hooks().releaseSoundTemplate = &releaseSnd;
    ClientEffectExternals::hooks().getEffectForEvent = &effectForEvent;
    CombatActionBindings::install();
    std::printf("setup: done\n");

    testBindings();
    testWaitForBolt();
    testFaceTarget();
    testChangeScale();
    testHomingTarget();
    testArcTarget();
    testAlignToHardpoint();
    testGrenadeLob();
    testTrails();

    std::printf("w20_01_actions_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    std::fflush(stdout);
    TerminateProcess(GetCurrentProcess(), TestHarness::failures() == 0 ? 0u : 1u);
    return TestHarness::failures() == 0 ? 0 : 1;
}
