// see TerrainSeams.h
#include "TerrainSeams.h"

#include "ClientEffectExternals.h"
#include "CommandCppFuncs.h"
#include "CreatureBuildingExternals.h"
#include "CreatureObject.h"
#include "Footprint.h"
#include "LotManager.h"
#include "ObjectExternals.h"
#include "ParticleExternals.h"
#include "PlayerControlExternals.h"
#include "SharedObjectTemplate.h"
#include "StructureSeams.h"
#include "TerrainObject.h"
#include "WanderController.h"

namespace
{
    inline const TerrainObject *terrain() { return TerrainObject::getConstInstance(); }
    inline TerrainObject *mutableTerrain() { return TerrainObject::getInstance(); }

    // the first 0x1c bytes of the sharedCollision CollisionInfo that the terrain queries fill (see TerrainObject.cpp)
    struct CollisionInfoLayout
    {
        const Object *object;
        Vector        point;
        Vector        normal;
        float         distance;
    };

    // ---- ObjectExternals ----------------------------------------------------------------------------------------------------------
    bool terrainIsInstalled() { return TerrainObject::getInstance() != nullptr; }
    void terrainPlaceObject(Object *object, bool alignToTerrain, bool useTemplateSnap)
    {
        if (TerrainObject *const t = mutableTerrain())
            t->placeObject(*object, alignToTerrain, useTemplateSnap);
    }
    bool objectTemplateSnapsToTerrain(const ObjectTemplate *objectTemplate)
    {
        const SharedObjectTemplate *const shared = dynamic_cast<const SharedObjectTemplate *>(objectTemplate);
        return shared && shared->getSnapToTerrain();
    }

    // ---- ParticleExternals ----------------------------------------------------------------------------------------------------------
    class TerrainParticleWorld : public ParticleWorld
    {
    public:
        virtual bool hasTerrain() const { return terrain() != nullptr; }
        virtual bool getTerrainHeight(const Vector &position_w, float &height_w, Vector &normal_w) const
        {
            return terrain() && terrain()->getHeight(position_w, height_w, normal_w);
        }
        virtual bool getFogColor(PackedRgb &fogColor) const
        {
            if (!terrain())
                return false;
            const swg::terrain::PackedRgb fog = terrain()->getFogColor();
            fogColor = PackedRgb(fog.r, fog.g, fog.b);
            return true;
        }
        virtual bool collideTerrain(const Vector &start_w, const Vector &end_w, Vector &point_w, Vector &normal_w) const
        {
            if (!terrain())
                return false;
            CollisionInfoLayout info = { nullptr, Vector::zero, Vector::zero, 0.0f };
            if (!terrain()->collide(start_w, end_w, &info))
                return false;
            point_w = info.point;
            normal_w = info.normal;
            return true;
        }
    };
    const TerrainParticleWorld s_particleWorld;

    // ---- WanderController / CommandCppFuncs / PlayerControlExternals / CreatureBuildingExternals -------------------------------------
    bool wanderGetTerrainHeight(const Vector &position_w, float &height)
    {
        return terrain() && terrain()->getHeight(position_w, height);
    }
    bool commandGetTerrainHeightAndWater(const Vector &position, float &height, float &water)
    {
        if (!terrain() || !terrain()->getHeight(position, height))
            return false;
        float waterHeight = 0.0f;
        water = terrain()->getWaterHeight(position, waterHeight) ? waterHeight : height;            // no water table: not above the ground
        return true;
    }
    bool playerGetTerrainMapWidth(float &width)
    {
        if (!terrain())
            return false;
        width = terrain()->getMapWidthInMeters();
        return true;
    }
    bool playerGetTerrainHeightAndNormal(const Vector &position, float &height, Vector &normal)
    {
        return terrain() && terrain()->getHeight(position, height, normal);
    }
    bool isPositionValid(const Vector &position)
    {
        return !terrain() || terrain()->isWithinTerrainBoundaries(position);
    }
    // CreatureController::getGroundInfo, the terrain branch (a creature on a building / bridge floor needs the collision property).
    // Improvement ([ClientImprovements] fastObjectWork): with a record of the chunk's last answer (`reuse`, creatureGroundInfoReusing) the terrain height
    // goes through TerrainObject::getHeightReusing (the same answer, the same single entry cache); without one (the v1.0 hook) through getHeight
    bool groundInfo(const CreatureObject &creature, CreatureBuildingExternals::CreatureGroundInfo &out, FastAlters::TerrainHeightReuse *reuse)
    {
        out.onTerrain = false;
        out.swimming = false;
        out.normal = Vector::unitY;
        if (!creature.isInWorldCell() || !terrain())
            return false;
        const Vector position = creature.getTransform_o2w().getPosition_p();
        if (reuse ? terrain()->getHeightReusing(position, out.height, out.normal, *reuse) : terrain()->getHeight(position, out.height, out.normal))
        {
            out.onTerrain = true;
            float waterHeight = 0.0f;
            if (terrain()->getWaterHeight(position, waterHeight))
            {
                out.waterHeight = waterHeight;
                out.swimming = out.height < waterHeight - creature.getSwimHeight();
            }
        }
        return true;
    }
    bool creatureGroundInfo(const CreatureObject &creature, CreatureBuildingExternals::CreatureGroundInfo &out) { return groundInfo(creature, out, nullptr); }
    bool creatureGroundInfoReusing(const CreatureObject &creature, CreatureBuildingExternals::CreatureGroundInfo &out, FastAlters::TerrainHeightReuse &reuse)
    {
        return groundInfo(creature, out, &reuse);
    }

