// w12_02_fire_setup_test -- FireSetupActionTemplate::update and FireProjectileAction on a
// real PlaybackScript (a synthetic .pst), real PlaySkeletalAnimationAction / FireProjectileAction / WatcherAction instances and a fake SkeletalAnimation whose animation messages
// ("fire1", "fire2_3", ...) drive the shot threads.  The expected thread layouts are derived by hand from what the helpers do (see the comments).
#include "AnimationNotification.h"
#include "CallbackAnimationNotification.h"
#include "CombatActionBindings.h"
#include "CombatFireHooks.h"
#include "CrcStrings.h"
#include "Fatal.h"
#include "FireProjectileAction.h"
#include "FireProjectileActionTemplate.h"
#include "FireSetupActionTemplate.h"
#include "GamePlaybackServices.h"
#include "Iff.h"
#include "Object.h"
#include "PerThreadData.h"
#include "PassthroughPlaybackAction.h"
#include "PlaySkeletalAnimationAction.h"
#include "PlaySkeletalAnimationActionTemplate.h"
#include "PlaybackAction.h"
#include "PlaybackScript.h"
#include "PlaybackScriptTemplate.h"
#include "PlaybackScriptTemplateList.h"
#include "PlaybackTestSupport.h"
#include "Quaternion.h"
#include "Random.h"
#include "SetupClientAnimation.h"
#include "SetupClientGamePlayback.h"
#include "SkeletalAnimation.h"
#include "TestHarness.h"
#include "Transform.h"
#include "UnreconstructedGameAction.h"
#include "WaitForBoltAction.h"
#include "WatcherAction.h"
#include "MemoryBlockManager.h"

#include <cstring>
#include <string>
#include <vector>

namespace
{
    // ---- a skeletal animation that only has animation messages ---------------------------------------------------------------------------------------------------------------------
    class FakeAnimation : public SkeletalAnimation
    {
    public:
        explicit FakeAnimation(const std::vector<std::string> &names) : SkeletalAnimation(nullptr) { for (size_t i = 0; i < names.size(); ++i) m_names.push_back(CrcLowerString(names[i].c_str())); }
        virtual bool alterSingleCycle(float, SkeletalAnimation *&, float &) { return false; }
        virtual void startNewCycle() {}
        virtual int getTransformCount() const { return 0; }
        virtual void evaluateTransformComponents(int, Quaternion &, Vector &) {}
        virtual int getTransformPriority(int) const { return 0; }
        virtual int getLocomotionPriority() const { return 0; }
        virtual void getScaledLocomotion(Quaternion &, Vector &) const {}
        virtual float getCycleScaledLocomotionDistance() const { return 0.0f; }
        virtual int getFrameCount() const { return 0; }
        virtual float getRecordedFramesPerSecond() const { return 30.0f; }
        virtual void setPlaybackFramesPerSecond(float) {}
        virtual float getPlaybackFramesPerSecond() const { return 30.0f; }
        virtual int getMessageCount() const { return static_cast<int>(m_names.size()); }
        virtual const CrcLowerString &getMessageName(int index) const { return m_names[static_cast<size_t>(index)]; }
        virtual void getSignaledMessages(std::vector<int> &, std::vector<float> &) const {}
        virtual SkeletalAnimation *resolveSkeletalAnimation() { return nullptr; }
    private:
        std::vector<CrcLowerString> m_names;
    };

    // ---- synthetic .pst ------------------------------------------------------------------------------------------------------------------------------------------------------------
    std::vector<uint8_t> action(const char *tag, const char *version, const std::vector<int> &int16s, const std::vector<uint32_t> &tags = std::vector<uint32_t>())
    {
        IffBuilder b;
        b.beginForm(tag);
        b.beginForm(version);
        b.beginChunk("INFO");
        // PSKA: int16 actor, uint32 animation name tag, int16 unused; FISU: five int16
        if (std::strcmp(tag, "PSKA") == 0)
        {
            b.i16(int16s[0]);
            b.u32(tags[0]);
            b.i16(0);
        }
        else
            for (size_t i = 0; i < int16s.size(); ++i)
                b.i16(int16s[i]);
        b.end();
        b.end();
        b.end();
        return b.bytes();
    }

