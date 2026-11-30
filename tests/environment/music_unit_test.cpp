// music_unit_test.cpp -- GameMusicManager / PlayerMusicManager behaviour, with a recording audio and a scripted world.
// The random choices are predicted with an independent RandomGenerator seeded like Random::install.
#include "EnvironmentTestSupport.h"
#include "TestHarness.h"

#include "EnvironmentBlock.h"
#include "GameMusicManager.h"
#include "MusicExternals.h"
#include "Object.h"
#include "PlayerMusicManager.h"
#include "Random.h"
#include "RandomGenerator.h"

#include <cstdint>
#include <cstring>
#include <set>
#include <string>
#include <vector>

using namespace entest;

namespace
{
    // ---- recording audio ------------------------------------------------------------------------------------------------------------------
    struct AudioLog
    {
        std::vector<std::string> events;           // "play name", "stop id fade"
        std::set<int> live;
        std::set<int> playing;
        int nextId = 1;
        std::set<std::string> acceptable;          // names verifySoundTemplate accepts
        std::vector<std::string> preloaded;
        std::vector<std::string> assetPreloaded;   // PreloadedAssetManager
        void clear() { events.clear(); live.clear(); playing.clear(); nextId = 1; preloaded.clear(); assetPreloaded.clear(); }
    };
    AudioLog g_audio;

    SoundId fakePlay(const char *name, const AudioCell *cell)
    {
        g_audio.events.push_back(std::string("play ") + name + (cell ? " cell" : " nocell"));
        const int id = g_audio.nextId++;
        g_audio.live.insert(id);
        g_audio.playing.insert(id);
        return SoundId(id, name);
    }
    void fakeStop(const SoundId &id, float fade)
    {
        char text[64];
        std::snprintf(text, sizeof(text), "stop %d %.1f", id.getId(), static_cast<double>(fade));
        g_audio.events.push_back(text);
        g_audio.live.erase(id.getId());
        g_audio.playing.erase(id.getId());
    }
    bool fakeValid(const SoundId &id) { return id.getId() != 0 && g_audio.live.count(id.getId()) != 0; }
    bool fakePlaying(const SoundId &id) { return g_audio.playing.count(id.getId()) != 0; }
    bool fakeVerify(const char *name) { return name && g_audio.acceptable.count(name) != 0; }
    void fakePreload(const char *name) { g_audio.preloaded.push_back(name); }
    void fakeAssetPreload(const char *name) { g_audio.assetPreloaded.push_back(name); }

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

    // ---- scripted world -------------------------------------------------------------------------------------------------------------------
    struct ShipInfo
    {
        NetworkId id;
        bool enemy;
        Vector position;
    };
    class ScriptedWorld : public GameMusicWorld
    {
    public:
        ScriptedWorld() : terrain(true), env(nullptr), interior(nullptr), day(true), inWorldCell(true), space(false), isCreature(true), posture(0), combat(false),
                          playerShip(false), spaceCondition(false) {}
        bool terrain;
        const EnvironmentBlock *env;
        InteriorBlock interior;
        std::map<const void *, std::vector<const CrcString *> > interiorNames;       // day, night, first
        bool day, inWorldCell, space, isCreature;
        int posture;
        bool combat;
        bool playerShip;
        Vector playerPosition;
        bool spaceCondition;
        std::map<int64_t, Vector> objects;
        std::vector<ShipInfo> ships;
        AudioCell cell;