    // ---- LotManager ------------------------------------------------------------------------------------------------------------------
    class TerrainLotQueries : public LotManager::TerrainQueries
    {
    public:
        virtual int calculateChunkX(const Vector &position_w) const { return terrain()->calculateChunkX(position_w); }
        virtual int calculateChunkZ(const Vector &position_w) const { return terrain()->calculateChunkZ(position_w); }
        virtual bool getWater(int chunkX, int chunkZ) const { return terrain()->getWater(chunkX, chunkZ); }
        virtual const BoxExtent *getChunkExtent(const Vector &position_w, bool forceChunkCreation) const
        {
            return forceChunkCreation ? terrain()->getChunkExtentForceChunkCreation(position_w) : terrain()->getChunkExtent(position_w);
        }
    };
    const TerrainLotQueries s_lotQueries;

    // ---- FootprintExternals ------------------------------------------------------------------------------------------------------------
    bool footprintHasTerrain() { return terrain() != nullptr; }
    bool footprintGetLogicalHeight(const Vector &position_w, float swimHeight, float &logicalHeight, float &terrainHeight, Vector &normal)
    {
        return terrain() && terrain()->getLogicalHeight(position_w, swimHeight, logicalHeight, terrainHeight, normal);
    }
    bool footprintGetLogicalHeightSimple(const Vector &position, float swimHeight, float &logicalHeight, float &terrainHeight)
    {
        return terrain() && terrain()->getLogicalHeight(position, swimHeight, logicalHeight, terrainHeight);
    }
}

void TerrainSeams::bind()
{
    ObjectExternals::Hooks &object = ObjectExternals::hooks();
    object.terrainIsInstalled = &terrainIsInstalled;
    object.terrainPlaceObject = &terrainPlaceObject;
    object.objectTemplateSnapsToTerrain = &objectTemplateSnapsToTerrain;

    ParticleExternals::setWorld(&s_particleWorld);

    WanderController::hooks().getTerrainHeight = &wanderGetTerrainHeight;
    CommandCppFuncs::services().getTerrainHeightAndWater = &commandGetTerrainHeightAndWater;

    PlayerControlExternals::Hooks &player = PlayerControlExternals::hooks();
    player.getTerrainMapWidth = &playerGetTerrainMapWidth;
    player.getTerrainHeightAndNormal = &playerGetTerrainHeightAndNormal;

    CreatureBuildingExternals::Hooks &creature = CreatureBuildingExternals::hooks();
    creature.terrainIsPositionValid = &isPositionValid;
    creature.getCreatureGroundInfo = &creatureGroundInfo;
    creature.getCreatureGroundInfoReusing = &creatureGroundInfoReusing;   // called only with [ClientImprovements] fastObjectWork on

    LotManager::setTerrainQueries(&s_lotQueries);

    FootprintExternals::Hooks &footprint = FootprintExternals::hooks();
    footprint.hasTerrain = &footprintHasTerrain;
    footprint.getLogicalHeight = &footprintGetLogicalHeight;
    footprint.getLogicalHeightSimple = &footprintGetLogicalHeightSimple;

    StructureSeams::bind();   // the structure outline objects (footprint, path, battlefield marker) follow the terrain and are drawn by the render world
}
