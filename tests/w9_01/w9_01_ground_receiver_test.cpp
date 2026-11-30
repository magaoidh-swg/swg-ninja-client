// w9_01_ground_receiver_test.cpp -- the GroundScene branches of the message receiver that are not the object stream (GroundSceneReceiver): the time of day of the
// ServerTimeMessage, the pvp status, the music override, the container open request and the logout.  Expectations come from the original's behaviour,
// not from this implementation: the time of day is derived by hand (fmod of the 64 bit time by the cycle, then the division in single precision).
#include "TestHarness.h"

#include "ClientLoginMessages.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectTemplate.h"
#include "ClientTangibleObjectTemplate.h"
#include "Emitter.h"
#include "Fatal.h"
#include "Game.h"
#include "GameMessageEnvelope.h"
#include "GameMessages.h"
#include "GameMusicManager.h"
#include "GroundSceneReceiver.h"
#include "MiscServerClientMessages.h"
#include "MusicExternals.h"
#include "NetworkIdManager.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "TangibleObject.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>

namespace
{
    MessageDispatch::Emitter &emitter() { static MessageDispatch::Emitter e; return e; }
    void emitGame(const GameNetworkMessage &m)
    {
        GameMessageEnvelope envelope(m);
        emitter().emitMessage(envelope);
    }

    float expectedFraction(int64_t time, int64_t cycle)
    {
        // exact integer remainder, rounded to a float, divided by the cycle in single precision
        const int64_t remainder = time % cycle;
        return static_cast<float>(remainder) / static_cast<float>(cycle);
    }

    void testTimeOfDay()
    {
        std::printf("-- ServerTimeMessage: the time of day\n");
        CHECK(GroundSceneReceiver::computeTimeOfDay(1000000123LL, 3600.0f) == expectedFraction(1000000123LL, 3600));   // 2923 / 3600
        CHECK(GroundSceneReceiver::computeTimeOfDay(7200LL, 3600.0f) == 0.0f);
        CHECK(GroundSceneReceiver::computeTimeOfDay(5000000000LL, 3600.0f) == expectedFraction(5000000000LL, 3600));  // beyond 32 bits: 3200 / 3600
        CHECK(GroundSceneReceiver::computeTimeOfDay(3599LL, 3600.0f) == 3599.0f / 3600.0f);
        CHECK(GroundSceneReceiver::computeTimeOfDay(0LL, 1800.0f) == 0.0f);
        // a cycle that is not an integral number of seconds: fmod(10000, 1800.5) = 10000 - 5 * 1800.5 = 997.5
        CHECK(GroundSceneReceiver::computeTimeOfDay(10000LL, 1800.5f) == 997.5f / 1800.5f);
    }

    // ---- no terrain: the environment messages do nothing (a null terrain object skips both branches)
    void testNoTerrain()
    {
        std::printf("-- the environment messages without a TerrainObject\n");
        int offsets = 0;
        GroundSceneReceiver receiver([&offsets](int) { ++offsets; });
        emitGame(ServerTimeMessage(123456789LL));
        emitGame(ServerWeatherMessage(2, NetworkVector()));
        CHECK_EQ(offsets, 0);
    }

    int g_disconnects = 0;
    void hookDisconnect() { ++g_disconnects; }

    void testLogout()
    {
        std::printf("-- LogoutMessage: disconnect from the cluster, then Game::cleanupScene\n");
        Game::Hooks hooks = Game::hooks();
        hooks.disconnectFromCluster = &hookDisconnect;
        Game::setHooks(hooks);
        const std::function<void(int)> noOffset;
        GroundSceneReceiver receiver(noOffset);
        g_disconnects = 0;
        const MessageDispatch::MessageBase logout("LogoutMessage");   // the original does not read the message
        emitter().emitMessage(logout);
        CHECK_EQ(g_disconnects, 1);
        CHECK(!Game::hasScene());   // cleanupScene without a scene is a no-op
        CHECK(Game::getGameMessageQueue() == 0);   // no GroundScene, no queue
        hooks.disconnectFromCluster = 0;
        Game::setHooks(hooks);
    }

    // ---- PlayMusicMessage
    std::vector<std::string> g_played;
    SoundId fakePlay(const char *name, const AudioCell *)
    {
        g_played.push_back(name);
        return SoundId(static_cast<int>(g_played.size()), name);
    }
    void fakeStop(const SoundId &, float) {}
    bool fakeValid(const SoundId &id) { return id.getId() != 0; }
    bool fakePlaying(const SoundId &) { return true; }
    bool fakeVerify(const char *) { return true; }
    void fakePreload(const char *) {}

