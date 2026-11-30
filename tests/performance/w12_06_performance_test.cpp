// w12_06_performance_test -- PlayerMusicManager::Musician / ParticleSystem and the band logic of PlayerMusicManager (alter, queueFlourish,
// startPerformance, stopPerformance, checkStatus, startMusic, nextFrame) on real CreatureObjects, real particle effect
// appearances and the song / particle tables built as DTII data tables, with a recording clientAudio.
//
// Expectations are derived from the behaviour of the original client, never from the code under test:
//   * the song of a performance type t is row t - 1 of the "music" rows of datatables/performance/performance.iff;
//   * a listener hears the performers of its listen target's group whose performance type is a song; the others get the "not listening" particles;
//   * the band starts two seconds after the first alter (a silent sound on the player, the intro of every performer), then each end of sample
//     is the next frame (main loop, flourish i, pause, outro);
//   * the flourish effect set depends on the musician's "healing_music_ability" (below 50 low, below 100 medium, else high).
#include "PerformanceTestSupport.h"

#include "CreatureBuildingExternals.h"
#include "MusicExternals.h"
#include "ParticleAttachment.h"
#include "ParticleEffectAppearance.h"
#include "ParticleEffectAppearanceTemplate.h"
#include "ParticleEmitter.h"
#include "ParticleEmitterGroup.h"
#include "ParticleManager.h"
#include "ParticleMesh.h"
#include "ParticleQuad.h"
#include "DataTableManager.h"
#include "PerformanceExternals.h"
#include "PlayerMusicManager.h"
#include "PlayerMusicManagerMusician.h"
#include "PerformanceTimer.h"
#include "PlayerMusicManagerPerformance.h"
#include "Object.h"
#include "Random.h"
#include "CrcStrings.h"
#include "ExitChain.h"
#include "MemoryBlockManagedObject.h"

#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace PerfTest;

namespace
{
    const int64_t kPlayer = 1000, kA = 1001, kB = 1002, kC = 1003;

    void startPerformanceHook(CreatureObject &c) { PlayerMusicManager::startPerformance(c); }
    void stopPerformanceHook(CreatureObject &c) { PlayerMusicManager::stopPerformance(c); }
    void queueFlourishHook(Object &creature, int flourish)
    {
        ClientObject *const co = creature.asClientObject();
        PlayerMusicManager::queueFlourish(co ? co->asCreatureObject() : 0, flourish);
    }

    void setUp()
    {
        rec().clear();
        actions().clear();
        createdEffects().clear();
        installRecorders();
        CreatureBuildingExternals::resetHooks();
        CreatureBuildingExternals::hooks().startPerformance = &startPerformanceHook;
        CreatureBuildingExternals::hooks().stopPerformance = &stopPerformanceHook;
        CreatureBuildingExternals::hooks().queueFlourish = &queueFlourishHook;
        MusicExternals::setPreloadPlayerMusicManager(false);
        PlayerMusicManager::install();
        PlayerMusicManagerPerformance::install();
    }

    void tearDown()
    {
        playerCreature() = 0;
        PlayerMusicManager::remove();
    }

    // the sample of a sound ended (clientAudio calls the end of sample callback registered for it)
    void endOfSample(int soundId)
    {
        void (*const callback)() = rec().endCallbacks[soundId];
        CHECK(callback != 0);
        if (callback)
            callback();
    }

    // the tables
    void testTables()
    {
        std::printf("-- tables\n");
        setUp();
        CHECK_EQ(PlayerMusicManager::getNumberOfSongs(), 2);                       // the row of another performance type is not a song
        CHECK_EQ(PlayerMusicManager::getInstrumentId(1), 7);
        CHECK_EQ(PlayerMusicManager::getInstrumentId(2), 0);
        CHECK(PlayerMusicManager::getIntroSoundPath(0) == "snd/s1_intro");
        CHECK(PlayerMusicManager::getIntroSoundPath(1) == "snd/s3_intro");        // song index 1 = the third row
        CHECK(PlayerMusicManager::getFlourishSoundPath(0, 3) == "snd/s1_f3");
        CHECK(PlayerMusicManager::getMusicParticleSystemPath(PlayerMusicManager::PT_musicPaused) == "fx/paused.prt");
        tearDown();
    }

