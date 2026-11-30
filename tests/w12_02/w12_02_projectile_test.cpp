// w12_02_projectile_test -- Projectile / NonTrackingProjectile / TrackingProjectile on real sharedObject Objects, the real
// ProjectileDynamics, ClientWorld and ClientEffectManager.  The expected frame numbers and positions are hand-computed (see the comments of every scenario);
// the effects are real .cef files in a loose-file fixture, observed through the managed particle systems of ClientEffectManager.
#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "AlterResult.h"
#include "CellProperty.h"
#include "ClientEffect.h"
#include "ClientEffectExternals.h"
#include "ClientEffectManager.h"
#include "ClientEffectTemplate.h"
#include "ClientEffectTemplateList.h"
#include "ClientWorld.h"
#include "EffectTestSupport.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "HardpointObject.h"
#include "MemoryBlockManager.h"
#include "MemoryBlockManagedObject.h"
#include "NonTrackingProjectile.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "ProjectileDynamics.h"
#include "Random.h"
#include "TestHarness.h"
#include "TrackingProjectile.h"
#include "Transform.h"

#include <windows.h>
#include <cmath>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace
{
    // ---- fake asset lists (one real AppearanceTemplate per name) ----------------------------------------------------------------------------------------------------------------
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

    void installFakes()
    {
        ClientEffectExternals::resetHooks();
        ClientEffectExternals::Hooks &h = ClientEffectExternals::hooks();
        h.fetchAppearanceTemplate = &fetchApp;
        h.releaseAppearanceTemplate = &releaseApp;
        h.fetchSoundTemplate = &fetchSnd;
        h.releaseSoundTemplate = &releaseSnd;
    }

    struct CpapSpec { const char *name; float time; };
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

    LooseFiles *g_files = nullptr;

    const ClientEffectTemplate *effect(const char *cef)
    {
        return ClientEffectTemplateList::fetch(CrcLowerString(cef));
    }

    // the managed particle systems of ClientEffectManager are the observable result of an effect; their `time` identifies the effect (every cef uses its own time)
    std::vector<float> g_seenTimes;
    int managedCount() { return ClientEffectManager::getManagedParticleSystemCount(); }
    Vector managedPosition(int index) { return ClientEffectManager::getManagedParticleSystemObject(index)->getTransform_o2w().getPosition_p(); }

    // the particle objects live in the world with a fixed life time: drop everything that was played so far
    void clearManager() { ClientEffectManager::sendHeartbeat(1.0e6f); }

    const AppearanceTemplate *projectileAppearance()
    {
        static AppearanceTemplate *t = nullptr;
        if (!t) { t = new AppearanceTemplate("appearance/projectile_bolt.apt"); t->incrementReference(); }
        return t;
    }

    bool near3(const Vector &a, float x, float y, float z, float epsilon = 1.0e-3f)
    {
        return std::fabs(a.x - x) <= epsilon && std::fabs(a.y - y) <= epsilon && std::fabs(a.z - z) <= epsilon;
    }

    // setFacing
    void testSetFacing()
    {
        std::printf("-- Projectile::setFacing\n");
        const ClientEffectTemplate *const none[NonTrackingProjectile::cms_effectCount] = { nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr };
        NonTrackingProjectile *const p = new NonTrackingProjectile(projectileAppearance(), nullptr, nullptr, none);
        p->setFacing(CellProperty::getWorldCellProperty(), Vector(1.0f, 2.0f, 3.0f), Vector(1.0f, 2.0f, 13.0f));
        CHECK(near3(p->getPosition_p(), 1.0f, 2.0f, 3.0f, 0.0f));
        CHECK(p->getParentCell() == CellProperty::getWorldCellProperty());
        CHECK(near3(p->getObjectFrameK_w(), 0.0f, 0.0f, 1.0f));

        // a diagonal heading: the object frame k axis is the normalised direction to the end position (3,0,4) -> (0.6,0,0.8)
        p->setFacing(CellProperty::getWorldCellProperty(), Vector(0.0f, 0.0f, 0.0f), Vector(3.0f, 0.0f, 4.0f));
        CHECK(near3(p->getObjectFrameK_w(), 0.6f, 0.0f, 0.8f));
        CHECK(near3(p->getPosition_p(), 0.0f, 0.0f, 0.0f, 0.0f));

        // setSpeed: the dynamics velocity is the k axis times the speed
        p->setSpeed(10.0f);
        CHECK_EQ(p->getSpeed(), 10.0f);
        delete p;
    }

    // TrackingProjectile -
    // Scenario: the projectile starts at the origin, flies +z at 16 m/s, the target stands at (0,0,40) (a plain Object: no appearance, so its position is the aim point), dt = 0.25 (exact in
    // binary, 4 m per frame).  Frame k (0-based) starts at z = 4k: distanceToHit = (40 - 4k) - 2; after the move 4 m were flown; the hit test is distanceToHit - 4 <= 0, i.e. 34 - 4k <= 0,
    // i.e. k >= 8.5 -> the first frame is k = 9 (z = 36 before, 40 after): alter call number 10 kills the projectile and plays the "other" hit effect at its own position (0,0,40).
    void testTrackingProjectile()
    {
        std::printf("-- TrackingProjectile::alter\n");
        clearManager();
        const ClientEffectTemplate *const fire = effect("clienteffect/fire.cef");                 // time 1.5
        const ClientEffectTemplate *const nothing = effect("clienteffect/nothing.cef");           // time 2.5
        const ClientEffectTemplate *const hitOther = effect("clienteffect/hit_other.cef");        // time 3.5
        const ClientEffectTemplate *const hitCreature = effect("clienteffect/hit_creature.cef");  // time 4.5
        const ClientEffectTemplate *const hitEffects[TrackingProjectile::cms_effectCount] = { hitCreature, nullptr, nullptr, nullptr, hitOther };
        CHECK(fire && nothing && hitOther && hitCreature);

        Object target;
        target.setPosition_p(Vector(0.0f, 0.0f, 40.0f));
        TrackingProjectile *const p = new TrackingProjectile(projectileAppearance(), fire, nothing, hitEffects);
        p->setFacing(CellProperty::getWorldCellProperty(), Vector(0.0f, 0.0f, 0.0f), Vector(0.0f, 0.0f, 40.0f));
        p->setSpeed(16.0f);
        p->setExpirationTime(100.0f);
        p->setTarget(&target);
        CHECK(p->getTarget() == &target);

        const int before = managedCount();
        int killedAt = -1;
        for (int call = 0; call < 40 && killedAt < 0; ++call)
        {
            const float result = p->alter(0.25f);
            if (call == 0)
            {
                // the fire effect plays on the first alter, at the projectile's position
                CHECK_EQ(managedCount(), before + 1);
                CHECK(managedCount() > before && ClientEffectManager::getManagedParticleSystemTime(before) == 1.5f);
            }
            if (result == AlterResult::cms_kill)
                killedAt = call;
            else
            {
                CHECK_EQ(result, 0.0f);
                // positions on the way: 4 m per frame along +z
                CHECK(near3(p->getPosition_p(), 0.0f, 0.0f, 4.0f * static_cast<float>(call + 1), 1.0e-3f));
            }
        }
        CHECK_EQ(killedAt, 9);
        // the fire effect and the hit effect (the "other" slot, time 3.5) at the projectile position (0, 0, 40)
        CHECK_EQ(managedCount(), before + 2);
        if (managedCount() == before + 2)
        {
            CHECK(ClientEffectManager::getManagedParticleSystemTime(before + 1) == 3.5f);
            CHECK(near3(managedPosition(before + 1), 0.0f, 0.0f, 40.0f));
        }
        delete p;

        // a target that is gone kills the projectile at once (the watcher is empty)
        TrackingProjectile *const q = new TrackingProjectile(projectileAppearance(), nullptr, nullptr, hitEffects);
        q->setFacing(CellProperty::getWorldCellProperty(), Vector::zero, Vector(0.0f, 0.0f, 1.0f));
        CHECK_EQ(q->alter(0.25f), AlterResult::cms_kill);
        delete q;
        clearManager();
    }

    // NonTrackingProjectile -
    // Scenario 1: no collision (the world is empty): the travel distance stays at 128 and the projectile dies when it has flown it: 4 m per frame, 128 - 4(k+1) <= 0 -> k = 31, alter call 32.
    // No miss effect plays for a projectile that hit nothing (the hit cell object is empty).
    void testNonTrackingFlight()
    {
        std::printf("-- NonTrackingProjectile::alter: flight of 128 m\n");
        clearManager();
        const ClientEffectTemplate *const fire = effect("clienteffect/fire.cef");
        const ClientEffectTemplate *const missOther = effect("clienteffect/miss_other.cef");       // time 5.5
        const ClientEffectTemplate *const missEffects[NonTrackingProjectile::cms_effectCount] = { nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, missOther };
        NonTrackingProjectile *const p = new NonTrackingProjectile(projectileAppearance(), fire, nullptr, missEffects);
        p->setFacing(CellProperty::getWorldCellProperty(), Vector(0.0f, 1.0f, 0.0f), Vector(0.0f, 1.0f, 100.0f));
        p->setSpeed(16.0f);
        p->setExpirationTime(100.0f);
        const int before = managedCount();
        int killedAt = -1;
        for (int call = 0; call < 60 && killedAt < 0; ++call)
        {
            const float result = p->alter(0.25f);
            if (result == AlterResult::cms_kill)
                killedAt = call;
            else
                CHECK_EQ(result, 0.0f);
            if (call == 0)
            {
                CHECK(!p->getNeedsCollision());                        // the ray was cast on the first frame
                CHECK_EQ(p->getHitType(), static_cast<int>(NonTrackingProjectile::HT_other));
            }
        }
        CHECK_EQ(killedAt, 31);
        CHECK(near3(p->getPosition_p(), 0.0f, 1.0f, 128.0f, 1.0e-2f));
        CHECK_EQ(managedCount(), before + 1);                          // the fire effect only
        delete p;
        clearManager();
    }

    // Scenario 2: the expiration time (2 s = 8 frames of 0.25 s, counted from the second alter on) ends the flight first: alter call 9 (k = 8) kills it and plays the "missHitNothing" effect at the
    // position of the projectile before that frame's move: z = 4 * 8 = 32.
    void testNonTrackingExpiry()
    {
        std::printf("-- Projectile::alter: expiration time\n");
        clearManager();
        const ClientEffectTemplate *const nothing = effect("clienteffect/nothing.cef");           // time 2.5
        const ClientEffectTemplate *const none[NonTrackingProjectile::cms_effectCount] = { nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr };
        NonTrackingProjectile *const p = new NonTrackingProjectile(projectileAppearance(), nullptr, nothing, none);
        p->setFacing(CellProperty::getWorldCellProperty(), Vector::zero, Vector(0.0f, 0.0f, 50.0f));
        p->setSpeed(16.0f);
        p->setExpirationTime(2.0f);
        const int before = managedCount();
        int killedAt = -1;
        for (int call = 0; call < 40 && killedAt < 0; ++call)
            if (p->alter(0.25f) == AlterResult::cms_kill)
                killedAt = call;
        CHECK_EQ(killedAt, 8);
        CHECK_EQ(managedCount(), before + 1);
        if (managedCount() == before + 1)
        {
            CHECK(ClientEffectManager::getManagedParticleSystemTime(before) == 2.5f);
            CHECK(near3(managedPosition(before), 0.0f, 0.0f, 32.0f));
        }
        CHECK_EQ(p->getElapsedTime(), 0.0f);                          // the timer is reset when it fires
        delete p;
        clearManager();
    }

    // reference counts of the effect templates: the constructor fetches every non-null template, the destructor releases it
    void testEffectReferences()
    {
        std::printf("-- effect template references\n");
        const ClientEffectTemplate *const e = effect("clienteffect/fire.cef");
        const ClientEffectTemplate *const m = effect("clienteffect/nothing.cef");
        const int eBefore = e->getReferenceCount();
        const int mBefore = m->getReferenceCount();
        const ClientEffectTemplate *const miss[NonTrackingProjectile::cms_effectCount] = { e, nullptr, nullptr, e, nullptr, nullptr, nullptr };
        NonTrackingProjectile *const p = new NonTrackingProjectile(projectileAppearance(), e, m, miss);
        CHECK_EQ(e->getReferenceCount(), eBefore + 3);       // fire + two miss slots
        CHECK_EQ(m->getReferenceCount(), mBefore + 1);
        delete p;
        CHECK_EQ(e->getReferenceCount(), eBefore);
        CHECK_EQ(m->getReferenceCount(), mBefore);
        const ClientEffectTemplate *const hits[TrackingProjectile::cms_effectCount] = { e, e, e, e, e };
        TrackingProjectile *const t = new TrackingProjectile(projectileAppearance(), e, nullptr, hits);
        CHECK_EQ(e->getReferenceCount(), eBefore + 6);
        delete t;
        CHECK_EQ(e->getReferenceCount(), eBefore);
        e->release();
        m->release();
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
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
    MemoryBlockManagedObject::install();
    HardpointObject::install();
    ProjectileDynamics::install();
    Random::install(1);
    ClientWorld::install(&ClientWorld::defaultCollisionDetectionFunction);

    LooseFiles files("swg_w12_02_projectile_test");
    g_files = &files;
    files.write("clienteffect/fire.cef", buildCef("appearance/pt_fire.prt", 1.5f));
    files.write("clienteffect/nothing.cef", buildCef("appearance/pt_nothing.prt", 2.5f));
    files.write("clienteffect/hit_other.cef", buildCef("appearance/pt_hit_other.prt", 3.5f));
    files.write("clienteffect/hit_creature.cef", buildCef("appearance/pt_hit_creature.prt", 4.5f));
    files.write("clienteffect/miss_other.cef", buildCef("appearance/pt_miss_other.prt", 5.5f));
    ClientEffectTemplateList::setFileSystem(&files.vfs());
    ClientEffectTemplateList::install();
    ClientEffectManager::install();
    installFakes();

    testSetFacing();
    testTrackingProjectile();
    testNonTrackingFlight();
    testNonTrackingExpiry();
    testEffectReferences();

    std::printf("w12_02_projectile_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    std::fflush(stdout);
    TerminateProcess(GetCurrentProcess(), TestHarness::failures() == 0 ? 0u : 1u);
    return TestHarness::failures() == 0 ? 0 : 1;
}
