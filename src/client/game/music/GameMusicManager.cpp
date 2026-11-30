// GameMusicManager.cpp -- see GameMusicManager.h.
#include "GameMusicManager.h"

#include "CrcStrings.h"
#include "EnvironmentBlock.h"
#include "Iff.h"
#include "IffSource.h"
#include "NetworkId.h"
#include "Object.h"
#include "Random.h"
#include "Tag.h"
#include "Watcher.h"

#include <cstring>
#include <map>
#include <vector>

namespace
{
    const float ms_soundFadeOutTime = 1.0f;                     // the fade out time passed to every Audio::stopSound call
    const float ms_attackerTimeout = 10.0f;
    const float ms_spaceCombatMusicMinDistanceSquared = 1048576.0f;
    const float ms_spaceCombatStateTimerDuration = 5.0f;

    const Tag TAG_GMUS = TAG(G, M, U, S);
    const Tag TAG_0000 = TAG_STR("0000");
    const Tag TAG_DETH = TAG(D, E, T, H);
    const Tag TAG_ENTR = TAG(E, N, T, R);
    const Tag TAG_EXIT = TAG(E, X, I, T);
    const Tag TAG_INCP = TAG(I, N, C, P);
    const Tag TAG_SENT = TAG(S, E, N, T);
    const Tag TAG_SEXI = TAG(S, E, X, I);
    const Tag TAG_WATR = TAG(W, A, T, R);

    const int kPostureIncapacitated = 13;                       // 0xd
    const int kPostureDead = 14;                                // 0xe
    const int kPostureInvalid = 0xff;

    typedef std::vector<PersistentCrcString *> StringList;
    typedef std::vector<const EnvironmentBlock *> EnvironmentBlockList;
    typedef std::vector<GameMusicWorld::InteriorBlock> InteriorBlockList;

    struct Attacker
    {
        float duration;         // +0x20
        float elapsed;          // +0x24
    };
    typedef std::map<NetworkId, Attacker> AttackerMap;              // key: CachedNetworkId, ordered by NetworkId

    Watcher<Object> ms_referenceObject;

    const char *ms_currentAmbient1SoundTemplateName;
    SoundId ms_currentAmbient1SoundId;
    const char *ms_currentAmbient2SoundTemplateName;
    SoundId ms_currentAmbient2SoundId;
    const char *ms_currentSoundSoundTemplateName;
    SoundId ms_currentSoundSoundId;
    const char *ms_currentMusicSoundTemplateName;
    SoundId ms_currentMusicSoundId;
    const char *ms_currentWaterSoundTemplateName;
    SoundId ms_currentWaterSoundId;
    bool ms_overrideMusic;

    EnvironmentBlockList ms_environmentBlockFirstPlayedList;
    InteriorBlockList ms_interiorEnvironmentBlockFirstPlayedList;
    StringList ms_combatDeathList;
    StringList ms_combatEnterList;
    StringList ms_combatExitList;
    StringList ms_combatIncapacitationList;
    StringList ms_spaceCombatEnterList;
    StringList ms_spaceCombatExitList;
    PersistentCrcString *ms_waterSoundTemplateName;

    int ms_event;
    int ms_lastPosture;
    bool ms_lastCombatState;
    bool ms_lastDay;
    bool ms_lastSpaceCombatState;
    unsigned ms_lastSpaceCombatEnterIndex;
    float ms_spaceCombatStateTimerElapsed;
    AttackerMap ms_attackerMap;

    void skipCurrentBlock(Iff &iff)
    {
        if (iff.isCurrentForm())
        {
            iff.enterForm();
            iff.exitForm();
        }
        else
        {
            iff.enterChunk();
            iff.exitChunk();
        }
    }

    void addName(Iff &iff, Tag tag, StringList &list)
    {
        iff.enterChunk(tag);
        const std::string name = iff.read_string();
        MusicExternals::audio().preloadAssetSoundTemplate(name.c_str());   // PreloadedAssetManager
        list.push_back(new PersistentCrcString(name.c_str(), true));
        iff.exitChunk();
    }

    void deleteAll(StringList &list)
    {
        for (size_t i = 0; i < list.size(); ++i)
            delete list[i];
        list.clear();
    }