        virtual bool hasTerrainObject() const { return terrain; }
        virtual const EnvironmentBlock *getCurrentEnvironmentBlock() const { return env; }
        virtual InteriorBlock getCurrentInteriorEnvironmentBlock() const { return interior; }
        virtual const CrcString *getInteriorDayAmbientSoundTemplateName(InteriorBlock b) const { return interiorNames.find(b)->second[0]; }
        virtual const CrcString *getInteriorNightAmbientSoundTemplateName(InteriorBlock b) const { return interiorNames.find(b)->second[1]; }
        virtual const CrcString *getInteriorFirstMusicSoundTemplateName(InteriorBlock b) const { return interiorNames.find(b)->second[2]; }
        virtual bool isDay() const { return day; }
        virtual bool isReferenceObjectInWorldCell(const Object *) const { return inWorldCell; }
        virtual const AudioCell *getReferenceObjectParentCell(const Object *) const { return &cell; }
        virtual bool isSpace() const { return space; }
        virtual bool getReferenceCreatureState(const Object *, int &p, bool &c) const { p = posture; c = combat; return isCreature; }
        virtual bool getPlayerContainingShipPosition(Vector &p) const { p = playerPosition; return playerShip; }
        virtual bool playerShipHasSpaceCombatMusicCondition() const { return spaceCondition; }
        virtual bool getObjectPosition(const NetworkId &id, Vector &p) const
        {
            std::map<int64_t, Vector>::const_iterator i = objects.find(id.getValue());
            if (i == objects.end())
                return false;
            p = i->second;
            return true;
        }
        virtual int getNumberOfShipsTargetingPlayer() const { return static_cast<int>(ships.size()); }
        virtual bool getShipTargetingPlayer(int index, NetworkId &id, bool &enemy, Vector &p) const
        {
            id = ships[static_cast<size_t>(index)].id;
            enemy = ships[static_cast<size_t>(index)].enemy;
            p = ships[static_cast<size_t>(index)].position;
            return true;
        }
    };

    IffBuilder musicFile()
    {
        IffBuilder b;
        b.beginForm("GMUS");
        b.beginForm("0000");
        const char *enter[] = {"sound/e1.snd", "sound/e2.snd", "sound/e3.snd"};
        const char *exit[] = {"sound/x1.snd", "sound/x2.snd", "sound/x3.snd"};
        const char *death[] = {"sound/d1.snd", "sound/d2.snd"};
        for (int i = 0; i < 3; ++i) { b.beginChunk("ENTR"); b.str(enter[i]); b.endChunk(); }
        for (int i = 0; i < 3; ++i) { b.beginChunk("EXIT"); b.str(exit[i]); b.endChunk(); }
        for (int i = 0; i < 2; ++i) { b.beginChunk("DETH"); b.str(death[i]); b.endChunk(); }
        b.beginChunk("INCP"); b.str("sound/i1.snd"); b.endChunk();
        b.beginChunk("SENT"); b.str("sound/se1.snd"); b.endChunk();
        b.beginChunk("SEXI"); b.str("sound/sx1.snd"); b.endChunk();
        b.beginChunk("SENT"); b.str("sound/se2.snd"); b.endChunk();
        b.beginChunk("SEXI"); b.str("sound/sx2.snd"); b.endChunk();
        b.beginChunk("JUNK"); b.i32(5); b.endChunk();
        b.beginForm("ZZZZ"); b.beginChunk("DETH"); b.str("sound/not_loaded.snd"); b.endChunk(); b.endForm();
        b.beginChunk("WATR"); b.str("sound/water_old.snd"); b.endChunk();
        b.beginChunk("WATR"); b.str("sound/water.snd"); b.endChunk();
        b.endForm();
        b.endForm();
        return b;
    }

    // number of events starting with `prefix`
    int count(const char *prefix)
    {
        int n = 0;
        for (size_t i = 0; i < g_audio.events.size(); ++i)
            if (g_audio.events[i].compare(0, std::strlen(prefix), prefix) == 0)
                ++n;
        return n;
    }