    // the not-listening particles
    void testStartStopPerformance()
    {
        std::printf("-- startPerformance / stopPerformance\n");
        setUp();
        Creature a = makeCreature(kA), b = makeCreature(kB);

        // a performance type that is not a song: nothing
        CreatureObjectTestAccess::setPerformanceType(*b.creature, 5);
        CHECK(PlayerMusicManagerPerformance::findPerformanceParticleSystem(b.creature) == 0);
        CHECK_EQ(PlayerMusicManagerPerformance::getState().performanceParticleSystemCount, 0);

        // a song: the "playing but not listened to" effect, which cannot be deleted while the performance lasts
        CreatureObjectTestAccess::setPerformanceType(*a.creature, 1);
        const PlayerMusicManager::ParticleSystem *ps = PlayerMusicManagerPerformance::findPerformanceParticleSystem(a.creature);
        CHECK(ps != 0);
        if (ps)
        {
            CHECK(ps->isEnabled());
            CHECK(ps->getParticleSystemPath() == "fx/notlistening.prt");
            CHECK(!ps->isAllowDelete());
            CHECK(!ps->isDeletable());
            CHECK(ps->getParticleObject() != 0);
        }
        CHECK(createdEffects().size() == 1);

        // the same performance type again does not make a second effect
        CreatureObjectTestAccess::setPerformanceType(*a.creature, 2);
        CHECK_EQ(PlayerMusicManagerPerformance::getState().performanceParticleSystemCount, 1);

        // the performance ends: the effect is switched off and may be deleted; the next alter deletes it
        CreatureObjectTestAccess::setPerformanceType(*a.creature, 0);
        ps = PlayerMusicManagerPerformance::findPerformanceParticleSystem(a.creature);
        CHECK(ps != 0);
        if (ps)
        {
            CHECK(!ps->isEnabled());
            CHECK(ps->isAllowDelete());
            CHECK(ps->isDeletable());
        }
        PlayerMusicManager::alter(0.1f);
        CHECK_EQ(PlayerMusicManagerPerformance::getState().performanceParticleSystemCount, 0);

        destroy(a);
        destroy(b);
        tearDown();
    }