    void stopIfValid(const SoundId &soundId)
    {
        if (MusicExternals::audio().isSoundValid(soundId))
            MusicExternals::audio().stopSound(soundId, ms_soundFadeOutTime);
    }

    // random pick of the lists of cases 1 / 2 / 5 / 6: a single entry is taken as it is (no random number is drawn)
    const char *pickRandom(const StringList &list)
    {
        if (list.empty())
            return nullptr;
        if (list.size() < 2)
            return list[0]->getString();
        const int32_t r = Random::random();
        return list[static_cast<size_t>(r % static_cast<int32_t>(list.size()))]->getString();
    }

    // the name of a CrcString that may be empty: null when it has no characters
    const char *nonEmptyName(const CrcString *name)
    {
        if (!name)
            return nullptr;
        const char *string = name->getString();
        if (!string || !*string)
            return nullptr;
        return string;
    }

    SoundId playOrNone(const char *name, const AudioCell *cell)
    {
        if (name && *name)
            return MusicExternals::audio().playSound(name, cell);
        return SoundId(0);
    }

    bool determineSpaceCombatState(float elapsedTime)
    {
        const GameMusicWorld &world = MusicExternals::world();
        Vector player;
        if (!world.getPlayerContainingShipPosition(player))
            return false;

        // attackers that expired, vanished or went out of range are dropped (the timer of an existing object runs even for the last frame)
        for (AttackerMap::iterator i = ms_attackerMap.begin(); i != ms_attackerMap.end();)
        {
            Vector attacker;
            bool remove = !world.getObjectPosition(i->first, attacker);
            if (!remove)
            {
                const float elapsed = i->second.elapsed;
                i->second.elapsed = elapsedTime + elapsed;
                if (i->second.duration <= elapsedTime + elapsed)
                    remove = true;
                else
                {
                    const float dx = attacker.x - player.x;
                    const float dy = attacker.y - player.y;
                    const float dz = attacker.z - player.z;
                    if (ms_spaceCombatMusicMinDistanceSquared < dx * dx + dy * dy + dz * dz)
                        remove = true;
                }
            }
            if (remove)
                ms_attackerMap.erase(i++);
            else
                ++i;
        }

        // an enemy ship targeting the player within range makes it an attacker
        const int ships = world.getNumberOfShipsTargetingPlayer();
        for (int s = 0; s < ships; ++s)
        {
            NetworkId id;
            bool isEnemy = false;
            Vector shipPosition;
            if (!world.getShipTargetingPlayer(s, id, isEnemy, shipPosition))
                continue;
            if (!isEnemy)
                continue;
            const float dx = shipPosition.x - player.x;
            const float dy = shipPosition.y - player.y;
            const float dz = shipPosition.z - player.z;
            if (dx * dx + dy * dy + dz * dz < ms_spaceCombatMusicMinDistanceSquared)
            {
                GameMusicManager::startCombatMusic(id);
                break;
            }
        }

        if (!ms_attackerMap.empty())
            return true;

        const bool enemiesTargetingPlayer = world.playerShipHasSpaceCombatMusicCondition();
        if (!ms_lastSpaceCombatState)
        {
            if (enemiesTargetingPlayer)
            {
                if (ms_spaceCombatStateTimerElapsed + elapsedTime < ms_spaceCombatStateTimerDuration)
                {
                    ms_spaceCombatStateTimerElapsed = ms_spaceCombatStateTimerElapsed + elapsedTime;
                    return false;
                }
                ms_spaceCombatStateTimerElapsed = 0.0f;
                return true;
            }
        }
        else if (!enemiesTargetingPlayer)
            return false;
        ms_spaceCombatStateTimerElapsed = 0.0f;
        return ms_lastSpaceCombatState;
    }
}