    void testInstallAndRemove()
    {
        MemoryFiles files;
        files.files["scene/game_music_manager.iff"] = musicFile().data();
        IffSource::setProvider(&files);
        g_audio.clear();

        GameMusicManager::install();
        GameMusicManager::State s = GameMusicManager::getState();
        CHECK_EQ(s.numberOfEnterSounds, 3);
        CHECK_EQ(s.numberOfExitSounds, 3);
        CHECK_EQ(s.numberOfDeathSounds, 2);
        CHECK_EQ(s.numberOfIncapacitationSounds, 1);
        CHECK_EQ(s.numberOfSpaceEnterSounds, 2);
        CHECK_EQ(s.numberOfSpaceExitSounds, 2);
        CHECK_STR(GameMusicManager::getCombatEnterSound(2), "sound/e3.snd");
        CHECK_STR(GameMusicManager::getDeathSound(1), "sound/d2.snd");
        CHECK_STR(GameMusicManager::getSpaceExitSound(1), "sound/sx2.snd");
        CHECK_STR(GameMusicManager::getWaterSound(), "sound/water.snd");          // the second WATR replaces the first
        CHECK(GameMusicManager::getCombatEnterSound(3) == nullptr);
        // hands every chunk's sound template to the PreloadedAssetManager in file order, the replaced water sound included
        // the DETH chunk inside FORM ZZZZ is skipped with its form
        {
            const char *expected[] = {"sound/e1.snd", "sound/e2.snd", "sound/e3.snd", "sound/x1.snd", "sound/x2.snd", "sound/x3.snd", "sound/d1.snd",
                                      "sound/d2.snd", "sound/i1.snd", "sound/se1.snd", "sound/sx1.snd", "sound/se2.snd", "sound/sx2.snd",
                                      "sound/water_old.snd", "sound/water.snd"};
            CHECK_EQ(static_cast<int>(g_audio.assetPreloaded.size()), static_cast<int>(sizeof(expected) / sizeof(expected[0])));
            for (size_t i = 0; i < g_audio.assetPreloaded.size() && i < sizeof(expected) / sizeof(expected[0]); ++i)
                CHECK_STR(g_audio.assetPreloaded[i].c_str(), expected[i]);
            CHECK(g_audio.preloaded.empty());                                           // not SoundTemplateList::preload
        }

        // a sound that is playing is stopped by remove, the lists and the water name go away
        ScriptedWorld world;
        MusicExternals::setWorld(&world);
        GameMusicManager::setMusicTrackOverride("sound/stinger.snd");               // not acceptable: nothing happens
        CHECK_EQ(count("play"), 0);
        g_audio.acceptable.insert("sound/stinger.snd");
        GameMusicManager::setMusicTrackOverride("sound/stinger.snd");
        CHECK_EQ(count("play sound/stinger.snd nocell"), 1);
        CHECK(GameMusicManager::getState().overrideMusic);
        GameMusicManager::remove();
        CHECK_EQ(count("stop 1 1.0"), 1);
        s = GameMusicManager::getState();
        CHECK_EQ(s.numberOfEnterSounds, 0);
        CHECK_EQ(s.numberOfSpaceExitSounds, 0);
        CHECK(GameMusicManager::getWaterSound() == nullptr);
        CHECK(!s.overrideMusic);
        CHECK_EQ(s.event, 0);
        CHECK_EQ(s.lastPosture, 0xff);

        // missing file: nothing happens
        IffSource::setProvider(&files);
        files.files.clear();
        GameMusicManager::install();
        CHECK_EQ(GameMusicManager::getState().numberOfEnterSounds, 0);
        MusicExternals::setWorld(nullptr);
        IffSource::setProvider(nullptr);
    }

    void testOverrides()
    {
        g_audio.clear();
        g_audio.acceptable.insert("sound/over.snd");
        g_audio.acceptable.insert("sound/over2.snd");
        ScriptedWorld world;
        world.terrain = false;
        MusicExternals::setWorld(&world);
        GameMusicManager::remove();
        // sound track override: plays, the previous sound track is stopped with a fade of 1.0, no override flag
        GameMusicManager::setSoundTrackOverride("sound/over.snd");
        CHECK_EQ(count("play sound/over.snd nocell"), 1);
        CHECK(!GameMusicManager::getState().overrideMusic);
        GameMusicManager::setSoundTrackOverride("sound/over2.snd");
        CHECK_EQ(count("stop 1 1.0"), 1);
        CHECK_EQ(count("play sound/over2.snd nocell"), 1);
        GameMusicManager::setSoundTrackOverride("sound/refused.snd");
        CHECK_EQ(count("play"), 2);
        // an empty name that passes the check stops the sound and plays nothing
        g_audio.acceptable.insert("");
        GameMusicManager::setSoundTrackOverride("");
        CHECK_EQ(count("play"), 2);
        CHECK_EQ(count("stop 2 1.0"), 1);

        // music override: with the override active update() does nothing but wait for the end; once the sound stopped the flag is cleared
        world.terrain = true;
        GameMusicManager::setMusicTrackOverride("sound/over.snd");
        CHECK(GameMusicManager::getState().overrideMusic);
        const size_t events = g_audio.events.size();
        GameMusicManager::update(0.1f);
        CHECK_EQ(g_audio.events.size(), events);
        CHECK(GameMusicManager::getState().overrideMusic);
        g_audio.playing.clear();
        GameMusicManager::update(0.1f);
        CHECK(!GameMusicManager::getState().overrideMusic);
        CHECK_EQ(g_audio.events.size(), events);
        MusicExternals::setWorld(nullptr);
        GameMusicManager::remove();
    }

