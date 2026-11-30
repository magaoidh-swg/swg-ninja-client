// w14_04_music_world_test.cpp -- GameMusicManager (install, update, remove) running over the PRODUCTION world
// (GameMusicBindings: the game side of the GameMusicWorld seam) instead of a scripted one.  Headless, no client assets:
//   * the terrain object is a real TerrainObject over a stub appearance (the same technique as tests/mountLive), the reference object is a real CreatureObject (baselines
//     applied, CreatureController, registered with the NetworkIdManager), scene/game_music_manager.iff is an in-memory IFF in the layout install reads, the audio is recorded;
//   * what is checked: the combat state of a REAL creature (CreatureObject::hasState(combat)) switches the zone music (enter / exit lists), the visual posture
//     (+0x3d4: 14 dead, 13 incapacitated) plays the death / incapacitation stingers, a reference object that is not a creature plays nothing, the sounds are started in the
//     reference object's AudioCell (the world cell), a new music event stops the previous track with the 1.0 s fade, GameMusicManager::remove stops the
//     music and empties the lists, the world answers "no terrain" without a TerrainObject and the space queries of a client with no ship;
//   * the expectations (the event numbering and the list picks) are written out by hand, not read back from the implementation.
#include "TestHarness.h"

#include "Archive.h"
#include "AudioObject.h"
#include "CachedNetworkId.h"
#include "CellProperty.h"
#include "ClientCreatureObjectTemplate.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "CreatureBuildingInstall.h"
#include "CreatureController.h"
#include "CreatureObject.h"
#include "Crc.h"
#include "CrcString.h"
#include "CrcStrings.h"
#include "Fatal.h"
#include "GameMusicBindings.h"
#include "GameMusicManager.h"
#include "IffSource.h"
#include "MemoryBlockManager.h"
#include "MusicExternals.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "Random.h"
#include "SlotIdManager.h"
#include "TerrainAppearance.h"
#include "TerrainObject.h"
#include "Transform.h"

#include <cstdint>
#include <cstdio>
#include <exception>
#include <map>
#include <set>
#include <string>
#include <vector>

// CreatureObject befriends this name for tests
struct CreatureObjectTestAccess
{
    static void setStates(CreatureObject &c, uint64_t states) { c.m_states.set(states); }
    static void setVisualPosture(CreatureObject &c, uint8_t posture) { c.m_visualPosture.set(posture); }
};

namespace
{
    // ---- an in-memory IFF provider -------------------------------------------------------------------------------------------------------------
    void be32(std::string &s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>((v >> (8 * i)) & 0xff); }
    std::string chunk(const char *tag, const std::string &payload) { std::string s(tag, 4); be32(s, static_cast<uint32_t>(payload.size())); return s + payload; }
    std::string form(const char *type, const std::string &children)
    {
        std::string s("FORM", 4);
        be32(s, static_cast<uint32_t>(children.size() + 4));
        return s + std::string(type, 4) + children;
    }
    std::string cstr(const char *text) { return std::string(text) + std::string(1, '\0'); }

    class MemoryProvider : public IffProvider
    {
    public:
        std::map<std::string, std::string> files;
        virtual bool exists(const std::string &p) const { return files.count(p) != 0; }
        virtual bool read(const std::string &p, std::vector<uint8_t> &out) const
        {
            std::map<std::string, std::string>::const_iterator i = files.find(p);
            if (i == files.end())
                return false;
            out.assign(i->second.begin(), i->second.end());
            return true;
        }
    };
    MemoryProvider g_provider;

    // ---- recorded audio -------------------------------------------------------------------------------------------------------------------------
    struct AudioLog
    {
        std::vector<std::string> events;           // "play name <cell>", "stop id fade"
        std::set<int> live;
        int nextId;
        const AudioCell *lastCell;
        AudioLog() : nextId(1), lastCell(nullptr) {}
        int plays() const { int n = 0; for (size_t i = 0; i < events.size(); ++i) if (events[i].compare(0, 5, "play ") == 0) ++n; return n; }
        int stops() const { int n = 0; for (size_t i = 0; i < events.size(); ++i) if (events[i].compare(0, 5, "stop ") == 0) ++n; return n; }
        std::string lastPlayed() const
        {
            for (size_t i = events.size(); i > 0; --i)
                if (events[i - 1].compare(0, 5, "play ") == 0)
                    return events[i - 1].substr(5);
            return std::string();
        }
    };
    AudioLog g_audio;