    void testPlayMusic()
    {
        std::printf("-- PlayMusicMessage: the music or the sound track override\n");
        MusicExternals::AudioHooks &h = MusicExternals::audio();
        h.playSound = &fakePlay;
        h.stopSound = &fakeStop;
        h.isSoundValid = &fakeValid;
        h.isSoundPlaying = &fakePlaying;
        h.verifySoundTemplate = &fakeVerify;
        h.preloadSoundTemplate = &fakePreload;
        h.preloadAssetSoundTemplate = &fakePreload;
        const std::function<void(int)> noOffset;
        GroundSceneReceiver receiver(noOffset);

        g_played.clear();
        emitGame(PlayMusicMessage("sound/music_w9_a.snd", 0, 0, false));     // the int member 0: the music track
        CHECK_EQ(g_played.size(), static_cast<size_t>(1));
        CHECK(!g_played.empty() && g_played[0] == "sound/music_w9_a.snd");
        CHECK(GameMusicManager::getState().overrideMusic);
        const int musicId = GameMusicManager::getState().currentMusicSoundId;

        emitGame(PlayMusicMessage("sound/sound_w9_b.snd", 0, 7, true));       // not 0: the sound track
        CHECK_EQ(g_played.size(), static_cast<size_t>(2));
        CHECK(g_played.size() == 2 && g_played[1] == "sound/sound_w9_b.snd");
        CHECK_EQ(GameMusicManager::getState().currentMusicSoundId, musicId);  // the music track was not touched
        CHECK(GameMusicManager::getState().currentSoundSoundId != 0);
        MusicExternals::resetAudioHooks();
    }

    // ---- ClientOpenContainerMessage
    struct OpenCall
    {
        int count = 0;
        const ClientObject *object = 0;
        std::string slot;
    };
    OpenCall g_open;

    void testOpenContainer()
    {
        std::printf("-- ClientOpenContainerMessage: CuiInventoryManager::handleItemOpen\n");
        ClientObjectExternals::resetHooks();
        ClientObjectTemplate *tmpl = new ClientObjectTemplate("object/test/shared_w9_01.iff");
        ClientObject *object = new ClientObject(tmpl);
        object->setNetworkId(NetworkId(70001));
        NetworkIdManager::addObject(*object);

        const std::function<void(int)> noOffset;
        GroundSceneReceiver receiver(noOffset);
        // unbound: nothing happens (logged once)
        emitGame(ClientOpenContainerMessage(70001, "inventory"));
        CHECK_EQ(g_open.count, 0);

        GroundSceneReceiver::services().openContainer = [](ClientObject &o, const std::string &slot) {
            ++g_open.count;
            g_open.object = &o;
            g_open.slot = slot;
        };
        emitGame(ClientOpenContainerMessage(70001, "inventory"));
        CHECK_EQ(g_open.count, 1);
        CHECK(g_open.object == object);
        CHECK(g_open.slot == "inventory");
        emitGame(ClientOpenContainerMessage(99999, "inventory"));             // an object this client does not have
        CHECK_EQ(g_open.count, 1);
        GroundSceneReceiver::services().openContainer = std::function<void(ClientObject &, const std::string &)>();

        NetworkIdManager::removeObject(*object);
        delete object;
        delete tmpl;
    }

    // ---- UpdatePvpStatusMessage
    void testPvp()
    {
        std::printf("-- UpdatePvpStatusMessage: TangibleObject +0x3a0 / +0x3a4\n");
        ClientObjectExternals::resetHooks();
        ClientTangibleObjectTemplate *tmpl = new ClientTangibleObjectTemplate("object/tangible/test/shared_w9_01.iff");
        TangibleObject *tangible = new TangibleObject(tmpl);
        tangible->setNetworkId(NetworkId(70002));
        NetworkIdManager::addObject(*tangible);
        ClientObjectTemplate *plainTemplate = new ClientObjectTemplate("object/test/shared_w9_01b.iff");
        ClientObject *plain = new ClientObject(plainTemplate);
        plain->setNetworkId(NetworkId(70003));
        NetworkIdManager::addObject(*plain);

        const std::function<void(int)> noOffset;
        GroundSceneReceiver receiver(noOffset);
        CHECK_EQ(tangible->getPvpFlags(), 0u);
        emitGame(UpdatePvpStatusMessage(0x31, 0xdeadbeefu, 70002));
        CHECK_EQ(tangible->getPvpFlags(), 0x31u);
        CHECK_EQ(tangible->getPvpFaction(), 0xdeadbeefu);
        emitGame(UpdatePvpStatusMessage(0, 0, 70002));                         // cleared again
        CHECK_EQ(tangible->getPvpFlags(), 0u);
        CHECK_EQ(tangible->getPvpFaction(), 0u);
        emitGame(UpdatePvpStatusMessage(5, 6, 70003));                         // not a TangibleObject: ignored
        emitGame(UpdatePvpStatusMessage(5, 6, 88888));                         // unknown object: ignored
        CHECK_EQ(tangible->getPvpFlags(), 0u);

        NetworkIdManager::removeObject(*tangible);
        NetworkIdManager::removeObject(*plain);
        delete tangible;
        delete plain;
        delete tmpl;
        delete plainTemplate;
    }
}

int main()
{
    std::setvbuf(stdout, 0, _IONBF, 0);
    PerThreadData::install();
    FoundationDebug::setReportSink([](int, const char *) {});
    testTimeOfDay();
    testNoTerrain();
    testLogout();
    testPlayMusic();
    testOpenContainer();
    testPvp();
    std::printf("w9_01_ground_receiver_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