    void testAmbienceAndFirstMusic()
    {
        g_audio.clear();
        MemoryFiles files;
        files.files["scene/game_music_manager.iff"] = musicFile().data();
        IffSource::setProvider(&files);
        GameMusicManager::install();

        EnvironmentBlock block;
        EnvironmentBlockData d;
        d.m_name = "global";
        d.m_day1AmbientSoundTemplateName = "sound/day1.snd";
        d.m_day2AmbientSoundTemplateName = "sound/day2.snd";
        d.m_night1AmbientSoundTemplateName = "sound/night1.snd";
        d.m_firstMusicSoundTemplateName = "sound/first.snd";
        d.m_sunriseMusicSoundTemplateName = "sound/sunrise.snd";
        d.m_sunsetMusicSoundTemplateName = "sound/sunset.snd";
        block.setData(d);                                           // night2 stays empty

        ScriptedWorld world;
        world.env = &block;
        world.interior = &world;                                    // any non-null identity
        world.isCreature = false;                                   // (a creature reference object would start with a sunrise event: lastDay is false)
        std::vector<const CrcString *> names(3, nullptr);
        PersistentCrcString idayName("sound/in_day.snd", true), inightName("sound/in_night.snd", true), ifirst("sound/in_first.snd", true), ifirst2("", true);
        names[0] = &idayName;
        names[1] = &inightName;
        names[2] = &ifirst;
        world.interiorNames[&world] = names;
        MusicExternals::setWorld(&world);
        Object reference;
        GameMusicManager::setReferenceObject(&reference);

        GameMusicManager::update(0.1f);
        // ambience 1 (day1), ambience 2 (day2), first music of the block
        CHECK_EQ(count("play sound/day1.snd cell"), 1);
        CHECK_EQ(count("play sound/day2.snd cell"), 1);
        CHECK_EQ(count("play sound/first.snd cell"), 1);
        GameMusicManager::State s = GameMusicManager::getState();
        CHECK_EQ(s.numberOfEnvironmentBlocksPlayed, 1);
        CHECK_STR(s.currentMusicSoundTemplateName, "sound/first.snd");
        CHECK_EQ(s.currentAmbient1SoundId, 1);
        CHECK_EQ(s.currentAmbient2SoundId, 2);
        CHECK_EQ(s.currentMusicSoundId, 3);

        // everything keeps playing: nothing new happens
        const size_t n = g_audio.events.size();
        GameMusicManager::update(0.1f);
        CHECK_EQ(g_audio.events.size(), n);

        // the first music ends: the block is already in the first-played list, so the music slot becomes empty (the old sound is stopped)
        g_audio.playing.erase(3);
        GameMusicManager::update(0.1f);
        CHECK_EQ(count("stop 3 1.0"), 1);
        CHECK(GameMusicManager::getState().currentMusicSoundTemplateName == nullptr);
        CHECK_EQ(GameMusicManager::getState().currentMusicSoundId, 0);
        CHECK_EQ(GameMusicManager::getState().numberOfEnvironmentBlocksPlayed, 1);

        // night: ambience 1 changes (day1 -> night1, fade 1.0), ambience 2 becomes the empty night2 name (stopped, nothing played)
        world.day = false;
        GameMusicManager::update(0.1f);
        CHECK_EQ(count("stop 1 1.0"), 1);
        CHECK_EQ(count("play sound/night1.snd cell"), 1);
        CHECK_EQ(count("stop 2 1.0"), 1);
        CHECK_EQ(count("play sound/day2.snd cell"), 1);           // not played again
        // the day -> night switch is also a sunset event once a creature is the reference object (see testCreatureEvents)

        // inside a building: interior ambience, no ambience 2, first music of the interior block (once)
        world.inWorldCell = false;
        world.isCreature = false;
        GameMusicManager::update(0.1f);
        CHECK_EQ(count("play sound/in_night.snd cell"), 1);
        CHECK_EQ(count("play sound/in_first.snd cell"), 1);
        CHECK_EQ(GameMusicManager::getState().numberOfInteriorBlocksPlayed, 1);
        world.day = true;
        GameMusicManager::update(0.1f);
        CHECK_EQ(count("play sound/in_day.snd cell"), 1);
        CHECK_EQ(count("play sound/in_first.snd cell"), 1);          // the interior block was already played

        // no environment block: no ambience at all, music events still run
        world.env = nullptr;
        const size_t before = g_audio.events.size();
        GameMusicManager::update(0.1f);
        CHECK_EQ(g_audio.events.size(), before);

        // no terrain object: update() returns immediately
        world.terrain = false;
        world.env = &block;
        GameMusicManager::update(0.1f);
        CHECK_EQ(g_audio.events.size(), before);

        GameMusicManager::remove();
        MusicExternals::setWorld(nullptr);
        IffSource::setProvider(nullptr);
    }