    // the band
    void testBandLifecycle()
    {
        std::printf("-- band lifecycle: start, main loop, flourish, pause, outro, stop\n");
        setUp();
        Creature p = makeCreature(kPlayer), a = makeCreature(kA);
        playerCreature() = p.creature;
        CreatureObjectTestAccess::setSkillMod(*a.creature, "healing_music_ability", 30, 5);
        CreatureObjectTestAccess::setPerformanceType(*a.creature, 1);

        // the player does not listen to anybody yet
        CHECK_EQ(PlayerMusicManagerPerformance::getState().musicianCount, 0);

        // listening to the musician (a creature without a group is its own group)
        CreatureObjectTestAccess::setListenTarget(*p.creature, a.id());
        PlayerMusicManager::checkStatus(p.creature);
        CHECK_EQ(PlayerMusicManagerPerformance::getState().musicianCount, 1);
        const PlayerMusicManager::Musician *musician = PlayerMusicManagerPerformance::findMusician(a.creature);
        CHECK(musician != 0);
        CHECK(!PlayerMusicManagerPerformance::findPerformanceParticleSystem(a.creature)->isEnabled());   // we listen to him: no "not listening" effect
        CHECK(musician && musician->isPerforming());
        CHECK(musician && musician->isStartingPerformance());                      // instrument 7, no effect yet
        CHECK(musician && !musician->isPlayingOutro());

        // two seconds to get the clients in sync: the first alters only count
        CHECK(PlayerMusicManagerPerformance::getState().sampleFinished);
        PlayerMusicManager::alter(1.0f);
        CHECK(rec().attaches().empty());
        CHECK(PlayerMusicManagerPerformance::getState().sampleFinished);
        CHECK(PlayerMusicManagerPerformance::getState().startPerformanceTimer == 1.0f);
        PlayerMusicManager::alter(1.5f);

        // the silent sound on the player, the intro on the musician, the end of sample callback
        std::vector<std::string> attaches = rec().attaches();
        CHECK_EQ(static_cast<int>(attaches.size()), 2);
        if (attaches.size() == 2)
        {
            CHECK(attaches[0] == "attach player_music/sound/no_sound.snd 1000");
            CHECK(attaches[1] == "attach snd/s1_intro 1001");
        }
        CHECK(rec().volume[1] == 0.0f);                                           // the silent sound
        CHECK(rec().count("stop 1") == 1);                                         // ... which is stopped again
        CHECK(rec().count("alter") == 2);
        CHECK(!PlayerMusicManagerPerformance::getState().sampleFinished);
        CHECK(rec().endCallbacks[2] != 0);
        CHECK(musician->isPlayingIntro());
        CHECK(musician->getParticleSystem1().isEnabled());
        CHECK(musician->getParticleSystem1().getParticleSystemPath() == "fx/entertaining.prt");
        CHECK(!musician->isStartingPerformance());                                // an effect plays now
        CHECK(rec().autoDelete[2]);

        // the intro ended: the main loop (effect is the same one, so it is only switched back on; volume untouched without a flourishing band mate)
        const size_t effectsBefore = createdEffects().size();
        endOfSample(2);
        CHECK(PlayerMusicManagerPerformance::getState().sampleFinished);
        rec().log.clear();
        PlayerMusicManager::alter(0.1f);
        attaches = rec().attaches();
        CHECK_EQ(static_cast<int>(attaches.size()), 2);
        if (attaches.size() == 2)
        {
            CHECK(attaches[0] == "attach player_music/sound/no_sound.snd 1000");
            CHECK(attaches[1] == "attach snd/s1_loop 1001");
        }
        CHECK(rec().count("stop 2") == 1);                                         // the intro sound is stopped (with auto delete)
        CHECK(!musician->isPlayingIntro());
        CHECK_EQ(musician->getConsecutiveFlourishes(), 1);
        CHECK(createdEffects().size() == effectsBefore);                           // the same effect: no new appearance
        CHECK(!rec().autoDelete[4]);                                               // the loop keeps playing until its sample ends
        CHECK_EQ(static_cast<int>(rec().volume.count(4)), 0);

        // a flourish: the effect set of the skill (30 + 5 = 35: low), the action of the flourish, the flourish sound
        queueFlourishHook(*a.creature, 3);
        CHECK_EQ(musician->getQueuedFlourishCount(), 1);
        CHECK(musician->isAboutToPerformFlourish());
        endOfSample(4);
        rec().log.clear();
        PlayerMusicManager::alter(0.1f);
        CHECK_EQ(musician->getQueuedFlourishCount(), 0);
        CHECK_EQ(musician->getConsecutiveFlourishes(), 2);
        CHECK_EQ(static_cast<int>(actions().size()), 1);
        if (actions().size() == 1)
            CHECK(actions()[0] == "1001 skill_action_3");
        attaches = rec().attaches();
        CHECK(!attaches.empty() && attaches.back() == "attach snd/s1_f3 1001");
        CHECK(createdEffects().back() == "fx/low1.prt");                           // flourish count 2 > index 1, not > index 3
        CHECK(musician->getParticleSystem2().isEnabled());
        CHECK(musician->getParticleSystem2().getParticleSystemPath() == "fx/low1.prt");
        CHECK(!musician->getParticleSystem1().isEnabled());                        // the previous effect was switched off

        // a pause: the paused effect and a silent main loop; the consecutive flourish count goes back
        queueFlourishHook(*a.creature, 0);
        endOfSample(rec().nextId - 1);
        rec().log.clear();
        PlayerMusicManager::alter(0.1f);
        CHECK_EQ(musician->getConsecutiveFlourishes(), 1);
        CHECK(musician->getParticleSystem1().isEnabled() ? musician->getParticleSystem1().getParticleSystemPath() == "fx/paused.prt"
                                                         : musician->getParticleSystem2().getParticleSystemPath() == "fx/paused.prt");
        attaches = rec().attaches();
        CHECK(!attaches.empty() && attaches.back() == "attach snd/s1_loop 1001");
        CHECK(rec().volume[rec().nextId - 1] == 0.0f);

        // the outro: the sound of the outro, nothing more is queued afterwards
        queueFlourishHook(*a.creature, -1);
        endOfSample(rec().nextId - 1);
        rec().log.clear();
        PlayerMusicManager::alter(0.1f);
        attaches = rec().attaches();
        CHECK(!attaches.empty() && attaches.back() == "attach snd/s1_outro 1001");
        CHECK(musician->isPlayingOutro());
        queueFlourishHook(*a.creature, 2);
        CHECK_EQ(musician->getQueuedFlourishCount(), 0);
        CHECK(rec().autoDelete[rec().nextId - 1]);

        // the performance ends: the player stops listening to the musician, who gets the "not listening" effect state of a finished performance
        CreatureObjectTestAccess::setPerformanceType(*a.creature, 0);
        CHECK_EQ(PlayerMusicManagerPerformance::getState().musicianCount, 0);
        CHECK(PlayerMusicManagerPerformance::getState().sampleFinished);
        const PlayerMusicManager::ParticleSystem *ps = PlayerMusicManagerPerformance::findPerformanceParticleSystem(a.creature);
        CHECK(ps != 0 && !ps->isEnabled() && ps->isAllowDelete());

        destroy(a);
        destroy(p);
        tearDown();
    }