void GameMusicManager::install()
{
    Iff iff;
    if (!IffSource::open("scene/game_music_manager.iff", iff, true))
        return;
    iff.enterForm(TAG_GMUS);
    iff.enterForm(TAG_0000);
    while (!iff.atEndOfForm())
    {
        const Tag name = iff.getCurrentName();
        if (iff.isCurrentChunk() && name == TAG_INCP)
            addName(iff, TAG_INCP, ms_combatIncapacitationList);
        else if (iff.isCurrentChunk() && name == TAG_DETH)
            addName(iff, TAG_DETH, ms_combatDeathList);
        else if (iff.isCurrentChunk() && name == TAG_ENTR)
            addName(iff, TAG_ENTR, ms_combatEnterList);
        else if (iff.isCurrentChunk() && name == TAG_EXIT)
            addName(iff, TAG_EXIT, ms_combatExitList);
        else if (iff.isCurrentChunk() && name == TAG_SENT)
            addName(iff, TAG_SENT, ms_spaceCombatEnterList);
        else if (iff.isCurrentChunk() && name == TAG_SEXI)
            addName(iff, TAG_SEXI, ms_spaceCombatExitList);
        else if (iff.isCurrentChunk() && name == TAG_WATR)
        {
            iff.enterChunk(TAG_WATR);
            const std::string waterName = iff.read_string();
            MusicExternals::audio().preloadAssetSoundTemplate(waterName.c_str());   // PreloadedAssetManager
            delete ms_waterSoundTemplateName;
            ms_waterSoundTemplateName = new PersistentCrcString(waterName.c_str(), true);
            iff.exitChunk();
        }
        else
            skipCurrentBlock(iff);
    }
    iff.exitForm();
    iff.exitForm();
}

void GameMusicManager::remove()
{
    ms_referenceObject = static_cast<Object *>(nullptr);

    ms_currentAmbient1SoundTemplateName = nullptr;
    stopIfValid(ms_currentAmbient1SoundId);
    ms_currentAmbient2SoundTemplateName = nullptr;
    stopIfValid(ms_currentAmbient2SoundId);
    ms_currentSoundSoundTemplateName = nullptr;
    stopIfValid(ms_currentSoundSoundId);
    ms_currentMusicSoundTemplateName = nullptr;
    stopIfValid(ms_currentMusicSoundId);
    ms_currentWaterSoundTemplateName = nullptr;
    stopIfValid(ms_currentWaterSoundId);

    ms_environmentBlockFirstPlayedList.clear();
    ms_interiorEnvironmentBlockFirstPlayedList.clear();
    deleteAll(ms_combatDeathList);
    deleteAll(ms_combatEnterList);
    deleteAll(ms_combatExitList);
    deleteAll(ms_combatIncapacitationList);
    deleteAll(ms_spaceCombatEnterList);
    deleteAll(ms_spaceCombatExitList);
    delete ms_waterSoundTemplateName;
    ms_waterSoundTemplateName = nullptr;

    ms_event = E_none;
    ms_lastPosture = kPostureInvalid;
    ms_lastCombatState = false;
    ms_lastDay = false;
    ms_lastSpaceCombatState = false;
    ms_overrideMusic = false;
}

void GameMusicManager::setReferenceObject(const Object *referenceObject)
{
    ms_referenceObject = const_cast<Object *>(referenceObject);
}

void GameMusicManager::setMusicTrackOverride(const char *soundTemplateName)
{
    if (MusicExternals::audio().verifySoundTemplate(soundTemplateName))
    {
        stopIfValid(ms_currentMusicSoundId);
        if (soundTemplateName && *soundTemplateName)
            ms_currentMusicSoundId = MusicExternals::audio().playSound(soundTemplateName, nullptr);
        ms_overrideMusic = true;
    }
}

void GameMusicManager::setSoundTrackOverride(const char *soundTemplateName)
{
    if (MusicExternals::audio().verifySoundTemplate(soundTemplateName))
    {
        stopIfValid(ms_currentSoundSoundId);
        if (soundTemplateName && *soundTemplateName)
            ms_currentSoundSoundId = MusicExternals::audio().playSound(soundTemplateName, nullptr);
    }
}

// a known attacker restarts its timer, a new one gets a 10 second timer
void GameMusicManager::startCombatMusic(const NetworkId &attacker)
{
    AttackerMap::iterator i = ms_attackerMap.find(attacker);
    if (i != ms_attackerMap.end())
    {
        i->second.elapsed = 0.0f;
        return;
    }
    Attacker entry;
    entry.duration = ms_attackerTimeout;
    entry.elapsed = 0.0f;
    ms_attackerMap.insert(AttackerMap::value_type(attacker, entry));
}