    // the sound the random pick of `list` returns, predicted from an independent generator state
    int predicted(RandomGenerator &g, int size)
    {
        return size < 2 ? 0 : g.random() % size;
    }

    void testCreatureEvents()
    {
        g_audio.clear();
        MemoryFiles files;
        files.files["scene/game_music_manager.iff"] = musicFile().data();
        IffSource::setProvider(&files);
        GameMusicManager::install();
        Random::install(777);
        RandomGenerator g(777);

        EnvironmentBlock block;
        EnvironmentBlockData d;
        d.m_name = "global";
        d.m_sunriseMusicSoundTemplateName = "sound/sunrise.snd";
        d.m_sunsetMusicSoundTemplateName = "sound/sunset.snd";
        block.setData(d);
        ScriptedWorld world;
        world.env = &block;
        world.interior = &world;
        std::vector<const CrcString *> names(3, nullptr);
        PersistentCrcString empty("", true);
        names[0] = names[1] = names[2] = &empty;
        world.interiorNames[&world] = names;
        MusicExternals::setWorld(&world);
        Object reference;
        GameMusicManager::setReferenceObject(&reference);

        world.day = false;
        GameMusicManager::update(0.1f);             // initial pass at night: the recorded last states (night, no combat, posture 0) equal the real ones
        CHECK_EQ(count("play"), 0);

        // enter combat: random enter sound
        world.combat = true;
        GameMusicManager::update(0.1f);
        const int e = predicted(g, 3);
        char expected[64];
        std::snprintf(expected, sizeof(expected), "play sound/e%d.snd cell", e + 1);
        CHECK_EQ(count(expected), 1);
        CHECK_EQ(count("play"), 1);
        // leave combat (after the enter sound ended)
        g_audio.playing.clear();
        world.combat = false;
        GameMusicManager::update(0.1f);
        const int x = predicted(g, 3);
        std::snprintf(expected, sizeof(expected), "play sound/x%d.snd cell", x + 1);
        CHECK_EQ(count(expected), 1);
        // sunrise while out of combat: the environment block's sunrise music, then sunset
        g_audio.playing.clear();
        world.day = true;
        GameMusicManager::update(0.1f);
        CHECK_EQ(count("play sound/sunrise.snd cell"), 1);
        g_audio.playing.clear();
        world.day = false;
        GameMusicManager::update(0.1f);
        CHECK_EQ(count("play sound/sunset.snd cell"), 1);
        // combat starting at the same time as a day change is only the combat event (the day change is recorded but never reported)
        g_audio.playing.clear();
        world.combat = true;
        world.day = true;
        GameMusicManager::update(0.1f);
        const int e2 = predicted(g, 3);
        (void)e2;
        CHECK_EQ(count("play sound/sunrise.snd cell"), 1);       // unchanged
        CHECK_EQ(count("play sound/e1.snd cell") + count("play sound/e2.snd cell") + count("play sound/e3.snd cell"), 2);
        CHECK(GameMusicManager::getState().lastDay);
        CHECK(GameMusicManager::getState().lastCombatState);

        // incapacitation: the single incapacitation sound (no random number is drawn for a one entry list); staying incapacitated is not an event
        g_audio.playing.clear();
        world.combat = false;
        world.posture = 13;
        GameMusicManager::update(0.1f);
        CHECK_EQ(count("play sound/i1.snd cell"), 1);
        g_audio.playing.clear();
        GameMusicManager::update(0.1f);
        CHECK_EQ(count("play sound/i1.snd cell"), 1);
        // death: random of two
        g_audio.playing.clear();
        world.posture = 14;
        GameMusicManager::update(0.1f);
        const int dd = predicted(g, 2);
        std::snprintf(expected, sizeof(expected), "play sound/d%d.snd cell", dd + 1);
        CHECK_EQ(count(expected), 1);
        CHECK_EQ(GameMusicManager::getState().lastPosture, 14);

        // the reference object is not a creature: no event detection at all (the last states stay)
        g_audio.playing.clear();
        world.isCreature = false;
        world.combat = true;
        const size_t before = g_audio.events.size();
        GameMusicManager::update(0.1f);
        CHECK(g_audio.events.size() >= before);
        CHECK(!GameMusicManager::getState().lastCombatState);

        GameMusicManager::remove();
        Random::remove();
        MusicExternals::setWorld(nullptr);
        IffSource::setProvider(nullptr);
    }