    SoundId fakePlay(const char *name, const AudioCell *cell)
    {
        g_audio.events.push_back(std::string("play ") + name);
        g_audio.lastCell = cell;
        const int id = g_audio.nextId++;
        g_audio.live.insert(id);
        return SoundId(id, name);
    }
    void fakeStop(const SoundId &id, float fade)
    {
        char text[64];
        std::snprintf(text, sizeof(text), "stop %d %.1f", id.getId(), static_cast<double>(fade));
        g_audio.events.push_back(text);
        g_audio.live.erase(id.getId());
    }
    bool fakeValid(const SoundId &id) { return id.getId() != 0 && g_audio.live.count(id.getId()) != 0; }
    bool fakePlaying(const SoundId &id) { return g_audio.live.count(id.getId()) != 0; }
    bool fakeVerify(const char *) { return true; }
    void fakePreload(const char *) {}
    void fakeAssetPreload(const char *) {}

    void installAudio()
    {
        MusicExternals::AudioHooks &h = MusicExternals::audio();
        h.playSound = &fakePlay;
        h.stopSound = &fakeStop;
        h.isSoundValid = &fakeValid;
        h.isSoundPlaying = &fakePlaying;
        h.verifySoundTemplate = &fakeVerify;
        h.preloadSoundTemplate = &fakePreload;
        h.preloadAssetSoundTemplate = &fakeAssetPreload;
    }

    // the music file: FORM GMUS / FORM 0000 with ENTR / EXIT / DETH / INCP chunks, each a sound template path
    const char *const kEnter[] = { "sound/mus_enter_a.snd", "sound/mus_enter_b.snd" };
    const char *const kExit[] = { "sound/mus_exit_a.snd", "sound/mus_exit_b.snd" };
    const char *const kDeath[] = { "sound/mus_death.snd" };
    const char *const kIncap[] = { "sound/mus_incap.snd" };

    bool isOneOf(const std::string &name, const char *const *list, int count)
    {
        for (int i = 0; i < count; ++i)
            if (name == list[i])
                return true;
        return false;
    }

    // ---- a creature ------------------------------------------------------------------------------------------------------------------------------
    class FakeTerrain : public TerrainAppearance
    {
    public:
        FakeTerrain() : TerrainAppearance(nullptr) {}
        virtual float getMapWidthInMeters() const { return 16384.0f; }
    };