// the share of water in the 5 x 5 chunk neighbourhood of the reference object.  The original (no caller in the retail exe: update does not use it) reads
// the translation of the reference object's world transform twice (calculateChunkX, calculateChunkZ of the TerrainObject), then walks
// z = chunkZ - 2 .. chunkZ + 2 and x = chunkX - 2 .. chunkX + 2 (TerrainObject::getWater(x, z)), adding one to the sample count per chunk.  The count is halved
// (signed division: 25 / 2 = 12) and the water count is limited to it, so the result is min(water, 12) / 12 and reaches 1.0 with half of the window under water.
// The result of the original is an x87 value (fild / fdiv, returned in st0): the quotient of two small integers, rounded to the float of the caller.
// Deviation: without a reference object the original reads through a null Watcher (access violation); this one answers 0.
float GameMusicManager::computeWaterVolume()
{
    const GameMusicWorld &world = MusicExternals::world();
    if (!world.hasTerrainObject())
        return 0.0f;
    const Object *const referenceObject = ms_referenceObject.getPointer();
    Vector position_w;
    if (!world.getReferenceObjectPosition(referenceObject, position_w))
        return 0.0f;
    const int chunkX = world.calculateChunkX(position_w);
    const int chunkZ = world.calculateChunkZ(position_w);                               // the original reads the transform again: same value

    int sampleCount = 0;                                                                // local_1c
    int waterCount = 0;                                                                 // local_8
    for (int z = chunkZ - 2; z <= chunkZ + 2; ++z)
    {
        sampleCount += 1 + ((chunkX + 2) - (chunkX - 2));
        for (int x = chunkX - 2; x <= chunkX + 2; ++x)
            if (world.getWater(x, z))
                ++waterCount;
    }
    sampleCount /= 2;
    if (sampleCount == 0)
        return 0.0f;
    if (sampleCount < waterCount)
        waterCount = sampleCount;
    return static_cast<float>(static_cast<double>(waterCount) / static_cast<double>(sampleCount));
}