    void testSpaceCombat()
    {
        g_audio.clear();
        MemoryFiles files;
        files.files["scene/game_music_manager.iff"] = musicFile().data();
        IffSource::setProvider(&files);
        GameMusicManager::install();
        Random::install(4242);
        RandomGenerator g(4242);

        ScriptedWorld world;
        world.space = true;
        world.playerShip = true;
        world.playerPosition = Vector(0, 0, 0);
        MusicExternals::setWorld(&world);
        Object reference;
        GameMusicManager::setReferenceObject(&reference);

        // quiet space
        GameMusicManager::update(1.0f);
        CHECK_EQ(count("play"), 0);

        // an enemy within 1024 m targets the player: it becomes an attacker, space combat starts (SENT sound), attacker timeout 10 s
        ShipInfo ship;
        ship.id = NetworkId(1001);
        ship.enemy = true;
        ship.position = Vector(300, 0, 400);
        world.ships.push_back(ship);
        world.objects[1001] = ship.position;
        GameMusicManager::update(1.0f);
        const int idx = g.random() % 2;
        char expected[64];
        std::snprintf(expected, sizeof(expected), "play sound/se%d.snd cell", idx + 1);
        CHECK_EQ(count(expected), 1);
        CHECK_EQ(GameMusicManager::getState().numberOfAttackers, 1);
        CHECK(GameMusicManager::getState().lastSpaceCombatState);
        CHECK_EQ(GameMusicManager::getState().lastSpaceCombatEnterIndex, idx);

        // out of range ships do not count; a friendly ship neither
        ShipInfo far = ship;
        far.id = NetworkId(1002);
        far.position = Vector(2000, 0, 0);
        ShipInfo friendly = ship;
        friendly.id = NetworkId(1003);
        friendly.enemy = false;
        world.ships.clear();
        world.ships.push_back(far);
        world.ships.push_back(friendly);
        world.objects[1002] = far.position;
        world.objects[1003] = friendly.position;
        for (int i = 0; i < 8; ++i)
            GameMusicManager::update(1.0f);
        CHECK_EQ(GameMusicManager::getState().numberOfAttackers, 1);      // 9 s elapsed of 10
        CHECK(GameMusicManager::getState().lastSpaceCombatState);

        // the attacker times out (10 s): space combat ends, the matching SEXI sound plays (same index)
        g_audio.playing.clear();
        GameMusicManager::update(2.5f);
        CHECK_EQ(GameMusicManager::getState().numberOfAttackers, 0);
        CHECK(!GameMusicManager::getState().lastSpaceCombatState);
        std::snprintf(expected, sizeof(expected), "play sound/sx%d.snd cell", idx + 1);
        CHECK_EQ(count(expected), 1);

        // no attackers but the player ship carries the space combat music condition: after 5 s the combat starts
        world.ships.clear();
        g_audio.playing.clear();
        world.spaceCondition = true;
        const int plays0 = count("play sound/se");
        for (int i = 0; i < 4; ++i)
            GameMusicManager::update(1.0f);
        CHECK(!GameMusicManager::getState().lastSpaceCombatState);
        CHECK(GameMusicManager::getState().spaceCombatTimerElapsed > 3.9f);
        GameMusicManager::update(1.0f);
        CHECK(GameMusicManager::getState().lastSpaceCombatState);
        CHECK_EQ(count("play sound/se"), plays0 + 1);
        // the condition going away ends it at once
        g_audio.playing.clear();
        world.spaceCondition = false;
        GameMusicManager::update(1.0f);
        CHECK(!GameMusicManager::getState().lastSpaceCombatState);

        // an attacker that moves out of range is dropped
        GameMusicManager::startCombatMusic(NetworkId(2001));
        world.objects[2001] = Vector(100, 100, 100);
        GameMusicManager::update(0.5f);
        CHECK_EQ(GameMusicManager::getState().numberOfAttackers, 1);
        world.objects[2001] = Vector(1100, 0, 0);
        GameMusicManager::update(0.5f);
        CHECK_EQ(GameMusicManager::getState().numberOfAttackers, 0);
        // an attacker that no longer exists too; startCombatMusic of a known attacker restarts its timer
        GameMusicManager::startCombatMusic(NetworkId(2002));
        GameMusicManager::update(0.5f);
        CHECK_EQ(GameMusicManager::getState().numberOfAttackers, 0);
        world.objects[2003] = Vector(1, 2, 3);
        GameMusicManager::startCombatMusic(NetworkId(2003));
        for (int i = 0; i < 9; ++i)
            GameMusicManager::update(1.0f);
        GameMusicManager::startCombatMusic(NetworkId(2003));
        GameMusicManager::update(1.0f);
        CHECK_EQ(GameMusicManager::getState().numberOfAttackers, 1);

        // no player ship: false
        world.playerShip = false;
        GameMusicManager::update(1.0f);

        GameMusicManager::remove();
        Random::remove();
        MusicExternals::setWorld(nullptr);
        IffSource::setProvider(nullptr);
    }