    // the flourish effect sets by skill
    void testFlourishEffectSets()
    {
        std::printf("-- flourish effect sets\n");
        const int bases[] = {0, 49, 50, 99, 100, 300};
        const char *const expected[] = {"fx/low1.prt", "fx/low1.prt", "fx/medium1.prt", "fx/medium1.prt", "fx/high1.prt", "fx/high1.prt"};
        for (size_t i = 0; i < sizeof(bases) / sizeof(bases[0]); ++i)
        {
            setUp();
            Creature p = makeCreature(kPlayer), a = makeCreature(kA);
            playerCreature() = p.creature;
            // base + modifier: the sum decides
            CreatureObjectTestAccess::setSkillMod(*a.creature, "healing_music_ability", bases[i] - bases[i] / 2, bases[i] / 2);
            CreatureObjectTestAccess::setPerformanceType(*a.creature, 1);
            CreatureObjectTestAccess::setListenTarget(*p.creature, a.id());
            PlayerMusicManager::checkStatus(p.creature);
            PlayerMusicManager::alter(1.0f);
            PlayerMusicManager::alter(1.5f);                    // the band starts
            endOfSample(2);
            PlayerMusicManager::alter(0.1f);                    // main loop
            queueFlourishHook(*a.creature, 1);
            endOfSample(rec().nextId - 1);
            PlayerMusicManager::alter(0.1f);                    // flourish 1: the consecutive count is 2, the table has index 1 (and 3)
            CHECK(createdEffects().back() == expected[i]);
            destroy(a);
            destroy(p);
            tearDown();
        }
    }