    // an 0002 script: three active actors, the integer variables and one thread [PSKA animation of actor 0, FISU (attacker 0, defender 1, targetMode, thread 0, action 0)]
    std::vector<uint8_t> buildScript(int damage, int defenderDefense, int targetMode)
    {
        IffBuilder b;
        b.beginForm("PBSC");
        b.beginForm("0002");
        b.beginChunk("INFO"); b.i16(3); b.u8(1); b.u8(1); b.u8(1); b.end();
        b.beginForm("VAR ");
        b.beginChunk("INT ");
        b.tag("DAMG"); b.u32(static_cast<uint32_t>(damage));
        b.tag("DDFS"); b.u32(static_cast<uint32_t>(defenderDefense));
        b.end();
        b.end();
        b.beginForm("THDS");
        b.beginForm("THRD");
        const std::vector<uint8_t> pska = action("PSKA", "0000", std::vector<int>(1, 0), std::vector<uint32_t>(1, TAG_STR("ANIM")));
        const std::vector<uint8_t> fisu = action("FISU", "0002", std::vector<int>{ 0, 1, targetMode, 0, 0 });
        for (size_t i = 0; i < pska.size(); ++i) b.u8(pska[i]);
        for (size_t i = 0; i < fisu.size(); ++i) b.u8(fisu[i]);
        b.end();
        b.end();
        b.end();
        b.end();
        return b.bytes();
    }

    LooseFileFixture *g_files = nullptr;
    int g_counter = 0;

    struct Rig
    {
        Object attacker, defender, extra;
        PlaybackScript *script;
        const FireSetupActionTemplate *setup;
        PlaySkeletalAnimationAction *animationAction;
        FakeAnimation *animation;
        CallbackAnimationNotification *notification;
        const PlaybackScriptTemplate *scriptTemplate;
    };

    Rig *makeRig(const std::vector<std::string> &messages, int damage, int defense, int targetMode, bool attachAnimation = true)
    {
        Rig *rig = new Rig;
        const std::string path = "playback/fisu_" + std::to_string(g_counter++) + ".pst";
        g_files->write(path, buildScript(damage, defense, targetMode));
        ConstCharCrcLowerString crcName(path.c_str());
        rig->scriptTemplate = PlaybackScriptTemplateList::fetch(crcName);
        std::vector<Object *> actors;
        actors.push_back(&rig->attacker);
        actors.push_back(&rig->defender);
        actors.push_back(&rig->extra);
        rig->script = rig->scriptTemplate->createPlaybackScript(0, actors);
        PlaybackAction *const first = rig->script->getAction(0, 0);
        PlaybackAction *const second = rig->script->getAction(0, 1);
        rig->animationAction = dynamic_cast<PlaySkeletalAnimationAction *>(first);
        rig->setup = second ? static_cast<const FireSetupActionTemplate *>(second->getPlaybackActionTemplate()) : nullptr;
        rig->notification = nullptr;
        rig->animation = nullptr;
        if (rig->animationAction)
        {
            rig->notification = rig->animationAction->fetchNotification();      // one extra reference, released by the rig
            if (attachAnimation)
            {
                rig->notification->setChannelCountForTesting(1);
                rig->animation = new FakeAnimation(messages);
                rig->animation->fetch();
                rig->animation->setNotification(rig->notification, 0);
            }
        }
        return rig;
    }

    void destroyRig(Rig *rig)
    {
        if (rig->animation)
            rig->animation->release();
        if (rig->notification)
            rig->notification->release();
        delete rig->script;
        delete rig;
    }

