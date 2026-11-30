// MusicExternals.h -- the seams between the clientGame music managers (this package) and the neighbouring packages that are NOT part of it.
//
#ifndef SWG_CLIENT_GAME_MUSIC_MUSICEXTERNALS_H
#define SWG_CLIENT_GAME_MUSIC_MUSICEXTERNALS_H

#include "AudioObject.h"
#include "AudioTypes.h"
#include "NetworkId.h"
#include "Vector.h"

class ConfigFile;
class CrcString;
class EnvironmentBlock;
class Object;
struct AudioCell;

// ---------------------------------------------------------------------------------------------------------------------
// The slice of the world GameMusicManager::update and its helpers (space combat state) read.
class GameMusicWorld
{
public:
    virtual ~GameMusicWorld() {}

    // opaque identity of a clientObject InteriorEnvironmentBlock (only its identity and its sound names matter here)
    typedef const void *InteriorBlock;

    // TerrainObject::getInstance != null
    virtual bool hasTerrainObject() const = 0;
    // dynamic_cast<ClientProceduralTerrainAppearance const *>(terrainObject->getAppearance) then getCurrentEnvironmentBlock
    // null when the appearance is something else
    virtual const EnvironmentBlock *getCurrentEnvironmentBlock() const = 0;
    // getCurrentInteriorEnvironmentBlock
    virtual InteriorBlock getCurrentInteriorEnvironmentBlock() const = 0;
    // InteriorEnvironmentBlock::getDayAmbientSoundTemplateName / getNightAmbientSoundTemplateName / getFirstMusicSoundTemplateName
    virtual const CrcString *getInteriorDayAmbientSoundTemplateName(InteriorBlock block) const = 0;
    virtual const CrcString *getInteriorNightAmbientSoundTemplateName(InteriorBlock block) const = 0;
    virtual const CrcString *getInteriorFirstMusicSoundTemplateName(InteriorBlock block) const = 0;
    // TerrainObject::isDay
    virtual bool isDay() const = 0;
    // Object::isInWorldCell of the reference object
    virtual bool isReferenceObjectInWorldCell(const Object *referenceObject) const = 0;
    // Object::getParentCell of the reference object
    virtual const AudioCell *getReferenceObjectParentCell(const Object *referenceObject) const = 0;
    // Game::isSpace
    virtual bool isSpace() const = 0;
    // dynamic_cast<CreatureObject const *>(referenceObject): false when it is not a creature.  visualPosture = CreatureObject+0x3d4 (Postures:
    // 13 incapacitated, 14 dead), inCombat = CreatureObject::getState(States::Combat) with argument 1
    virtual bool getReferenceCreatureState(const Object *referenceObject, int &visualPosture, bool &inCombat) const = 0;

    // the inputs of (space combat music)
    // Game::getPlayerContainingShip: false when the player is in no ship
    virtual bool getPlayerContainingShipPosition(Vector &position_w) const = 0;
    // (*(byte*)(playerShip + 0x38f) & 1): TangibleObject::C_spaceCombatMusic
    virtual bool playerShipHasSpaceCombatMusicCondition() const = 0;
    // CachedNetworkId::getObject + Object::getTransform_o2w position: false when the object does not exist (any more)
    virtual bool getObjectPosition(const NetworkId &id, Vector &position_w) const = 0;
    // the ShipObject vector of (ships targeting the player): ship i, its id, isEnemy and position
    virtual int getNumberOfShipsTargetingPlayer() const = 0;
    virtual bool getShipTargetingPlayer(int index, NetworkId &id, bool &isEnemy, Vector &position_w) const = 0;

    // the inputs of (computeWaterVolume)
    // Object::getTransform_o2w translation (matrix +0xc / +0x1c / +0x2c) of the reference object (Watcher); false without a reference object.
    // The defaults answer "no terrain" (volume 0), so a world written before keeps working.
    virtual bool getReferenceObjectPosition(const Object *referenceObject, Vector &position_w) const { (void)referenceObject; (void)position_w; return false; }
    // TerrainObject::calculateChunkX / calculateChunkZ (slots 61 / 62 of the appearance) and TerrainObject::getWater(chunkX, chunkZ) (slot 51)
    virtual int calculateChunkX(const Vector &position_w) const { (void)position_w; return 0; }
    virtual int calculateChunkZ(const Vector &position_w) const { (void)position_w; return 0; }
    virtual bool getWater(int chunkX, int chunkZ) const { (void)chunkX; (void)chunkZ; return false; }
};

namespace MusicExternals
{
    // the clientAudio calls of the managers (the defaults call Audio / SoundTemplateList; tests install recorders)
    struct AudioHooks
    {
        // Audio::playSound(char const *, AudioCell const *) family
        SoundId (*playSound)(const char *path, const AudioCell *parentCell);
        // Audio::stopSound(SoundId const &, float)
        void (*stopSound)(const SoundId &soundId, float fadeOutTime);
        // SoundId::isValid
        bool (*isSoundValid)(const SoundId &soundId);
        // Audio::isSoundPlaying
        bool (*isSoundPlaying)(const SoundId &soundId);
        // verifySoundTemplate: the template exists, is not infinitely looping and has no attenuation (2d)
        bool (*verifySoundTemplate)(const char *soundTemplateName);
        // SoundTemplateList::preload
        void (*preloadSoundTemplate)(const char *fileName);
        // PreloadedAssetManager (GameMusicManager::install calls it for every sound template it reads): SoundTemplateList::fetch
        // without an existence test, the reference kept in the PreloadedAssetManager's sound template list.  The default keeps it in
        // a list of this module; releasePreloadedAssetSoundTemplates() is the release half of PreloadedAssetManager::remove (not in this package).
        void (*preloadAssetSoundTemplate)(const char *fileName);
    };
    AudioHooks &audio();
    void resetAudioHooks();
    int getNumberOfPreloadedAssetSoundTemplates();
    void releasePreloadedAssetSoundTemplates();

    // the world GameMusicManager::update talks to (not owned); nullptr restores the "no terrain" default world
    void setWorld(const GameMusicWorld *world);
    const GameMusicWorld &world();

    // ConfigClientGame::getPreloadPlayerMusicManager ([ClientGame] preloadPlayerMusicManager, default true)
    void setConfigFile(const ConfigFile *config);
    bool getPreloadPlayerMusicManager();
    void setPreloadPlayerMusicManager(bool preload);       // test / owner override

    // the performance library (musicians and performance particle systems of PlayerMusicManager) registers its tear down here; PlayerMusicManager::remove
    // runs it (the Musician destructor call)
    void setPerformanceRemoveHook(void (*hook)());
    void runPerformanceRemoveHook();

    // log "UNIMPLEMENTED: <what>" once per distinct text (never silently succeeds)
    void unimplemented(const char *what);
    bool wasUnimplementedLogged(const char *what);
    void resetUnimplementedLog();
}

#endif
