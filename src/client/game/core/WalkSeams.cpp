// WalkSeams.cpp -- see WalkSeams.h
#include "WalkSeams.h"

#include "BoxTree.h"
#include "ClientProceduralTerrainAppearance.h"
#include "CameraExternals.h"
#include "CameraPlayerBinding.h"
#include "CellProperty.h"
#include "ClientCollisionProperty.h"
#include "ClientEffectManager.h"
#include "ClientLights.h"
#include "ClientObjectExternals.h"
#include "ClientWorld.h"
#include "CollisionProperty.h"
#include "CollisionWorld.h"
#include "CollisionWorldConfig.h"
#include "CollisionWorldExternals.h"
#include "ConfigFile.h"
#include "ConfigSharedCollision.h"
#include "CreatureBuildingExternals.h"
#include "Container.h"
#include "CreatureObject.h"
#include "Footprint.h"
#include "GamePlaybackScript.h"
#include "Game.h"
#include "CoreDiag.h"
#include "GroundScene.h"
#include "MoodManagerClient.h"
#include "NetworkIdManager.h"
#include "ObjectAudioAdapter.h"
#include "PerformanceExternals.h"
#include "Object.h"
#include "PlayerMusicManager.h"
#include "PlayerControlExternals.h"
#include "Rectangle2d.h"
#include "SetupSharedCollision.h"
#include "ShadowBlobManager.h"
#include "ShadowBlobObject.h"
#include "ShipObject.h"
#include "SkeletalAppearance2.h"
#include "TangibleObject.h"
#include "TerrainObject.h"
#include "clientGraphics/Graphics.h"

namespace
{
    bool s_collisionInstalled = false;

    inline TerrainObject *mutableTerrain() { return TerrainObject::getInstance(); }
    inline const TerrainObject *terrain() { return TerrainObject::getConstInstance(); }

    // the first 0x1c bytes of the sharedCollision CollisionInfo that the terrain queries fill (see TerrainObject.cpp)
    struct CollisionInfoLayout
    {
        const Object *object;
        Vector        point;
        Vector        normal;
        float         distance;
    };

    // ---- CollisionWorldExternals ---------------------------------------------------------------------------------------------------
    bool terrainCoversObject(const Object *object)
    {
        const TerrainObject *const t = terrain();
        return !t || t->isReferenceObject(object);
    }

    bool terrainIsPassable(const Vector &position)
    {
        const TerrainObject *const t = terrain();
        return !t || t->isPassable(position);
    }

    void (*s_terrainChangedCallback)(const float *rectangle) = nullptr;

    void terrainChangedTrampoline(const Rectangle2d &extent)                                       // the function CollisionWorld::install passes
    {
        if (!s_terrainChangedCallback)
            return;
        const float rectangle[4] = { extent.x0, extent.y0, extent.x1, extent.y1 };
        s_terrainChangedCallback(rectangle);
    }

    void terrainAddChangedCallback(void (*callback)(const float *rectangle))
    {
        const bool first = !s_terrainChangedCallback;
        s_terrainChangedCallback = callback;
        if (first)
            TerrainObject::addTerrainChangedFunction(&terrainChangedTrampoline);
    }

    bool terrainCollide(const Vector &start, const Vector &end, CollisionWorldExternals::TerrainHit &hit)
    {
        const TerrainObject *const t = terrain();
        CollisionInfoLayout info = { nullptr, Vector::zero, Vector::zero, 0.0f };
        if (!t || !t->collide(start, end, &info))
            return false;
        hit.point = info.point;
        hit.normal = info.normal;
        return true;
    }

    bool terrainCollideGenerate(const Vector &start, const Vector &end, CollisionWorldExternals::TerrainHit &hit)
    {
        TerrainObject *const t = mutableTerrain();
        CollisionInfoLayout info = { nullptr, Vector::zero, Vector::zero, 0.0f };
        if (!t || !t->collideForceChunkCreation(start, end, &info))
            return false;
        hit.point = info.point;
        hit.normal = info.normal;
        return true;
    }

    // ---- PlayerControlExternals ---------------------------------------------------------------------------------------------------
    bool groundSceneCameraSteersPlayer()                                                           // GroundScene::cameraSteersPlayer on the scene
    {
        return Game::isViewFirstPerson();                                                          // the same body
    }

    Object *getGameCamera() { return Game::getCamera(); }

    void getScreenSize(uint32_t &width, uint32_t &height)
    {
        width = static_cast<uint32_t>(Graphics::getCurrentRenderTargetWidth());
        height = static_cast<uint32_t>(Graphics::getCurrentRenderTargetHeight());
    }

    void setAppearanceDesiredVelocity(Object *object, const Vector &velocity)
    {
        if (SkeletalAppearance2 *const appearance = object ? dynamic_cast<SkeletalAppearance2 *>(object->getAppearance()) : nullptr)
            appearance->setDesiredVelocity(velocity);
    }

    bool objectIsOnFloor(Object *object)                                                           // [object + 0x8c] -> +0xe4
    {
        const CollisionProperty *const collision = object ? object->getCollisionProperty() : nullptr;
        const Footprint *const footprint = collision ? collision->getFootprint() : nullptr;
        return footprint && footprint->isOnSolidFloor();
    }