    // a band of two with a musician without instrument: no start delay
    void testGroupBand()
    {
        std::printf("-- group listening, a band without a starting performer\n");
        setUp();
        Creature p = makeCreature(kPlayer), a = makeCreature(kA), b = makeCreature(kB), c = makeCreature(kC);
        playerCreature() = p.creature;
        const NetworkId group(5000);
        CreatureObjectTestAccess::setPerformanceType(*a.creature, 1);
        CreatureObjectTestAccess::setPerformanceType(*b.creature, 2);              // song index 1: instrument 0
        CreatureObjectTestAccess::setPerformanceType(*c.creature, 9);              // not a song
        CreatureObjectTestAccess::setGroup(*a.creature, group);
        CreatureObjectTestAccess::setGroup(*b.creature, group);
        CreatureObjectTestAccess::setGroup(*c.creature, group);

        std::set<CreatureObject *> members;
        CreatureObject::getGroupMembers(*a.creature, members);
        CHECK_EQ(static_cast<int>(members.size()), 3);
        CreatureObject::getGroupMembers(*p.creature, members);
        CHECK_EQ(static_cast<int>(members.size()), 1);                             // no group: the creature alone
        CHECK(members.count(p.creature) == 1);

        CreatureObjectTestAccess::setListenTarget(*p.creature, a.id());
        PlayerMusicManager::checkStatus(p.creature);
        CHECK_EQ(PlayerMusicManagerPerformance::getState().musicianCount, 2);      // C performs something that is no song
        CHECK(PlayerMusicManagerPerformance::findMusician(a.creature) != 0);
        CHECK(PlayerMusicManagerPerformance::findMusician(b.creature) != 0);
        CHECK(PlayerMusicManagerPerformance::findMusician(c.creature) == 0);
        CHECK_EQ(PlayerMusicManagerPerformance::getState().listenerGroupMemberCount, 3);

        // B plays without an instrument: it is not "starting", so the band does not wait: the first alter is a next frame (main loops for both)
        PlayerMusicManager::alter(0.1f);
        std::vector<std::string> attaches = rec().attaches();
        CHECK_EQ(static_cast<int>(attaches.size()), 3);
        int loops = 0, intros = 0;
        bool a1 = false, b1 = false;
        for (size_t i = 0; i < attaches.size(); ++i)
        {
            if (attaches[i] == "attach snd/s1_loop 1001") { ++loops; a1 = true; }
            if (attaches[i] == "attach snd/s3_loop 1002") { ++loops; b1 = true; }
            if (attaches[i].find("_intro") != std::string::npos) ++intros;
        }
        CHECK(a1 && b1 && intros == 0);
        CHECK_EQ(loops, 2);
        CHECK(PlayerMusicManagerPerformance::getState().startPerformanceTimer == 0.0f);

        // B leaves the group: it is removed from the band at the next check and gets its "not listening" effect back
        CHECK(!PlayerMusicManagerPerformance::findPerformanceParticleSystem(b.creature)->isEnabled());
        CreatureObjectTestAccess::setGroup(*b.creature, NetworkId(0));
        PlayerMusicManager::checkStatus(p.creature);
        CHECK_EQ(PlayerMusicManagerPerformance::getState().musicianCount, 1);
        CHECK(PlayerMusicManagerPerformance::findPerformanceParticleSystem(b.creature)->isEnabled());

        // the player stops listening: the whole band goes away and the end of music is signalled
        CreatureObjectTestAccess::setListenTarget(*p.creature, NetworkId(0));
        PlayerMusicManager::checkStatus(p.creature);
        CHECK_EQ(PlayerMusicManagerPerformance::getState().musicianCount, 0);
        CHECK(PlayerMusicManagerPerformance::findPerformanceParticleSystem(a.creature)->isEnabled());
        CHECK(PlayerMusicManagerPerformance::getState().sampleFinished);
        CHECK_EQ(PlayerMusicManagerPerformance::getState().listenerGroupMemberCount, 0);

        destroy(a);
        destroy(b);
        destroy(c);
        destroy(p);
        tearDown();
    }