    // ---- accessors for the shot threads --------------------------------------------------------------------------------------------------------------------------------------------
    FireProjectileAction *fireAction(PlaybackScript &s, int thread, int index) { return dynamic_cast<FireProjectileAction *>(s.getAction(thread, index)); }
    const FireProjectileActionTemplate *fireTemplate(PlaybackScript &s, int thread, int index)
    {
        FireProjectileAction *const a = fireAction(s, thread, index);
        return a ? static_cast<const FireProjectileActionTemplate *>(a->getPlaybackActionTemplate()) : nullptr;
    }
    const PlaySkeletalAnimationActionTemplate *animTemplate(PlaybackScript &s, int thread, int index)
    {
        PlaySkeletalAnimationAction *const a = dynamic_cast<PlaySkeletalAnimationAction *>(s.getAction(thread, index));
        return a ? static_cast<const PlaySkeletalAnimationActionTemplate *>(a->getPlaybackActionTemplate()) : nullptr;
    }

    // ---- the pure helpers ----------------------------------------------------------------------------------------------------------------------------------------------------------
    void testParseFireMessages()
    {
        std::printf("-- parseFireMessages\n");
        std::vector<int> muzzles(8, 0);
        int shots = -1;
        bool underscore = false;
        // no fire messages
        std::vector<std::string> names;
        names.push_back("footstep");
        names.push_back("fir");          // shorter than 4 characters: ignored
        names.push_back("fine1");
        CombatFireHooks::parseFireMessages(names, shots, muzzles, underscore);
        CHECK_EQ(shots, 0);

        // fire1, fire2 (no underscore): two shots, muzzle 0
        names.clear();
        names.push_back("fire1");
        names.push_back("event_x");
        names.push_back("fire2");
        muzzles.assign(8, 0);
        CombatFireHooks::parseFireMessages(names, shots, muzzles, underscore);
        CHECK_EQ(shots, 2);
        CHECK(!underscore);
        CHECK(muzzles[0] == 0 && muzzles[1] == 0);

        // fire1_2, fire3_4: shot number then muzzle number (the muzzle index is the number minus one)
        names.clear();
        names.push_back("fire1_2");
        names.push_back("fire3_4");
        muzzles.assign(8, 0);
        CombatFireHooks::parseFireMessages(names, shots, muzzles, underscore);
        CHECK_EQ(shots, 3);
        CHECK(underscore);
        CHECK(muzzles[0] == 1 && muzzles[1] == 0 && muzzles[2] == 3);

        // more than eight shots grow the vector (zero filled)
        names.clear();
        names.push_back("fire10_3");
        muzzles.assign(8, 7);
        CombatFireHooks::parseFireMessages(names, shots, muzzles, underscore);
        CHECK_EQ(shots, 10);
        CHECK(muzzles.size() == 10 && muzzles[9] == 2 && muzzles[8] == 0 && muzzles[0] == 7);
    }

    void testCalculateDamagePerFire()
    {
        std::printf("-- calculateDamagePerFire\n");
        // target mode 0: one random shot gets the damage; mode 1: the last shot; no damage: none
        for (int seed = 1; seed <= 8; ++seed)
        {
            Random::setSeed(seed);
            const int expected = Random::random() % 5;
            Random::setSeed(seed);
            std::vector<int> damage(5, 0);
            CombatFireHooks::calculateDamagePerFire(0, 77, damage);
            int hits = 0;
            for (size_t i = 0; i < damage.size(); ++i)
                if (damage[i] != 0) { ++hits; CHECK_EQ(static_cast<int>(i), expected); CHECK_EQ(damage[i], 77); }
            CHECK_EQ(hits, 1);
        }
        std::vector<int> last(4, 0);
        CombatFireHooks::calculateDamagePerFire(1, 9, last);
        CHECK(last[0] == 0 && last[1] == 0 && last[2] == 0 && last[3] == 9);
        std::vector<int> other(3, 0);
        CombatFireHooks::calculateDamagePerFire(2, 9, other);
        CHECK(other[0] == 0 && other[1] == 0 && other[2] == 0);
        std::vector<int> none(3, 0);
        CombatFireHooks::calculateDamagePerFire(0, 0, none);
        CHECK(none[0] == 0 && none[1] == 0 && none[2] == 0);
        std::vector<int> empty;
        CombatFireHooks::calculateDamagePerFire(0, 5, empty);      // the original only warns
        CHECK(empty.empty());
    }