    void serverTransformApplied(Object *object) { CollisionWorld::objectWarped(object); }

    // ---- CreatureBuildingExternals: the creature messages of CreatureController::handleMessage ----
    // the chair closest to the position.  Without a cell id the objects in 2 m around the position are searched (ClientWorld::findObjectsInRange);
    // with one, the contents of the cell object (the cell property, then the container property at +0x88, which is the same property) and the object itself;
    // an id whose object has no cell property finds nothing (the original returns 0 before the scans).  Every candidate
    // goes through TangibleObject::findClosestChairRecursive with the squared range 2.0f * 2.0f.
    void scanContainer(Container *container, const Vector &position, TangibleObject **closest, float *closestDistanceSquared, float maxDistanceSquared)
    {
        if (!container)
            return;
        for (ContainerIterator it = container->begin(); it != container->end(); ++it)
            if (Object *const contained = (*it).getObject())
                TangibleObject::findClosestChairRecursive(position, contained, closest, closestDistanceSquared, maxDistanceSquared);
    }

    Object *findClosestChair(const NetworkId &cellId, const Vector &position)
    {
        TangibleObject *closest = nullptr;
        float closestDistanceSquared = 3.4028235e+38f;                                                   // 0x7f7fffff
        const float maxDistanceSquared = 2.0f * 2.0f;
        if (cellId == NetworkId::cms_invalid)
        {
            ClientWorld::ObjectVector objects;
            ClientWorld::findObjectsInRange(position, 2.0f, objects);
            for (Object *const object : objects)
                if (object)
                    TangibleObject::findClosestChairRecursive(position, object, &closest, &closestDistanceSquared, maxDistanceSquared);
            return closest;
        }
        Object *const object = NetworkIdManager::getObjectById(cellId);
        if (!object)
            return nullptr;
        CellProperty *const cell = object->getCellProperty();
        if (!cell)
            return nullptr;                                                                              // an object that is not a cell finds no chair
        scanContainer(cell, position, &closest, &closestDistanceSquared, maxDistanceSquared);
        scanContainer(dynamic_cast<Container *>(object->getContainerProperty()), position, &closest, &closestDistanceSquared, maxDistanceSquared);
        TangibleObject::findClosestChairRecursive(position, object, &closest, &closestDistanceSquared, maxDistanceSquared);
        return closest;
    }

    Object *createShadowBlob(float radius) { return new ShadowBlobObject(radius); }

    // the terrain receives the blobs of the creatures: ClientChunk::render ends with ShadowBlobManager::renderShadowBlobs and the chunk's shader sets hand
    // every blob vertex to ShadowBlobManager::addVertex
    void terrainShadowBlobVertex(const Vector *vertex, float u, float v) { ShadowBlobManager::addVertex(*vertex, u, v); }
    void terrainRenderShadowBlobs(const Appearance &appearance) { ShadowBlobManager::renderShadowBlobs(appearance); }

    void sitCreatureOnChair(Object &creature, Object &chair) { GamePlaybackScript::sitCreatureOnChair(creature, chair, 0); }
    void standFromChair(Object &creature) { GamePlaybackScript::standFromChair(creature); }

    void queueFlourish(Object &creature, int flourish)
    {
        ClientObject *const clientObject = creature.asClientObject();
        PlayerMusicManager::queueFlourish(clientObject ? clientObject->asCreatureObject() : nullptr, flourish);
    }

    void startPerformance(CreatureObject &musician) { PlayerMusicManager::startPerformance(musician); }
    void stopPerformance(CreatureObject &musician) { PlayerMusicManager::stopPerformance(musician); }

    // PlayerCreatureController::periodicCheck: once per second the player's CreatureObject (dynamic_cast) goes to
    // PlayerMusicManager::checkStatus (who plays for the listener)
    void periodicPlayerUpdate(Object *player)
    {
        if (CreatureObject *const creature = dynamic_cast<CreatureObject *>(player))
            PlayerMusicManager::checkStatus(creature);
    }

    // CreatureObject::moodChanged -> MoodManagerClient::getMoodEmoteAnimation.  Without the installed table no id is answered (the animation mood stays)
    bool getMoodAnimationName(uint8_t mood, std::string &name)
    {
        if (!MoodManagerClient::isInstalled())
        {
            CoreDiag::unimplementedOnce("CreatureObject::moodChanged: mood animation table: MoodManagerClient is not installed, the animation mood stays");
            return false;
        }
        return MoodManagerClient::getMoodEmoteAnimation(mood, name);
    }

    // the performance seams: Game::getPlayerCreature and Audio::alter(0, GroundScene camera)
    CreatureObject *performancePlayerCreature() { return Game::getPlayerCreature(); }
    void performanceAlterListener() { ObjectAudio::alter(0.0f, Game::getCamera()); }

