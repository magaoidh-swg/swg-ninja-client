// GameMusicBindings.cpp -- see GameMusicBindings.h.
#include "GameMusicBindings.h"

#include "CachedNetworkId.h"
#include "ClientObject.h"
#include "ClientProceduralTerrainAppearance.h"
#include "ClientTerrainCollaborators.h"
#include "CreatureObject.h"
#include "Game.h"
#include "GroundEnvironment.h"
#include "InteriorEnvironmentBlock.h"
#include "MusicExternals.h"
#include "Object.h"
#include "ObjectAudioAdapter.h"
#include "ShipObject.h"
#include "TerrainObject.h"

namespace
{
    const unsigned kConditionSpaceCombatMusic = 1u << 24;            // (*(byte *)(ship + 0x38f) & 1): TangibleObject +0x38c bit 24

    class GameWorld : public GameMusicWorld
    {
    public:
        virtual bool hasTerrainObject() const { return TerrainObject::getInstance() != nullptr; }         // calls this copy; is an identical body

        virtual const EnvironmentBlock *getCurrentEnvironmentBlock() const
        {
            const GroundEnvironment *const environment = environmentOfAppearance();
            return environment ? environment->getCurrentEnvironmentBlock() : nullptr;
        }

        virtual InteriorBlock getCurrentInteriorEnvironmentBlock() const
        {
            const GroundEnvironment *const environment = environmentOfAppearance();
            return environment ? environment->getCurrentInteriorEnvironmentBlock() : nullptr;
        }

        virtual const CrcString *getInteriorDayAmbientSoundTemplateName(InteriorBlock block) const
        {
            return block ? static_cast<const InteriorEnvironmentBlock *>(block)->getDayAmbientSoundTemplateName() : nullptr;
        }
        virtual const CrcString *getInteriorNightAmbientSoundTemplateName(InteriorBlock block) const
        {
            return block ? static_cast<const InteriorEnvironmentBlock *>(block)->getNightAmbientSoundTemplateName() : nullptr;
        }
        virtual const CrcString *getInteriorFirstMusicSoundTemplateName(InteriorBlock block) const
        {
            return block ? static_cast<const InteriorEnvironmentBlock *>(block)->getFirstMusicSoundTemplateName() : nullptr;
        }

        virtual bool isDay() const
        {
            const TerrainObject *const terrain = TerrainObject::getInstance();
            return terrain ? terrain->isDay() : true;
        }

        virtual bool isReferenceObjectInWorldCell(const Object *referenceObject) const
        {
            return referenceObject ? referenceObject->isInWorldCell() : true;
        }

        virtual const AudioCell *getReferenceObjectParentCell(const Object *referenceObject) const
        {
            const AudioObject *const adapter = ObjectAudio::adapterFor(referenceObject);
            return adapter ? adapter->getParentCell() : &AudioCell::world();
        }

        virtual bool isSpace() const { return Game::isSpace(); }

        virtual bool getReferenceCreatureState(const Object *referenceObject, int &visualPosture, bool &inCombat) const
        {
            const ClientObject *const clientObject = referenceObject ? referenceObject->asClientObject() : nullptr;
            const CreatureObject *const creature = clientObject ? clientObject->asCreatureObject() : nullptr;
            if (!creature)
                return false;
            visualPosture = creature->getVisualPosture();                                                  // +0x3d4
            inCombat = creature->hasState(CreatureObject::S_combat);
            return true;
        }

        virtual bool getPlayerContainingShipPosition(Vector &position_w) const
        {
            const ShipObject *const ship = ShipObject::getPlayerContainingShip();
            if (!ship)
                return false;
            position_w = ship->getPosition_w();
            return true;
        }

        virtual bool playerShipHasSpaceCombatMusicCondition() const
        {
            const ShipObject *const ship = ShipObject::getPlayerContainingShip();
            return ship && ship->hasCondition(kConditionSpaceCombatMusic);
        }

        virtual bool getObjectPosition(const NetworkId &id, Vector &position_w) const
        {
            const CachedNetworkId cached(id);
            const Object *const object = cached.getObject();
            if (!object)
                return false;
            position_w = object->getPosition_w();
            return true;
        }

        // GameMusicManager::computeWaterVolume
        virtual bool getReferenceObjectPosition(const Object *referenceObject, Vector &position_w) const   // Object::getTransform_o2w: matrix +0xc / +0x1c / +0x2c
        {
            if (!referenceObject)
                return false;
            position_w = referenceObject->getPosition_w();
            return true;
        }
        virtual int calculateChunkX(const Vector &position_w) const
        {
            const TerrainObject *const terrain = TerrainObject::getInstance();
            return terrain ? terrain->calculateChunkX(position_w) : 0;
        }
        virtual int calculateChunkZ(const Vector &position_w) const
        {
            const TerrainObject *const terrain = TerrainObject::getInstance();
            return terrain ? terrain->calculateChunkZ(position_w) : 0;
        }
        virtual bool getWater(int chunkX, int chunkZ) const
        {
            const TerrainObject *const terrain = TerrainObject::getInstance();
            return terrain && terrain->getWater(chunkX, chunkZ);
        }

        virtual int getNumberOfShipsTargetingPlayer() const { return static_cast<int>(ShipObject::getShipsTargetingPlayer().size()); }

        virtual bool getShipTargetingPlayer(int index, NetworkId &id, bool &isEnemy, Vector &position_w) const
        {
            const ShipObject::ShipVector &ships = ShipObject::getShipsTargetingPlayer();
            if (index < 0 || index >= static_cast<int>(ships.size()) || !ships[static_cast<size_t>(index)])
                return false;
            const ShipObject *const ship = ships[static_cast<size_t>(index)];
            id = ship->getNetworkId();
            isEnemy = ship->isEnemyFlagSet();
            position_w = ship->getPosition_w();
            return true;
        }

    private:
        // dynamic_cast<ClientProceduralTerrainAppearance const *>(terrainObject->getAppearance), then its GroundEnvironment (+0x1d0)
        static const GroundEnvironment *environmentOfAppearance()
        {
            const TerrainObject *const terrain = TerrainObject::getInstance();
            if (!terrain)
                return nullptr;
            const ClientProceduralTerrainAppearance *const appearance = dynamic_cast<const ClientProceduralTerrainAppearance *>(terrain->getAppearance());
            if (!appearance)
                return nullptr;
            return ClientTerrainCollaborators::getInstance().getEnvironment();
        }
    };

    const GameWorld s_world;
}

const GameMusicWorld &GameMusicBindings::world() { return s_world; }

void GameMusicBindings::install(const ConfigFile *config)
{
    MusicExternals::setWorld(&s_world);
    if (config)
        MusicExternals::setConfigFile(config);
}

void GameMusicBindings::remove() { MusicExternals::setWorld(nullptr); }