void GameMusicManager::update(float elapsedTime)
{
    const GameMusicWorld &world = MusicExternals::world();
    if (!world.hasTerrainObject())
        return;

    const Object *const referenceObject = ms_referenceObject.getPointer();
    const EnvironmentBlock *const currentEnvironmentBlock = world.getCurrentEnvironmentBlock();
    const GameMusicWorld::InteriorBlock currentInteriorEnvironmentBlock = world.getCurrentInteriorEnvironmentBlock();
    const bool haveBlocks = currentEnvironmentBlock != nullptr && currentInteriorEnvironmentBlock != nullptr;
    const AudioCell *const cell = world.getReferenceObjectParentCell(referenceObject);

    //-- ambience 1
    if (haveBlocks)
    {
        const bool inWorldCell = world.isReferenceObjectInWorldCell(referenceObject);
        const bool day = world.isDay();
        const CrcString *source;
        if (inWorldCell)
            source = day ? currentEnvironmentBlock->getDay1AmbientSoundTemplateName() : currentEnvironmentBlock->getNight1AmbientSoundTemplateName();
        else
            source = day ? world.getInteriorDayAmbientSoundTemplateName(currentInteriorEnvironmentBlock)
                         : world.getInteriorNightAmbientSoundTemplateName(currentInteriorEnvironmentBlock);
        const char *const playAmbientSoundTemplateName = source ? source->getString() : nullptr;
        if (ms_currentAmbient1SoundTemplateName != playAmbientSoundTemplateName)
        {
            stopIfValid(ms_currentAmbient1SoundId);
            ms_currentAmbient1SoundTemplateName = playAmbientSoundTemplateName;
            ms_currentAmbient1SoundId = playOrNone(playAmbientSoundTemplateName, cell);
        }
    }

    //-- ambience 2 (only outside buildings)
    if (haveBlocks)
    {
        const char *playAmbientSoundTemplateName = nullptr;
        if (world.isReferenceObjectInWorldCell(referenceObject))
        {
            const CrcString *source = world.isDay() ? currentEnvironmentBlock->getDay2AmbientSoundTemplateName() : currentEnvironmentBlock->getNight2AmbientSoundTemplateName();
            playAmbientSoundTemplateName = source ? source->getString() : nullptr;
        }
        if (ms_currentAmbient2SoundTemplateName != playAmbientSoundTemplateName)
        {
            stopIfValid(ms_currentAmbient2SoundId);
            ms_currentAmbient2SoundTemplateName = playAmbientSoundTemplateName;
            ms_currentAmbient2SoundId = playOrNone(playAmbientSoundTemplateName, cell);
        }
    }

    //-- music: a script override suppresses the events until it stops playing
    if (ms_overrideMusic)
    {
        if (MusicExternals::audio().isSoundValid(ms_currentMusicSoundId) && MusicExternals::audio().isSoundPlaying(ms_currentMusicSoundId))
            return;
        ms_overrideMusic = false;
        return;
    }

    //-- events
    if (world.isSpace())
    {
        const bool spaceCombatState = determineSpaceCombatState(elapsedTime);
        const bool changed = spaceCombatState != ms_lastSpaceCombatState;
        ms_lastSpaceCombatState = spaceCombatState;
        if (changed)
            ms_event = spaceCombatState ? E_spaceEnter : E_spaceExit;
    }
    else
    {
        int posture = 0;
        bool combat = false;
        if (world.getReferenceCreatureState(referenceObject, posture, combat))
        {
            const bool day = world.isDay();
            bool checkStates = false;
            if (posture == kPostureIncapacitated)
            {
                if (ms_lastPosture == kPostureIncapacitated)
                    checkStates = true;
                else
                    ms_event = E_incapacitation;
            }
            else
            {
                if (posture != kPostureDead || ms_lastPosture == kPostureDead)
                    checkStates = true;
                else
                    ms_event = E_death;
            }
            if (checkStates)
            {
                if (combat == ms_lastCombatState)
                {
                    if (!combat && day != ms_lastDay)
                        ms_event = day ? E_sunrise : E_sunset;
                }
                else
                    ms_event = combat ? E_enter : E_exit;
            }
            ms_lastCombatState = combat;
            ms_lastDay = day;
            ms_lastPosture = posture;
        }
    }

    if (ms_event == E_none && MusicExternals::audio().isSoundValid(ms_currentMusicSoundId) && MusicExternals::audio().isSoundPlaying(ms_currentMusicSoundId))
        return;

    const char *playMusicSoundTemplateName = nullptr;
    switch (ms_event)
    {
    case E_none:
        if (haveBlocks)
        {
            if (world.isReferenceObjectInWorldCell(referenceObject))
            {
                bool found = false;
                for (size_t i = 0; i < ms_environmentBlockFirstPlayedList.size() && !found; ++i)
                    found = ms_environmentBlockFirstPlayedList[i] == currentEnvironmentBlock;
                if (!found)
                {
                    ms_environmentBlockFirstPlayedList.push_back(currentEnvironmentBlock);
                    playMusicSoundTemplateName = nonEmptyName(currentEnvironmentBlock->getFirstMusicSoundTemplateName());
                }
            }
            else
            {
                bool found = false;
                for (size_t i = 0; i < ms_interiorEnvironmentBlockFirstPlayedList.size() && !found; ++i)
                    found = ms_interiorEnvironmentBlockFirstPlayedList[i] == currentInteriorEnvironmentBlock;
                if (!found)
                {
                    ms_interiorEnvironmentBlockFirstPlayedList.push_back(currentInteriorEnvironmentBlock);
                    playMusicSoundTemplateName = nonEmptyName(world.getInteriorFirstMusicSoundTemplateName(currentInteriorEnvironmentBlock));
                }
            }
        }
        break;

    case E_enter:
        playMusicSoundTemplateName = pickRandom(ms_combatEnterList);
        break;

    case E_exit:
        playMusicSoundTemplateName = pickRandom(ms_combatExitList);
        break;

    case E_spaceEnter:
        if (!ms_spaceCombatEnterList.empty())
        {
            const int32_t r = Random::random();
            ms_lastSpaceCombatEnterIndex = static_cast<unsigned>(r % static_cast<int32_t>(ms_spaceCombatEnterList.size()));
            playMusicSoundTemplateName = ms_lastSpaceCombatEnterIndex < ms_spaceCombatEnterList.size()
                                             ? ms_spaceCombatEnterList[ms_lastSpaceCombatEnterIndex]->getString()
                                             : ms_spaceCombatEnterList[0]->getString();
        }
        break;

    case E_spaceExit:
        if (!ms_spaceCombatExitList.empty())
            playMusicSoundTemplateName = ms_lastSpaceCombatEnterIndex < ms_spaceCombatExitList.size() ? ms_spaceCombatExitList[ms_lastSpaceCombatEnterIndex]->getString()
                                                                                                       : ms_spaceCombatExitList[0]->getString();
        break;

    case E_death:
        playMusicSoundTemplateName = pickRandom(ms_combatDeathList);
        break;

    case E_incapacitation:
        playMusicSoundTemplateName = pickRandom(ms_combatIncapacitationList);
        break;

    case E_sunrise:
        if (currentEnvironmentBlock)
            playMusicSoundTemplateName = nonEmptyName(currentEnvironmentBlock->getSunriseMusicSoundTemplateName());
        break;

    case E_sunset:
        if (currentEnvironmentBlock)
            playMusicSoundTemplateName = nonEmptyName(currentEnvironmentBlock->getSunsetMusicSoundTemplateName());
        break;
    }

    stopIfValid(ms_currentMusicSoundId);
    ms_currentMusicSoundTemplateName = playMusicSoundTemplateName;
    ms_currentMusicSoundId = playOrNone(playMusicSoundTemplateName, cell);
    ms_event = E_none;
}