    // ---- CameraExternals ---------------------------------------------------------------------------------------------------------
    // ClientWorld::collide as FreeChaseCamera::alter calls it: the default CollideParameters, flags 0xcd, no exclude object
    bool collideSegment(CellProperty *cell, const Vector &start, const Vector &end, Vector &hitPoint)
    {
        struct LocalCollideParameters { int quality; int type; };
        const LocalCollideParameters parameters = { 0, 0 };
        CollisionInfo result;
        if (!ClientWorld::collide(cell, start, end, &parameters, result, 0xcdu, nullptr))
            return false;
        hitPoint = result.m_point;
        return true;
    }

    Object *castToShip(Object *target) { return dynamic_cast<ShipObject *>(target); }

    bool gameFlagNoRollCorrection() { return Game::isSpace(); }
}

void WalkSeams::installCollision(const ConfigFile &config)
{
    if (s_collisionInstalled)
        return;
    s_collisionInstalled = true;

    CollisionWorldExternals::Hooks &world = CollisionWorldExternals::hooks();
    world.terrainCoversObject = &terrainCoversObject;
    world.terrainIsPassable = &terrainIsPassable;
    world.terrainAddChangedCallback = &terrainAddChangedCallback;
    world.terrainCollide = &terrainCollide;
    world.terrainCollideGenerate = &terrainCollideGenerate;
    // appearanceSetTweakParameters (the door frames: Tweakable, a shader appearance mixin) stays on its logging default

    ConfigSharedCollision::install(config);
    SetupSharedCollision::Data data;                                                               // the extents, CollisionWorld::install, BoxTree::install
    data.collisionWorldInstall = &CollisionWorld::install;
    typedef bool (*PlayEffectOnHardpoint)(const CrcString &, Object *, const CrcLowerString &);
    data.playEffect = reinterpret_cast<SetupSharedCollision::PlayEffectHook>(
        static_cast<PlayEffectOnHardpoint>(&ClientEffectManager::playClientEffect));              // DoorObject::alter plays the door open / close effects with it
    data.isPlayerHouse = reinterpret_cast<SetupSharedCollision::IsPlayerHouseHook>(&ClientCollisionProperty::isPlayerHouse);   // 0x4295d0: no static collides inside a player house
    SetupSharedCollision::install(data);
    CollisionWorldConfig::setSpatialSweepAndResolveDefaultMask(3);                                 // a client (not server side) sweeps the physicals
}

void WalkSeams::bind()
{
    // ClientCollisionProperty: StaticObject / TangibleObject constructors add it (the world must be installed)
    ClientObjectExternals::hooks().createClientCollisionProperty = &ClientCollisionProperty::create;
    CreatureBuildingExternals::hooks().createCellLight = &ClientLights::createCellLight;
    CreatureBuildingExternals::hooks().findClosestChair = &findClosestChair;
    CreatureBuildingExternals::hooks().sitCreatureOnChair = &sitCreatureOnChair;
    CreatureBuildingExternals::hooks().standFromChair = &standFromChair;
    CreatureBuildingExternals::hooks().createShadowBlob = &createShadowBlob;
    CreatureBuildingExternals::hooks().queueFlourish = &queueFlourish;
    CreatureBuildingExternals::hooks().startPerformance = &startPerformance;
    CreatureBuildingExternals::hooks().stopPerformance = &stopPerformance;
    CreatureBuildingExternals::hooks().getMoodAnimationName = &getMoodAnimationName;
    PerformanceExternals::hooks().getPlayerCreature = &performancePlayerCreature;
    PerformanceExternals::audio().alterListener = &performanceAlterListener;
    PlayerControlExternals::hooks().periodicPlayerUpdate = &periodicPlayerUpdate;
    ClientProceduralTerrainAppearance::setShadowBlobFunction(&terrainShadowBlobVertex);
    ClientProceduralTerrainAppearance::setRenderShadowBlobsFunction(&terrainRenderShadowBlobs);

    CameraPlayerBinding::install();                                                                // the creature queries of the chase camera

    PlayerControlExternals::Hooks &player = PlayerControlExternals::hooks();
    player.groundSceneCameraSteersPlayer = &groundSceneCameraSteersPlayer;
    player.getScreenSize = &getScreenSize;
    player.getGameCamera = &getGameCamera;
    player.createPlayerLight = &ClientLights::createPlayerLight;
    player.destroyPlayerLight = &ClientLights::destroyPlayerLight;
    player.setPlayerLightParameters = &ClientLights::setPlayerLightParameters;
    player.setAppearanceDesiredVelocity = &setAppearanceDesiredVelocity;
    player.objectIsOnFloor = &objectIsOnFloor;
    player.serverTransformApplied = &serverTransformApplied;

    CameraExternals::Hooks &camera = CameraExternals::hooks();
    camera.collideSegment = &collideSegment;
    camera.castToShip = &castToShip;
    camera.gameFlagNoRollCorrection = &gameFlagNoRollCorrection;
}

void WalkSeams::bindNetwork(ControllerWireBridge::Sink sink, uint32_t (*syncStamp)())
{
    ControllerWireBridge::install(sink);                                                           // CreatureBuildingExternals::sendControllerMessage := build + sink
    if (syncStamp)
        CreatureBuildingExternals::hooks().getSyncStamp = syncStamp;
}