    // clientAudio disabled
    void testAudioDisabled()
    {
        std::printf("-- clientAudio disabled\n");
        setUp();
        Creature p = makeCreature(kPlayer), a = makeCreature(kA);
        playerCreature() = p.creature;
        CreatureObjectTestAccess::setPerformanceType(*a.creature, 1);
        CreatureObjectTestAccess::setListenTarget(*p.creature, a.id());
        PlayerMusicManager::checkStatus(p.creature);
        PlayerMusicManager::alter(1.0f);
        PlayerMusicManager::alter(1.5f);
        endOfSample(2);
        PlayerMusicManager::alter(0.1f);
        const PlayerMusicManager::Musician *musician = PlayerMusicManagerPerformance::findMusician(a.creature);
        CHECK(musician != 0);

        rec().enabled = false;
        const size_t effects = createdEffects().size();
        const int musicSounds = rec().count("attach snd/");
        const int lastSound = rec().nextId - 1;
        queueFlourishHook(*a.creature, 3);
        endOfSample(lastSound);
        PlayerMusicManager::alter(0.1f);
        CHECK_EQ(musician->getQueuedFlourishCount(), 0);                          // consumed ...
        CHECK(actions().empty());                                                  // ... without animation, effect or sound
        CHECK(createdEffects().size() == effects);
        CHECK_EQ(rec().count("attach snd/"), musicSounds);

        // the outro without clientAudio ends the performance at once: the particles are off, the creature stands up on this client
        a->setVisualPosture(CreatureObject::P_sitting);
        queueFlourishHook(*a.creature, -1);
        endOfSample(lastSound);
        PlayerMusicManager::alter(0.1f);
        CHECK(musician->isPlayingOutro());
        CHECK(!musician->isParticleSystemEnabled());
        CHECK_EQ(a->getVisualPosture(), static_cast<uint8_t>(CreatureObject::P_upright));

        destroy(a);
        destroy(p);
        tearDown();
    }

    // a musician whose creature is gone
    void testCreatureGone()
    {
        std::printf("-- creature removed while in the band\n");
        setUp();
        Creature p = makeCreature(kPlayer), a = makeCreature(kA);
        playerCreature() = p.creature;
        CreatureObjectTestAccess::setPerformanceType(*a.creature, 1);
        CreatureObjectTestAccess::setListenTarget(*p.creature, a.id());
        PlayerMusicManager::checkStatus(p.creature);
        PlayerMusicManager::alter(1.0f);
        CHECK_EQ(PlayerMusicManagerPerformance::getState().musicianCount, 1);
        CHECK(PlayerMusicManagerPerformance::getState().startPerformanceTimer == 1.0f);

        destroy(a);                                                                // the watcher lets go
        PlayerMusicManager::alter(0.1f);
        CHECK_EQ(PlayerMusicManagerPerformance::getState().musicianCount, 0);
        CHECK(PlayerMusicManagerPerformance::getState().startPerformanceTimer == 0.0f);
        CHECK(PlayerMusicManagerPerformance::getState().sampleFinished);
        CHECK_EQ(PlayerMusicManagerPerformance::getState().performanceParticleSystemCount, 0);   // the effect of the destroyed creature was deletable

        destroy(p);
        tearDown();
    }

    // the two second start delay at the float boundary (fld timer; fadd dt; fst timer; fcomp 2.0 -- the REGISTER sum is compared)
    // 1.0f + nextafter(1.0f) = 2 + 2^-23 exactly: a float tie that rounds (to even) to 2.0f.  At the 53 bit precision control the register keeps 2 + 2^-23 > 2.0
    // (the band starts); at 24 bits the fadd itself rounds to 2.0 and 2.0 <= 2.0 (one more frame of waiting).  The stored timer is 2.0f in both cases.
    bool startDelayExpired(bool pc24)
    {
        setUp();
        Creature p = makeCreature(kPlayer), a = makeCreature(kA);
        playerCreature() = p.creature;
        CreatureObjectTestAccess::setPerformanceType(*a.creature, 1);
        CreatureObjectTestAccess::setListenTarget(*p.creature, a.id());
        PlayerMusicManager::checkStatus(p.creature);
        PlayerMusicManager::alter(1.0f);
        unsigned int old = 0, ignored = 0;
        _controlfp_s(&old, 0, 0);
        if (pc24)
            _controlfp_s(&ignored, _PC_24, _MCW_PC);
        PlayerMusicManager::alter(std::nextafter(1.0f, 2.0f));
        _controlfp_s(&ignored, old, _MCW_PC);
        CHECK(PlayerMusicManagerPerformance::getState().startPerformanceTimer == 2.0f);
        const bool started = !rec().attaches().empty();
        destroy(a);
        destroy(p);
        tearDown();
        return started;
    }