    void testMuzzleNames()
    {
        std::printf("-- muzzle hardpoint names (table)\n");
        CHECK_STR(CombatFireHooks::getMuzzleHardpointName(0), "muzzle");
        CHECK_STR(CombatFireHooks::getMuzzleHardpointName(1), "muzzle2");
        CHECK_STR(CombatFireHooks::getMuzzleHardpointName(2), "muzzle3");
        CHECK_STR(CombatFireHooks::getMuzzleHardpointName(3), "muzzle4");
        CHECK_STR(CombatFireHooks::getMuzzleHardpointName(4), "whp1");
        CHECK(CombatFireHooks::getMuzzleHardpointName(5) == nullptr && CombatFireHooks::getMuzzleHardpointName(-1) == nullptr);
    }

    // the mount's combat yaw: one static initialiser multiplies PI (0x40490fdb) by 1/180 (0x3bb60b61) and stores 0x3c8efa36, a second one multiplies that by -45.0.
    // Hand-computed: 0x3c8efa36 * -45 rounds to 0xbf490fdc (the float nearest to -pi/4 is 0xbf490fdb, which a pi/180 literal would give)
    void testMountCombatYawConstant()
    {
        std::printf("-- PlaySkeletalAnimationAction mount combat yaw\n");
        const float yaw = PlaySkeletalAnimationAction::getMountCombatYawAdjustment();
        uint32_t bits = 0;
        std::memcpy(&bits, &yaw, sizeof(bits));
        CHECK_EQ(bits, 0xbf490fdcu);
    }

    // ---- FireSetup scenarios -------------------------------------------------------------------------------------------------------------------------------------------------------
    // Two shots, damage 50, target mode 0: calculateDamagePerFire puts the damage on the random shot idx (random % 2).  The hit shot's thread: FireProjectileAction (hit,
    // attacker 0 -> defender 1, watcher action index 1 = the WatcherAction that follows it), WatcherAction, the defender's PlaySkeletalAnimationAction (DHAC, posture change).  The other shot is a
    // miss (mode 0): one FireProjectileAction (miss, watcher -1); the dodge animation is only added for the first shot of an attack without damage.
    void testHitAndMissShots()
    {
        std::printf("-- FireSetupActionTemplate::update: a hit and a miss\n");
        for (int seed = 1; seed <= 6; ++seed)
        {
            std::vector<std::string> messages;
            messages.push_back("fire1");
            messages.push_back("fire2");
            Rig *rig = makeRig(messages, 50, 0, 0);
            CHECK(rig->script && rig->setup && rig->animationAction && rig->notification);
            if (!rig->setup || !rig->animationAction)
            {
                destroyRig(rig);
                continue;
            }
            Random::setSeed(seed);
            const int hitShot = Random::random() % 2;
            Random::setSeed(seed);
            CHECK(!CombatFireHooks::fireSetupUpdate(*rig->setup, *rig->script, 0.0f));
            CHECK_EQ(rig->script->getThreadCount(), 3);          // the original thread + one per shot
            for (int shot = 0; shot < 2; ++shot)
            {
                const int thread = 1 + shot;
                FireProjectileAction *const fire = fireAction(*rig->script, thread, 0);
                CHECK(fire != nullptr);
                if (!fire)
                    continue;
                const FireProjectileActionTemplate *const t = fireTemplate(*rig->script, thread, 0);
                CHECK_STR(fire->getMessageName(), shot == 0 ? "fire1" : "fire2");
                CHECK_EQ(t->getEmittingActorIndex(), 0);
                CHECK_EQ(t->getMuzzleIndex(), 0);
                CHECK_EQ(t->getTargetMode(), 0);
                CHECK_EQ(t->getWatcherActionThread(), thread);
                if (shot == hitShot)
                {
                    CHECK(t->getHitSuccessful());
                    CHECK_EQ(t->getTargetActorIndex(), 1);
                    CHECK_EQ(t->getWatcherActionIndex(), 1);
                    CHECK_EQ(rig->script->getActionCount(thread), 3);
                    CHECK(dynamic_cast<WatcherAction *>(rig->script->getAction(thread, 1)) != nullptr);
                    const PlaySkeletalAnimationActionTemplate *const reaction = animTemplate(*rig->script, thread, 2);
                    CHECK(reaction != nullptr);
                    if (reaction)
                    {
                        CHECK_EQ(reaction->getActorIndex(), 1);
                        CHECK(reaction->getActionNameVariable() == TAG_STR("DHAC"));
                        CHECK(reaction->getPostureChangeEnabled() && reaction->getPostureVariable() == TAG_STR("DEPS"));
                    }
                }
                else
                {
                    CHECK(!t->getHitSuccessful());
                    CHECK_EQ(t->getTargetActorIndex(), 1);
                    CHECK_EQ(t->getWatcherActionIndex(), -1);
                    CHECK_EQ(rig->script->getActionCount(thread), 1);      // damage > 0: no dodge animation
                }
            }
            destroyRig(rig);
        }
    }