// ---- diagnostics ------------------------------------------------------------------------------------------------------------------------------
GameMusicManager::State GameMusicManager::getState()
{
    State s;
    s.currentAmbient1SoundTemplateName = ms_currentAmbient1SoundTemplateName;
    s.currentAmbient2SoundTemplateName = ms_currentAmbient2SoundTemplateName;
    s.currentMusicSoundTemplateName = ms_currentMusicSoundTemplateName;
    s.currentAmbient1SoundId = ms_currentAmbient1SoundId.getId();
    s.currentAmbient2SoundId = ms_currentAmbient2SoundId.getId();
    s.currentSoundSoundId = ms_currentSoundSoundId.getId();
    s.currentMusicSoundId = ms_currentMusicSoundId.getId();
    s.overrideMusic = ms_overrideMusic;
    s.event = ms_event;
    s.lastPosture = ms_lastPosture;
    s.lastCombatState = ms_lastCombatState;
    s.lastDay = ms_lastDay;
    s.lastSpaceCombatState = ms_lastSpaceCombatState;
    s.lastSpaceCombatEnterIndex = static_cast<int>(ms_lastSpaceCombatEnterIndex);
    s.numberOfEnterSounds = static_cast<int>(ms_combatEnterList.size());
    s.numberOfExitSounds = static_cast<int>(ms_combatExitList.size());
    s.numberOfDeathSounds = static_cast<int>(ms_combatDeathList.size());
    s.numberOfIncapacitationSounds = static_cast<int>(ms_combatIncapacitationList.size());
    s.numberOfSpaceEnterSounds = static_cast<int>(ms_spaceCombatEnterList.size());
    s.numberOfSpaceExitSounds = static_cast<int>(ms_spaceCombatExitList.size());
    s.numberOfEnvironmentBlocksPlayed = static_cast<int>(ms_environmentBlockFirstPlayedList.size());
    s.numberOfInteriorBlocksPlayed = static_cast<int>(ms_interiorEnvironmentBlockFirstPlayedList.size());
    s.numberOfAttackers = static_cast<int>(ms_attackerMap.size());
    s.spaceCombatTimerElapsed = ms_spaceCombatStateTimerElapsed;
    return s;
}

namespace
{
    const char *at(const StringList &list, int index)
    {
        return index >= 0 && index < static_cast<int>(list.size()) ? list[static_cast<size_t>(index)]->getString() : nullptr;
    }
}

const char *GameMusicManager::getCombatEnterSound(int index) { return at(ms_combatEnterList, index); }
const char *GameMusicManager::getCombatExitSound(int index) { return at(ms_combatExitList, index); }
const char *GameMusicManager::getDeathSound(int index) { return at(ms_combatDeathList, index); }
const char *GameMusicManager::getIncapacitationSound(int index) { return at(ms_combatIncapacitationList, index); }
const char *GameMusicManager::getSpaceEnterSound(int index) { return at(ms_spaceCombatEnterList, index); }
const char *GameMusicManager::getSpaceExitSound(int index) { return at(ms_spaceCombatExitList, index); }
const char *GameMusicManager::getWaterSound() { return ms_waterSoundTemplateName ? ms_waterSoundTemplateName->getString() : nullptr; }
void GameMusicManager::setEvent(int event) { ms_event = event; }