    void testStartDelayPrecision()
    {
        std::printf("-- start delay at the float boundary (x87 precision control)\n");
        CHECK(startDelayExpired(false));                                           // PC_53: 2 + 2^-23 > 2.0
#if defined(_M_IX86)
        CHECK(!startDelayExpired(true));                                           // PC_24 (the retail client): the sum rounds to 2.0
#endif
    }

    // an end of sample that never comes (after 10 seconds with musicians the band goes on)
    int64_t g_counter = 0;
    bool fakeFrequency(int64_t *f) { *f = 1000; return true; }
    bool fakeCounter(int64_t *c) { *c = g_counter; return true; }
    const PerformanceTimer::CounterSource s_fakeClock = {&fakeFrequency, &fakeCounter};

    void testNoEndOfSampleGuard()
    {
        std::printf("-- guards\n");
        PerformanceTimer::setCounterSource(&s_fakeClock);
        PerformanceTimer::install();
        g_counter = 0;
        setUp();
        Creature p = makeCreature(kPlayer), a = makeCreature(kA);
        playerCreature() = p.creature;
        CreatureObjectTestAccess::setPerformanceType(*a.creature, 1);
        CreatureObjectTestAccess::setListenTarget(*p.creature, a.id());
        PlayerMusicManager::checkStatus(p.creature);
        PlayerMusicManager::alter(1.0f);
        PlayerMusicManager::alter(1.5f);                                           // the band starts: waiting for the end of the intro
        CHECK(!PlayerMusicManagerPerformance::getState().sampleFinished);
        g_counter = 9900;                                                          // 9.9 seconds since the last end of sample
        PlayerMusicManager::alter(0.1f);
        CHECK(!PlayerMusicManagerPerformance::getState().sampleFinished);
        g_counter = 10200;                                                         // more than 10 seconds: the end of sample is assumed
        PlayerMusicManager::alter(0.1f);
        CHECK(PlayerMusicManagerPerformance::getState().sampleFinished);
        destroy(a);
        destroy(p);
        tearDown();
        PerformanceTimer::setCounterSource(0);
        PerformanceTimer::install();
    }
}

int main()
{
    std::setvbuf(stdout, 0, _IONBF, 0);
    setUpEnvironment();
    DataTableManager::install(true);
    PerformanceTimer::install();                  // the counter frequency (the retail client installs it at start up)
    // the particle runtime (an effect without emitter groups needs no graphics)
    PersistentCrcString::install();
    CrcLowerString::install();
    Random::install(1);
    Object::install(false);
    MemoryBlockManagedObject::install();
    ParticleEffectAppearanceTemplate::install();
    ParticleEmitterGroup::install();
    ParticleEmitter::install();
    ParticleMesh::install();
    ParticleQuad::install();
    ParticleAttachment::install();
    ParticleManager::install();
    ParticleEffectAppearance::install();
    FoundationDebug::setReportSink([](int, const char *) {});

    try
    {
        testTables();
        testStartStopPerformance();
        testBandLifecycle();
        testFlourishEffectSets();
        testGroupBand();
        testAudioDisabled();
        testCreatureGone();
        testStartDelayPrecision();
        testNoEndOfSampleGuard();
    }
    catch (const FatalException &e)
    {
        std::printf("UNCAUGHT FATAL: %s\n", e.what());
        return 3;
    }
    std::printf("w12_06_performance_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