    // damage 0, target mode 0: every shot misses; only the first shot's thread starts with the defender's dodge (DMAC, no posture change) before the FireProjectileAction (param_5)
    void testAllMiss()
    {
        std::printf("-- FireSetupActionTemplate::update: an attack that misses\n");
        std::vector<std::string> messages;
        messages.push_back("fire1_2");
        messages.push_back("fire2_2");
        Rig *rig = makeRig(messages, 0, 0, 0);
        CHECK(rig->setup != nullptr);
        if (!rig->setup)
        {
            destroyRig(rig);
            return;
        }
        CombatFireHooks::fireSetupUpdate(*rig->setup, *rig->script, 0.0f);
        CHECK_EQ(rig->script->getThreadCount(), 3);
        // shot 1: dodge first, then the shot
        CHECK_EQ(rig->script->getActionCount(1), 2);
        const PlaySkeletalAnimationActionTemplate *const dodge = animTemplate(*rig->script, 1, 0);
        CHECK(dodge != nullptr);
        if (dodge)
        {
            CHECK_EQ(dodge->getActorIndex(), 1);
            CHECK(dodge->getActionNameVariable() == TAG_STR("DMAC") && !dodge->getPostureChangeEnabled());
        }
        FireProjectileAction *const first = fireAction(*rig->script, 1, 1);
        CHECK(first != nullptr);
        if (first)
        {
            CHECK_STR(first->getMessageName(), "fire1_2");                                   // "fire%d_%d" with the muzzle number
            const FireProjectileActionTemplate *const t = static_cast<const FireProjectileActionTemplate *>(first->getPlaybackActionTemplate());
            CHECK(!t->getHitSuccessful() && t->getMuzzleIndex() == 1 && t->getWatcherActionIndex() == -1);
        }
        // shot 2: no dodge
        CHECK_EQ(rig->script->getActionCount(2), 1);
        FireProjectileAction *const second = fireAction(*rig->script, 2, 0);
        CHECK(second != nullptr && std::strcmp(second->getMessageName(), "fire2_2") == 0);
        destroyRig(rig);
    }