    Archive::ByteStream makeCreo4()
    {
        Archive::ByteStream s;
        Archive::put(s, static_cast<uint16_t>(14));
        Archive::put(s, 1.0f);
        Archive::put(s, 1.0f);
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, 1.0f);
        Archive::put(s, 1.0f);
        put(s, NetworkId(0));
        Archive::put(s, 5.376f);
        Archive::put(s, 0.0f);
        Archive::put(s, 1.0f);
        Archive::put(s, 1.0f);
        Archive::put(s, 1.549f);
        Archive::put(s, 1.0f);
        Archive::put(s, static_cast<uint32_t>(0));
        Archive::put(s, static_cast<uint32_t>(0));
        return s;
    }

    struct Creature
    {
        ClientCreatureObjectTemplate *tmpl;
        CreatureObject *creature;
        Creature() : tmpl(nullptr), creature(nullptr) {}
    };

    Creature makeCreature(int64_t id)
    {
        Creature c;
        c.tmpl = new ClientCreatureObjectTemplate("object/creature/test/shared_w14_04.iff");
        c.creature = dynamic_cast<CreatureObject *>(c.tmpl->createObject());
        c.creature->setNetworkId(NetworkId(id));
        Archive::ByteStream np = makeCreo4();
        Archive::ReadIterator ri = np.begin();
        c.creature->beginBaselines();
        c.creature->applyBaselines(ClientObject::PI_clientServerNp, ri);
        c.creature->endBaselines();
        c.creature->setController(new CreatureController(c.creature));
        NetworkIdManager::addObject(*c.creature);
        return c;
    }

    void destroy(Creature &c)
    {
        NetworkIdManager::removeObject(*c.creature);
        delete c.creature;
        delete c.tmpl;
        c = Creature();
    }

    void addSlot(std::string &data, const char *name, const char *hardpoint)
    {
        data += name; data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(1); data += static_cast<char>(1);
        data += hardpoint; data += '\0';
        data += static_cast<char>(0); data += static_cast<char>(0);
        data += static_cast<char>(0); data += static_cast<char>(0);
    }

    void setUpEnvironment()
    {
        PerThreadData::install();
        Transform::install();
        CellProperty::install();
        ObjectExternals::installContainerHooks();
        MemoryBlockManager::install(false);
        FoundationDebug::setThrowOnFatal(true);
        FoundationDebug::setReportSink([](int, const char *) {});
        std::string slots;
        addSlot(slots, "hold_r", "hold_r");
        addSlot(slots, "hp_hold_l", "hold_l");
        addSlot(slots, "rider", "");
        g_provider.files["abstract/slot/slot_definition/slot_definitions.iff"] = form("0006", chunk("DATA", slots));
        std::string music;
        for (size_t i = 0; i < 2; ++i) music += chunk("ENTR", cstr(kEnter[i]));
        for (size_t i = 0; i < 2; ++i) music += chunk("EXIT", cstr(kExit[i]));
        music += chunk("DETH", cstr(kDeath[0]));
        music += chunk("INCP", cstr(kIncap[0]));
        g_provider.files["scene/game_music_manager.iff"] = form("GMUS", form("0000", music));
        IffSource::setProvider(&g_provider);
        SlotIdManager::install("abstract/slot/slot_definition/slot_definitions.iff", true);
        ClientObjectExternals::resetHooks();
        CreatureBuildingInstall::installCreatureBuilding();
        PersistentCrcString::install();
        CrcLowerString::install();
        Random::install(7);
        Object::install(false);
        TerrainObject::install();
        TerrainObject::setUseCache(false);
    }

    // ---- the tests -------------------------------------------------------------------------------------------------------------------------------
    void testNoTerrain()
    {
        std::printf("-- the production world without a terrain object\n");
        GameMusicBindings::install(nullptr);
        CHECK(&MusicExternals::world() == &GameMusicBindings::world());
        const GameMusicWorld &world = GameMusicBindings::world();
        CHECK(!world.hasTerrainObject());
        CHECK(world.getCurrentEnvironmentBlock() == nullptr);
        CHECK(world.getCurrentInteriorEnvironmentBlock() == nullptr);
        CHECK(!world.isSpace());                                              // the scene is not a space scene
        Vector position;
        CHECK(!world.getPlayerContainingShipPosition(position));              // no player ship
        CHECK(!world.playerShipHasSpaceCombatMusicCondition());
        CHECK_EQ(world.getNumberOfShipsTargetingPlayer(), 0);
        NetworkId id;
        bool enemy = true;
        CHECK(!world.getShipTargetingPlayer(0, id, enemy, position));

        // GameMusicManager::update returns at once without a terrain object (first test): nothing is played
        g_audio = AudioLog();
        installAudio();
        GameMusicManager::install();
        Object reference;
        GameMusicManager::setReferenceObject(&reference);
        GameMusicManager::update(0.1f);
        CHECK_EQ(g_audio.plays(), 0);
        GameMusicManager::remove();
        GameMusicManager::setReferenceObject(nullptr);
    }

    void testZoneMusic()
    {
        std::printf("-- zone / combat / death music of a real creature through the production world\n");
        g_audio = AudioLog();
        installAudio();
        GameMusicBindings::install(nullptr);

        TerrainObject *const terrain = new TerrainObject();
        FakeTerrain *const appearance = new FakeTerrain();
        terrain->setAppearance(appearance);
        CHECK(GameMusicBindings::world().hasTerrainObject());
        CHECK(GameMusicBindings::world().isDay());                            // TerrainAppearance::isDay answers true

        // the lists of the file, in file order
        GameMusicManager::install();
        const GameMusicManager::State loaded = GameMusicManager::getState();
        CHECK_EQ(loaded.numberOfEnterSounds, 2);
        CHECK_EQ(loaded.numberOfExitSounds, 2);
        CHECK_EQ(loaded.numberOfDeathSounds, 1);
        CHECK_EQ(loaded.numberOfIncapacitationSounds, 1);

        Creature c = makeCreature(0x1404);
        c.creature->setPosition_p(Vector(10.0f, 20.0f, 30.0f));
        const GameMusicWorld &world = GameMusicBindings::world();
        int posture = -1;
        bool combat = true;
        CHECK(world.getReferenceCreatureState(c.creature, posture, combat));
        CHECK(!combat);                                                       // no state bits yet
        CHECK(world.isReferenceObjectInWorldCell(c.creature));
        CHECK(world.getReferenceObjectParentCell(c.creature) == &AudioCell::world());   // the world cell
        Vector position;
        CHECK(world.getObjectPosition(c.creature->getNetworkId(), position)); // the transform
        CHECK(position.x == 10.0f && position.y == 20.0f && position.z == 30.0f);
        CHECK(!world.getObjectPosition(NetworkId(0x999999), position));       // an object that does not exist (any more)

        GameMusicManager::setReferenceObject(c.creature);
        GameMusicManager::update(0.1f);                                       // warm up: day / combat / posture are recorded, no event, no environment block
        CHECK_EQ(g_audio.plays(), 0);

        // enter combat: CreatureObject::hasState(combat) -> event 1 -> one of the ENTR sounds, started in the creature's cell
        CreatureObjectTestAccess::setStates(*c.creature, static_cast<uint64_t>(1) << CreatureObject::S_combat);
        CHECK(c.creature->hasState(CreatureObject::S_combat));
        GameMusicManager::update(0.1f);
        CHECK_EQ(g_audio.plays(), 1);
        CHECK(isOneOf(g_audio.lastPlayed(), kEnter, 2));
        CHECK(g_audio.lastCell == &AudioCell::world());
        const int enterId = GameMusicManager::getState().currentMusicSoundId;
        CHECK(enterId != 0);

        // nothing changes: the track keeps playing (no event and the music sound is still playing: update returns early)
        GameMusicManager::update(0.1f);
        CHECK_EQ(g_audio.plays(), 1);
        CHECK_EQ(g_audio.stops(), 0);

        // leave combat: event 2 -> the running track is stopped with the 1.0 s fade, one of the EXIT sounds starts
        CreatureObjectTestAccess::setStates(*c.creature, 0);
        GameMusicManager::update(0.1f);
        CHECK_EQ(g_audio.plays(), 2);
        CHECK(isOneOf(g_audio.lastPlayed(), kExit, 2));
        bool faded = false;
        for (size_t i = 0; i < g_audio.events.size(); ++i)
            if (g_audio.events[i] == std::string("stop ") + std::to_string(enterId) + " 1.0")
                faded = true;
        CHECK(faded);

        // the posture: dead (14) -> event 5, the DETH sound; the next frame in the same posture is quiet
        CreatureObjectTestAccess::setVisualPosture(*c.creature, 14);
        GameMusicManager::update(0.1f);
        CHECK_EQ(g_audio.plays(), 3);
        CHECK_EQ(g_audio.lastPlayed(), std::string(kDeath[0]));
        GameMusicManager::update(0.1f);
        CHECK_EQ(g_audio.plays(), 3);

        // incapacitated (13) -> event 6, the INCP sound
        CreatureObjectTestAccess::setVisualPosture(*c.creature, 13);
        GameMusicManager::update(0.1f);
        CHECK_EQ(g_audio.plays(), 4);
        CHECK_EQ(g_audio.lastPlayed(), std::string(kIncap[0]));

        // a reference object that is not a creature (the free camera) is not a creature state source: no event
        Object camera;
        GameMusicManager::setReferenceObject(&camera);
        int p2 = 0;
        bool c2 = false;
        CHECK(!world.getReferenceCreatureState(&camera, p2, c2));
        const int before = g_audio.plays();
        // the previous music is still playing, so the frame returns before it picks anything
        GameMusicManager::update(0.1f);
        CHECK_EQ(g_audio.plays(), before);

        // remove stops the music (fade 1.0) and empties the lists
        const int liveBefore = static_cast<int>(g_audio.live.size());
        CHECK(liveBefore >= 1);
        GameMusicManager::remove();
        CHECK(g_audio.live.empty());
        const GameMusicManager::State removed = GameMusicManager::getState();
        CHECK_EQ(removed.numberOfEnterSounds, 0);
        CHECK_EQ(removed.numberOfDeathSounds, 0);

        GameMusicManager::setReferenceObject(nullptr);
        destroy(c);
        delete terrain;
        CHECK(!GameMusicBindings::world().hasTerrainObject());
        GameMusicBindings::remove();
        CHECK(&MusicExternals::world() != &GameMusicBindings::world());      // back to the "no terrain" default world
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    setUpEnvironment();
    try
    {
        testNoTerrain();
        testZoneMusic();
    }
    catch (const std::exception &e)
    {
        std::printf("FAIL exception: %s\n", e.what());
        ++TestHarness::failures();
    }
    std::printf("%d checks, %d failed\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}