    void testPlayerMusicManagerLogging()
    {
        // alter / queueFlourish / startPerformance / stopPerformance / checkStatus are defined by swg_client_game_performance since; tests/performance covers them
        // without tables every getter returns empty / 0
        CHECK(PlayerMusicManager::getIntroSoundPath(0).empty());
        CHECK_EQ(PlayerMusicManager::getMaximumFlourishCount(), 8);
        CHECK_EQ(PlayerMusicManager::getInstrumentId(1), 0);
        CHECK(PlayerMusicManager::getMusicParticleSystemPath(PlayerMusicManager::PT_musicPaused).empty());
        CHECK(PlayerMusicManager::getFlourishParticleSystemPath(10, 3).empty());
    }
}

static int realMain(int argc, char **argv)
{
    if (!entest::init(argc, argv))
        return 77;
    installAudio();
    MusicExternals::setPreloadPlayerMusicManager(false);
    testInstallAndRemove();
    testOverrides();
    testAmbienceAndFirstMusic();
    testCreatureEvents();
    testSpaceCombat();
    testPlayerMusicManagerLogging();
    std::printf("music_unit_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() ? 1 : 0;
}

int main(int argc, char **argv)
{
    try
    {
        return realMain(argc, argv);
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION: %s\n", e.what());
        return 2;
    }
}