    // no fire messages (a melee attack): one new thread with the defender's reaction: DHAC with damage, DMAC without
    void testNoFireMessages()
    {
        std::printf("-- FireSetupActionTemplate::update: no fire messages\n");
        for (int damage = 0; damage <= 5; damage += 5)
        {
            Rig *rig = makeRig(std::vector<std::string>(), damage, 0, 0);
            CHECK(rig->setup != nullptr);
            if (!rig->setup)
            {
                destroyRig(rig);
                continue;
            }
            CombatFireHooks::fireSetupUpdate(*rig->setup, *rig->script, 0.0f);
            CHECK_EQ(rig->script->getThreadCount(), 2);
            CHECK_EQ(rig->script->getActionCount(1), 1);
            const PlaySkeletalAnimationActionTemplate *const reaction = animTemplate(*rig->script, 1, 0);
            CHECK(reaction != nullptr);
            if (reaction)
            {
                CHECK_EQ(reaction->getActorIndex(), 1);
                CHECK(reaction->getActionNameVariable() == TAG_STR(damage > 0 ? "DHAC" : "DMAC"));
                CHECK(reaction->getPostureChangeEnabled());
            }
            CHECK(!rig->script->hasBeenAborted());
            destroyRig(rig);
        }
    }

    // the defender defense 7 / 8 / 9 (the lightsaber defenses) collapses the attack to a single shot
    void testLightsaberDefenseSingleShot()
    {
        std::printf("-- FireSetupActionTemplate::update: lightsaber defenses fire one shot\n");
        for (int defense = 5; defense <= 10; ++defense)
        {
            std::vector<std::string> messages;
            messages.push_back("fire1");
            messages.push_back("fire2");
            messages.push_back("fire3");
            Rig *rig = makeRig(messages, 10, defense, 1);
            CHECK(rig->setup != nullptr);
            if (!rig->setup)
            {
                destroyRig(rig);
                continue;
            }
            CombatFireHooks::fireSetupUpdate(*rig->setup, *rig->script, 0.0f);
            const bool single = defense >= 7 && defense <= 9;
            CHECK_EQ(rig->script->getThreadCount(), single ? 2 : 4);
            // target mode 1: the damage goes to the last shot; with a single shot that is the first
            const FireProjectileActionTemplate *const last = fireTemplate(*rig->script, rig->script->getThreadCount() - 1, 0);
            CHECK(last != nullptr && last->getHitSuccessful());
            destroyRig(rig);
        }
    }

    // target modes 3 / 4 (reflect): a miss shot is the attacker's bolt, a wait for it, and the defender's bolt back at the attacker from the "whp1" muzzle (index 4)
    void testReflectedShot()
    {
        std::printf("-- FireSetupActionTemplate::update: reflected shots (target modes 3 and 4)\n");
        for (int mode = 3; mode <= 4; ++mode)
        {
            std::vector<std::string> messages(1, "fire1");
            Rig *rig = makeRig(messages, 0, 0, mode);
            CHECK(rig->setup != nullptr);
            if (!rig->setup)
            {
                destroyRig(rig);
                continue;
            }
            CombatFireHooks::fireSetupUpdate(*rig->setup, *rig->script, 0.0f);
            CHECK_EQ(rig->script->getThreadCount(), 2);
            CHECK_EQ(rig->script->getActionCount(1), 3);
            const FireProjectileActionTemplate *const out = fireTemplate(*rig->script, 1, 0);
            const FireProjectileActionTemplate *const back = fireTemplate(*rig->script, 1, 2);
            CHECK(out != nullptr && back != nullptr);
            if (out && back)
            {
                CHECK(out->getHitSuccessful() && out->getEmittingActorIndex() == 0 && out->getTargetActorIndex() == -1 && out->getTargetMode() == mode);
                CHECK(back->getHitSuccessful() && back->getEmittingActorIndex() == 1 && back->getMuzzleIndex() == 4 && back->getTargetActorIndex() == 0);
                CHECK_EQ(back->getTargetMode(), 0);
                CHECK_EQ(back->getUseEmitterTargetAsTargetActor(), mode == 4);
            }
            // the wait for the bolt is the WaitForBoltAction
            CHECK(dynamic_cast<WaitForBoltAction *>(rig->script->getAction(1, 1)) != nullptr);
            destroyRig(rig);
        }
    }

    // a script without the animation action (or whose attacker is not active) is aborted (the flag at +0x64)
    void testNoAnimation()
    {
        std::printf("-- FireSetupActionTemplate::update: no animation notification aborts the script\n");
        Rig *rig = makeRig(std::vector<std::string>(1, "fire1"), 10, 0, 0, false);      // the notification has no animation channel: nothing to read the messages from
        CHECK(rig->setup != nullptr);
        if (rig->setup)
        {
            CombatFireHooks::fireSetupUpdate(*rig->setup, *rig->script, 0.0f);
            CHECK(rig->script->hasBeenAborted());
            CHECK_EQ(rig->script->getThreadCount(), 1);
        }
        destroyRig(rig);
    }

    // FireProjectileAction: waits for its message on channel 0, then runs the template
    void testFireProjectileActionMessages()
    {
        std::printf("-- FireProjectileAction: the animation message trigger\n");
        std::vector<std::string> messages;
        messages.push_back("fire1");
        messages.push_back("fire2");
        Rig *rig = makeRig(messages, 50, 0, 0);
        CHECK(rig->setup != nullptr);
        if (!rig->setup)
        {
            destroyRig(rig);
            return;
        }
        Random::setSeed(3);
        CombatFireHooks::fireSetupUpdate(*rig->setup, *rig->script, 0.0f);
        FireProjectileAction *const shot1 = fireAction(*rig->script, 1, 0);
        FireProjectileAction *const shot2 = fireAction(*rig->script, 2, 0);
        CHECK(shot1 && shot2);
        if (shot1 && shot2)
        {
            // while no message came the action waits for the animation (it is not done)
            CHECK(!shot1->isMessageReceived());
            CHECK(shot1->update(0.1f, *rig->script));
            // a message of another name, or of another channel, does nothing
            rig->animation->handleAnimationMessage(0, CrcLowerString("fire2_9"), 0.2f);
            rig->animation->handleAnimationMessage(1, CrcLowerString("fire1"), 0.2f);
            CHECK(!shot1->isMessageReceived() && !shot2->isMessageReceived());
            // "fire1" on channel 0 triggers shot 1 only, with the elapsed time
            rig->animation->handleAnimationMessage(0, CrcLowerString("fire1"), 0.375f);
            CHECK(shot1->isMessageReceived() && !shot2->isMessageReceived());
            CHECK_EQ(shot1->getElapsedTimeSinceMessage(), 0.375f);
            // the action now runs its template's update: the attacker has no appearance, so no projectile can start and the action ends
            CHECK(!shot1->update(0.1f, *rig->script));
            CHECK(shot2->update(0.1f, *rig->script));
        }
        destroyRig(rig);
    }
}

namespace { void sink(int, const char *text) { std::printf("[report] %s", text); } }

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    FoundationDebug::setReportSink(&sink);
    PerThreadData::install();
    Transform::install();
    Transform::useSseMultiply(false);
    MemoryBlockManager::install(false);
    Object::install(false);
    Random::install(1);

    LooseFileFixture files;
    g_files = &files;
    SetupClientAnimation::install(nullptr, &files.vfs());
    SetupClientGamePlayback::install(false);
    AnimationNotification::install();
    CallbackAnimationNotification::install();
    SkeletalAnimation::install(15);
    PlaySkeletalAnimationAction::install();
    CombatActionBindings::install();

    testParseFireMessages();
    testCalculateDamagePerFire();
    testMuzzleNames();
    testMountCombatYawConstant();
    testHitAndMissShots();
    testAllMiss();
    testNoFireMessages();
    testLightsaberDefenseSingleShot();
    testReflectedShot();
    testNoAnimation();
    testFireProjectileActionMessages();

    std::printf("w12_02_fire_setup_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    std::fflush(stdout);
    TerminateProcess(GetCurrentProcess(), TestHarness::failures() == 0 ? 0u : 1u);
    return TestHarness::failures() == 0 ? 0 : 1;
}
