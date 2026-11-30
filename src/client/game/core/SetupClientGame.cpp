// see SetupClientGame.h
#include "SetupClientGame.h"

#include "AlarmManager.h"
#include "AppearanceTemplateList.h"
#include "AssetCustomizationManager.h"
#include "ClientCombatPlaybackManager.h"
#include "CombatActionBindings.h"
#include "StartTrailsAction.h"
#include "CombatEffectBindings.h"
#include "ClientEffectExternals.h"
#include "ClientEffectManager.h"
#include "ClientEffectTemplateList.h"
#include "ClientCommandQueue.h"
#include "ClientEventManager.h"
#include "GameMusicBindings.h"
#include "PlayerMusicManager.h"
#include "PlayerMusicManagerPerformance.h"
#include "ProjectileDynamics.h"
#include "SetupClientGamePlayback.h"
#include "SetupClientParticle.h"
#include "CellObject.h"
#include "ForceFieldAppearance.h"
#include "PortalBarrierAppearance.h"
#include "DebugYawedFloorNotification.h"
#include "PortalDoors.h"
#include "Floor.h"
#include "FloorMesh.h"
#include "FloorTri.h"
#include "FloorObjectHooks.h"
#include "SetupSharedCollision.h"
#include "PlayerCreatureController.h"
#include "WalkSeams.h"
#include "SkeletalAnimationCommon.h"
#include "SlotCustomizationVariable.h"
#include "SlotRule.h"
#include "SlotRuleManager.h"
#include "CameraExternals.h"
#include "BuildingInteriorLayouts.h"
#include "CellObjectHooks.h"
#include "ClientDataFile.h"
#include "ClientDataTemplateList.h"
#include "InteriorBindings.h"
#include "InteriorEnvironmentBlock.h"
#include "InteriorEnvironmentBlockManager.h"
#include "SharedObjectTemplate.h"
#include "CellProperty.h"
#include "CelestialObject.h"
#include "UITextStyleManager.h"
#include "ClientInteriorLayoutManager.h"
#include "CreatureBuildingExternals.h"
#include "WorldSnapshot.h"
#include "WorldObjectBindings.h"
#include "WorldRemaindersBindings.h"
#include "ClientObject.h"
#include "ClientWaypointObject.h"
#include "ClientObjectExternals.h"
#include "ClientObjectFactory.h"
#include "ClientObjectServices.h"
#include "ClientObjectTemplateInstall.h"
#include "ClientShipObjectTemplate.h"
#include "ClientTerrainArrayPools.h"
#include "ClientUniverse.h"
#include "ResourceClassObject.h"
#include "ClientTerrainSorter.h"
#include "CombatVisualsInstall.h"
#include "ClientWorld.h"
#include "ClientGameAppearanceEvents.h"
#include "CollisionProperty.h"
#include "CollisionWorld.h"
#include "GlowAppearance.h"
#include "ObjectTemplateList.h"
#include "ProceduralTerrainAppearance.h"
#include "ProceduralTerrainAppearanceTemplate.h"
#include "ClientWorldExternals.h"
#include "ConfigFile.h"
#include "ContainedByProperty.h"
#include "CoreDiag.h"
#include "CreatureObject.h"
#include "CreatureBuildingInstall.h"
#include "ShipObjectInstall.h"
#include "ClientAsteroidManager.h"
#include "CollisionCallbacks.h"
#include "FormManagerClient.h"
#include "MissileManager.h"
#include "ProjectileManager.h"
#include "ShipTargetAppearanceManager.h"
#include "ShipWeaponGroupManager.h"
#include "SpaceManagersExternals.h"
#include "SpaceManagersInstall.h"
#include "SpaceCombatInstall.h"
#include "FireTurretBinding.h"
#include "SpacePreloadedAssetManager.h"
#include "Audio.h"
#include "DustAppearance.h"
#include "ClientSpaceTerrainAppearance.h"
#include "HyperspaceIoWin.h"
#include "SpaceEnvironment.h"
#include "SpaceTerrainAppearanceTemplate.h"
#include "ShipDynamicsModel.h"
#include "NebulaManagerClient.h"
#include "AudioBindings.h"
#include "SpaceRuntimeStubBindings.h"
#include "ObjectAudioAdapter.h"
#include "PlayerObject.h"
#include "SpaceVisualsExternals.h"
#include "ZoneMapObject.h"
#include "ClientHeadTracking.h"
#include "ClientShipTargeting.h"
#include "CockpitCamera.h"
#include "DroidProgramSizeManager.h"
#include "PlayerShipController.h"
#include "PlayerShipTurretController.h"
#include "RemoteShipController.h"
#include "ShipComponentPowerEffectsManagerClient.h"
#include "ShipController.h"
#include "ShipHitEffectsManagerClient.h"
#include "ShipObject.h"
#include "SpaceTargetBracketOverlay.h"
#include "TangibleObject.h"
#include "WingDynamics.h"
#include "SpaceControlBinding.h"
#include "SpaceLiveBindings.h"
#include "SpaceControlExternals.h"
#include "StructureInstall.h"
#include "LotManagerInstall.h"
#include "CollisionWorld.h"
#include "ClientObjectTerrainModificationNotification.h"
#include "FlyByCamera.h"
#include "HardpointObject.h"
#include "ShipObjectExternals.h"
#include "SaddleExternals.h"
#include "CreatureMountExternals.h"
#include "VehicleHoverBinding.h"
#include "TangibleNameDecoration.h"
#include "GamePlaybackScript.h"
#include "RiderSpineTransformModifier.h"
#include "SaddleManager.h"
#include "ShipComponentDescriptor.h"
#include "WanderController.h"
#include "TurretObject.h"
#include "DpvsBridge.h"
#include "Game.h"
#include "GroundScene.h"
#include "GroundSceneMessages.h"
#include "IffSource.h"
#include "Log.h"
#include "NetworkIdManager.h"
#include "ObjectExternals.h"
#include "ObjectTemplateSupport.h"
#include "PaletteArgb.h"
#include "PortalProperty.h"
#include "CustomizableShaderTemplate.h"
#include "DatapadExternals.h"
#include "MapLocationMessages.h"
#include "ObjectAttributeManager.h"
#include "PlanetMapManagerClient.h"
#include "RenderWorld.h"
#include "StandInAppearance.h"
#include "SetupClientTerrain.h"
#include "SlottedContainer.h"
#include "SlottedContainmentProperty.h"
#include "TerrainObject.h"
#include "EnvironmentExternals.h"
#include "TerrainSeams.h"
#include "TerrainWiring.h"
#include "TextureList.h"
#include "TreeFile.h"
#include "VolumeContainer.h"
#include "VolumeContainmentProperty.h"
#include "clientGraphics/Camera.h"
#include "clientGraphics/Texture.h"

namespace
{
    bool s_installed = false;
    const TreeFile *s_files = nullptr;

    // ---- ClientObjectExternals bound to the sharedObject classes (the original calls them directly) ------------------------------------------------
    Object *getObjectById(const NetworkId &id) { return NetworkIdManager::getObjectById(id); }
    Object *getPlayer() { return Game::getPlayer(); }
    bool hasScene() { return Game::hasScene(); }
    bool getSinglePlayer() { return Game::getSinglePlayer(); }

    Property *createContainedBy(Object &owner) { return new ContainedByProperty(owner, nullptr); }
    void containedBySetNetworkId(ContainedByProperty *property, const NetworkId &id, bool local) { property->setContainedBy(id, local); }
    Property *createSlottedContainment(Object &owner) { return new SlottedContainmentProperty(owner); }
    void slottedContainmentAddArrangement(Property *property, const ArrangementDescriptor::SlotIdVector &arrangement)
    {
        if (property)
            static_cast<SlottedContainmentProperty *>(property)->addArrangement(arrangement);
    }
    int slottedContainmentGetCurrentArrangement(const Property *property)
    {
        return property ? static_cast<const SlottedContainmentProperty *>(property)->getCurrentArrangement() : -1;
    }
    void slottedContainmentSetCurrentArrangement(Property *property, int arrangement, bool local)
    {
        if (property)
            static_cast<SlottedContainmentProperty *>(property)->setCurrentArrangement(arrangement, local);
    }
    Property *createVolumeContainment(Object &owner, int volume) { return new VolumeContainmentProperty(owner, volume); }
    int volumeContainmentGetVolume(const Property *property) { return property ? static_cast<const VolumeContainmentProperty *>(property)->getVolume() : 0; }
    void volumeContainmentSetVolume(Property *property, int volume) { if (property) static_cast<VolumeContainmentProperty *>(property)->setVolume(volume); }
    Property *createSlottedContainer(Object &owner, const SlotDescriptor::SlotIdVector &slots) { return new SlottedContainer(owner, slots); }
    Property *createVolumeContainer(Object &owner, int limit) { return new VolumeContainer(owner, limit); }
    void volumeContainerRecalculate(Property *container) { static_cast<VolumeContainer *>(container)->recalculateVolume(); }
    void clientObjectEnqueueCommand(uint32_t crc, const NetworkId &target, const Unicode::String &params) { ClientCommandQueue::enqueueCommand(crc, target, params); }
    void containerRemoveItem(Property *container, ClientObject &item) { static_cast<Container *>(container)->internalItemRemoved(item); }
    void containerAddItem(Property *container, ClientObject &item) { static_cast<Container *>(container)->depersistContents(item); }
    bool containerExposesItem(Property *container, ClientObject &item) { return static_cast<Container *>(container)->isContentItemExposedWith(item); }
    void cellAddItem(Property *cell, ClientObject &item) { static_cast<Container *>(cell)->depersistContents(item); }
    void slottedContainerAddItem(Property *container, ClientObject &item, int arrangement) { static_cast<SlottedContainer *>(container)->depersistSlotContents(item, arrangement); }
    void slottedContainerChangeArrangement(Property *container, ClientObject &item, int oldArrangement, int newArrangement)
    {
        static_cast<SlottedContainer *>(container)->updateArrangement(item, oldArrangement, newArrangement);
    }
    void cellSetPortalTransitionsEnabled(bool enabled) { CellProperty::setPortalTransitionsEnabled(enabled); }
    // the UpdateCellPermissionMessage handler (CellObject::setAccessAllowed after the dynamic_cast, typeinfo) and the
    // "a cell is never destroyed by the stream" test of SceneDestroyObject
    void groundSceneCellSetAccessAllowed(Object &cell, bool allowed)
    {
        if (CellObject *const cellObject = dynamic_cast<CellObject *>(&cell))
            cellObject->setAccessAllowed(allowed);
    }
    bool groundSceneIsCellObject(const Object &object) { return dynamic_cast<const CellObject *>(&object) != nullptr; }
    // CollisionWorld::objectWarped as GroundScene::receiveMessage calls it for an UpdateContainmentMessage (a position local to the new
    // container that was out of range, a player that was not initialized yet and sits in a cell) and for a create of an object that exists (placed again).  It
    // moves the footprint of a creature that enters or leaves a building by a containment update to the new floor.
    void groundSceneCollisionObjectWarped(Object &object) { CollisionWorld::objectWarped(&object); }
    // new PortalBarrierAppearance(verts, color) / new ForceFieldAppearance(verts, color) (the
    // SimpleAppearance family of src/client/objectSpecial)
    Appearance *portalBarrierAppearanceFactory(const std::vector<Vector> &verts, const VectorArgb &color) { return new PortalBarrierAppearance(verts, color); }
    Appearance *forceFieldAppearanceFactory(const std::vector<Vector> &verts, const VectorArgb &color) { return new ForceFieldAppearance(verts, color); }
    // the notification singleton every BuildingObject adds (BuildingObject constructor)
    const ObjectNotification *getBuildingNotification() { return &DebugYawedFloorNotification::getInstance(); }
    Property *createPortalProperty(Object &owner, const char *layout) { return new PortalProperty(owner, layout); }
    void portalPropertyCreateAppearance(Property *property) { static_cast<PortalProperty *>(property)->createAppearance(); }
    void renderWorldAddObjectNotifications(Object &object) { RenderWorld::addObjectNotifications(object); }
    void renderWorldAddObjectNotificationsPtr(Object *object) { RenderWorld::addObjectNotifications(*object); }

    // ---- ClientWorldExternals ---------------------------------------------------------------------------------------------------------------------
    bool terrainExists() { return TerrainObject::getInstance() != nullptr; }

    // ClientWorld::internalCollide calls TerrainObject::collide (CF_terrain) and collideObjects (CF_terrainFlora) on the terrain object
    // with a zeroed 8 float CollisionInfo.  These bindings are what let the camera rays (flags 0xcd) hit the ground, which keeps the chase camera above it.
    bool terrainCollideWorld(const float start[3], const float end[3], CollisionInfo *info)
    {
        const TerrainObject *const terrain = TerrainObject::getInstance();
        return terrain && terrain->collide(Vector(start[0], start[1], start[2]), Vector(end[0], end[1], end[2]), info);
    }
    bool terrainCollideObjectsWorld(const float start[3], const float end[3], CollisionInfo *info)
    {
        const TerrainObject *const terrain = TerrainObject::getInstance();
        return terrain && terrain->collideObjects(Vector(start[0], start[1], start[2]), Vector(end[0], end[1], end[2]), info);
    }
    bool renderCamera(Object *camera)                                                                                           // Camera::renderScene
    {
        static_cast<Camera *>(camera)->renderScene();
        return true;
    }
    bool withinTerrainBoundaries(const Vector &position)
    {
        TerrainObject *const terrain = TerrainObject::getInstance();
        return !terrain || terrain->isWithinTerrainBoundaries(position);
    }
    void addTerrainRenderHooks(const Camera *camera) { TerrainWiring::addRenderHooks(camera); }
    void removeTerrainRenderHooks() { TerrainWiring::removeRenderHooks(); }
    // ObjectAttributeManager's Listener body
    void attributeListReceived(const AttributeListMessage &message)
    {
        if (ObjectAttributeManager::isInstalled())
            ObjectAttributeManager::handleAttributeListMessage(message);
    }
    // the first call of ClientWorld::update.  It runs the C++ functions of the command table
    // (/target, /follow, /logout, the client half of /sit ...) and drains the client-only deque
    void executeClientCommands() { ClientCommandQueue::executeClientCommands(); }

    // ---- CameraExternals --------------------------------------------------------------------------------------------------------------------------
    void renderWorldHideObject(Object *object) { RenderWorld::hideObjectAndChildren(object); }
    void renderWorldDrawScene(Object *camera) { RenderWorld::drawScene(*static_cast<Camera *>(camera)); }
    bool loadFile(const char *path, std::vector<uint8_t> &out) { return s_files && s_files->open(path, out); }
    bool readSkeletalFile(const char *path, std::vector<uint8_t> &out) { return s_files && s_files->open(path, out); }

    // logs that the default appearance (the box with the question mark) answered a request; called once per (reason, name)
    void logDefaultAppearanceFallback(const char *requestedName, const char *reason)
    {
        Log::write("[appdiag] the default appearance stands in for '%s' (%s)", requestedName, reason);
    }

    // SetupClientParticle::setAddNotificationsFunction and CelestialObject's notification function: Object::addNotification(object
    // ClientWorld's IntangibleNotification)
    void addIntangibleNotification(Object &object) { object.addNotification(ClientWorld::getIntangibleNotification()); }

    // CelestialObject's collide function: CelestialObject::alter asks ClientWorld::collide with a CollideParameters
    // {quality 0, type 1}, a CollisionInfo, the flags 0x1ff and no exclude object, from the camera's parent cell along the sun / moon direction
    // to the far plane: true = something hides the body (glow alpha 0).  Always asked in space; on the ground only with the debug flag disableCollide cleared.
    bool celestialCollide(const void *startCell, const Vector &start_w, const Vector &end_w, uint16_t flags)
    {
        struct LocalCollideParameters { int quality; int type; };
        const LocalCollideParameters parameters = { 0, 1 };
        CollisionInfo result;
        return ClientWorld::collide(static_cast<const CellProperty *>(startCell), start_w, end_w, &parameters, result, flags, nullptr);
    }

    // ---- ClientEffectExternals: the game state the client effect system reads (the original calls Game / TerrainObject directly) ------------------------------
    Object *getPlayerCreatureObject() { return Game::getPlayerCreature(); }
    Object *getGameCamera() { return Game::getCamera(); }
    // TerrainObject::getInstance->getHeight(position, height) as the PlayClientEffectLoc / PlayClientEventLoc handlers use it:
    // the height starts at 0 and the result of getHeight is ignored, so the answer is "there is terrain" with whatever height getHeight left
    bool getEffectTerrainHeight(const Vector &position, float &height)
    {
        TerrainObject *const terrain = TerrainObject::getInstance();
        if (!terrain)
            return false;
        height = 0.0f;
        (void)terrain->getHeight(position, height);
        return true;
    }
    bool gameIsSpace() { return Game::isSpace(); }
    void textureFetch(const Texture *texture) { texture->fetch(); }
    void textureRelease(const Texture *texture) { texture->release(); }
    // the TextureList cleanup callback is the original's: the callback (registered by SetupClientGraphics::install) loads the world cell's pointer and,
    // when it is not null, calls setEnvironmentTexture(0) on it, i.e. CellProperty::releaseWorldCellEnvironmentTexture.

    // WingDynamics::alter reads the "wings opened" condition of the object the wing is attached to: `*(parent + 0x38c) >> 14 & 1`, the TangibleObject
    // condition bit 14 (ShipObject::C_wingsOpened 0x4000, the bit ShipObject and the /openCloseWings command set and clear).  An object that is not a
    // TangibleObject has no condition word: closed.
    bool wingDynamicsIsWingsOpened(const Object *attachedToObject)
    {
        const ClientObject *const clientObject = attachedToObject ? attachedToObject->asClientObject() : nullptr;
        const TangibleObject *const tangible = clientObject ? clientObject->asTangibleObject() : nullptr;
        return tangible && tangible->hasCondition(ShipObject::C_wingsOpened);
    }

    // ---- SpaceVisualsExternals: the zone map and nebula seams the client answers -------------------------------------
    // TerrainObject::getConstInstance->getMapWidthInMeters as the ZoneMapObject constructor reads it; false without a terrain object
    bool spaceVisualsTerrainMapWidth(float &widthInMeters)
    {
        const TerrainObject *const terrain = TerrainObject::getInstance();
        if (!terrain)
            return false;
        widthInMeters = terrain->getMapWidthInMeters();
        return true;
    }
    // the space terrain the nebulas need (TerrainObject::getInstance + __RTDynamicCast of its appearance to ClientSpaceTerrainAppearance)
    ClientSpaceTerrainAppearance *spaceTerrainAppearance()
    {
        TerrainObject *const terrain = TerrainObject::getInstance();
        return terrain ? dynamic_cast<ClientSpaceTerrainAppearance *>(terrain->getAppearance()) : nullptr;
    }
    SpaceVisualsExternals::SpaceTerrain spaceVisualsQuerySpaceTerrain()
    {
        SpaceVisualsExternals::SpaceTerrain result = { TerrainObject::getInstance() != nullptr, spaceTerrainAppearance() != nullptr };
        return result;
    }
    // ClientSpaceTerrainAppearance::getSpaceEnvironment -> SpaceEnvironment::getParallelLights: the lights ClientNebula::populate shades with
    const std::vector<const Light *> *spaceVisualsParallelLights()
    {
        static std::vector<const Light *> s_lights;
        s_lights.clear();
        ClientSpaceTerrainAppearance *const appearance = spaceTerrainAppearance();
        if (!appearance)
            return nullptr;
        const SpaceEnvironment::LightVector &lights = appearance->getSpaceEnvironment().getParallelLights();
        s_lights.assign(lights.begin(), lights.end());
        return &s_lights;
    }
    // SpaceEnvironment::addEnvironmentObject on ClientSpaceTerrainAppearance::getSpaceEnvironment; the original dereferences the cast result
    void spaceVisualsAddEnvironmentObject(Object *object)
    {
        ClientSpaceTerrainAppearance *const appearance = spaceTerrainAppearance();
        if (appearance && object)
            appearance->getSpaceEnvironment().addEnvironmentObject(*object);
        else
            CoreDiag::unimplementedOnce("SpaceEnvironment::addEnvironmentObject without a ClientSpaceTerrainAppearance (the original would dereference NULL)");
    }
    // CockpitCamera::setDustEnabled / ShipTurretCamera: the dust of the camera, only when the terrain's template is a SpaceTerrainAppearanceTemplate
    // TerrainObject::getConstInstance, Appearance +4, dynamic_cast: a new Object (0xa0) with a DustAppearance
    // of the template's dust count and radius around the camera's target, RenderWorld::addObjectNotifications, attached to the camera
    Object *spaceControlCreateDust(Object &parent, Object &target)
    {
        const TerrainObject *const terrain = TerrainObject::getConstInstance();
        const Appearance *const appearance = terrain ? terrain->getAppearance() : nullptr;
        const SpaceTerrainAppearanceTemplate *const spaceTemplate = appearance ? dynamic_cast<const SpaceTerrainAppearanceTemplate *>(appearance->getAppearanceTemplate()) : nullptr;
        if (!spaceTemplate)
            return nullptr;
        Object *const dust = new Object;
        dust->setAppearance(new DustAppearance(&target, spaceTemplate->getNumberOfDust(), spaceTemplate->getDustRadius()));
        RenderWorld::addObjectNotifications(*dust);
        parent.addChildObject_o(dust);
        return dust;
    }
    // ShipDynamicsModel's zone clamp: TerrainObject::getConstInstance->getMapWidthInMeters; 0 without a terrain (no clamp)
    float spaceControlMapWidth()
    {
        const TerrainObject *const terrain = TerrainObject::getConstInstance();
        return terrain ? terrain->getMapWidthInMeters() : 0.0f;
    }
    // the off branch: removeFromWorld and the deleting destructor
    void spaceControlDestroyDust(Object *dust)
    {
        if (!dust)
            return;
        dust->removeFromWorld();
        delete dust;
    }
    // CreatureObject::hasCommand on Game::getPlayerCreature: the command list of the creature's PlayerObject (returns PlayerObject
    // +0x2ac, or an empty static list without one), compared name by name.  Without a player creature the answer is false (the original would call it on NULL).
    bool spaceVisualsPlayerHasCommand(const std::string &commandName)
    {
        const CreatureObject *const creature = Game::getPlayerCreature();
        return creature && creature->hasCommand(commandName);
    }
    // the three static waypoint lists of ClientWaypointObject (active, regular, poi) as ZoneMapObject::modifyWaypoints reads each entry
    void spaceVisualsWaypointInfo(const ClientWaypointObject &waypoint, SpaceVisualsExternals::WaypointInfo &info)
    {
        info.networkId = waypoint.getNetworkId();
        info.planetName = waypoint.getPlanetName();
        info.active = waypoint.isWaypointActive();
        info.localizedName = waypoint.getLocalizedName();
        info.location = waypoint.getLocation();
    }
    void spaceVisualsWaypointLists(SpaceVisualsExternals::WaypointInfoList &activeList, SpaceVisualsExternals::WaypointInfoList &regularList, SpaceVisualsExternals::WaypointInfoList &poiList)
    {
        activeList.clear();
        regularList.clear();
        poiList.clear();
        std::vector<ClientWaypointObject *> waypoints;
        ClientWaypointObject::getActiveWaypoints(waypoints);
        for (size_t i = 0; i < waypoints.size(); ++i)
        {
            SpaceVisualsExternals::WaypointInfo info;
            spaceVisualsWaypointInfo(*waypoints[i], info);
            activeList.push_back(info);
        }
        ClientWaypointObject::getRegularWaypoints(waypoints);
        for (size_t i = 0; i < waypoints.size(); ++i)
        {
            SpaceVisualsExternals::WaypointInfo info;
            spaceVisualsWaypointInfo(*waypoints[i], info);
            regularList.push_back(info);
        }
        std::vector<const ClientWaypointObject *> pois;
        ClientWaypointObject::getPoiWaypoints(pois);
        for (size_t i = 0; i < pois.size(); ++i)
        {
            SpaceVisualsExternals::WaypointInfo info;
            spaceVisualsWaypointInfo(*pois[i], info);
            poiList.push_back(info);
        }
    }
    // Audio::attachSound(path, object, NULL) and Audio::detachSound(object, fadeOutTime); the Object is handed over as its AudioObject adapter
    void spaceVisualsAttachSound(const char *path, Object *object) { (void)Audio::attachSound(path, ObjectAudio::adapterFor(object), nullptr); }
    void spaceVisualsDetachSounds(Object *object, float fadeOutTime)
    {
        if (const AudioObject *const audioObject = ObjectAudio::adapterFor(object))
            Audio::detachSound(*audioObject, fadeOutTime);
    }

    // ---- SpaceControlExternals: the seams of the ship controllers / cockpit cameras this client can answer ------------------------
    const ConfigFile *s_spaceControlConfig = nullptr;
    // ConfigFile::getKeyFloat(section, key, default) of the process wide ConfigFile
    float spaceControlConfigGetFloat(const char *section, const char *key, float defaultValue)
    {
        return s_spaceControlConfig ? s_spaceControlConfig->getKeyFloat(section, key, 0, defaultValue) : defaultValue;
    }
    // GroundScene::getCurrentCameraIndex on dynamic_cast<GroundScene *>(Game::getScene) (the current camera index +0x9c); false without a GroundScene
    bool spaceControlGetGroundSceneCameraMode(int &mode)
    {
        const GroundScene *const scene = dynamic_cast<const GroundScene *>(Game::getScene());
        if (!scene)
            return false;
        mode = scene->getCurrentCameraIndex();
        return true;
    }
    // GroundScene::setCurrentCamera on the current GroundScene: SpaceRuntimeStubBindings::setGroundSceneCamera (one body for the three seams)
    // ClientWorld::collide as the turret camera boom calls it: the default CollideParameters, flags 0xcd, no exclude object
    bool spaceControlCollideCamera(CellProperty *cell, const Vector &start_w, const Vector &end_w, Vector &hitPoint_w)
    {
        // CollideParameters::cms_default: +0 quality 0, +4 type 0 (collidable); ClientWorld::collide hands the pointer to the appearances,
        // which read exactly these two ints (the layout NebulaManagerClient passes the same way)
        struct LocalCollideParameters { int quality; int type; };
        const LocalCollideParameters parameters = { 0, 0 };
        CollisionInfo result;
        if (!ClientWorld::collide(cell, start_w, end_w, &parameters, result, 0xcdu, nullptr))
            return false;
        hitPoint_w = result.m_point;
        return true;
    }
    // ShipController::handleMessage -> NebulaManagerClient::handleServerHit / handleServerEnvironmentalDamage
    void spaceControlNebulaHit(ClientObject &ship, uint16_t lightningId, int8_t side, float damage)
    {
        NebulaManagerClient::handleServerHit(ship, NebulaLightningHitData(lightningId, side, damage));
    }
    void spaceControlNebulaEnvironmentalDamage(ClientObject &ship, int nebulaId, int8_t side, float damage)
    {
        NebulaManagerClient::handleServerEnvironmentalDamage(ship, EnvironmentalHitData(nebulaId, side, damage));
    }
    // SpaceManagersExternals: ShipController::respondToCollision on the controller of the ship (CollisionCallbacks calls it directly)
    void spaceManagersShipControllerRespondToCollision(ShipObject &ship, const Vector &deltaToMoveBack_p, const Vector &newReflection_p, const Vector &normalOfSurface_p)
    {
        if (ShipController *const controller = ShipController::fromController(ship.getController()))
            controller->respondToCollision(deltaToMoveBack_p, newReflection_p, normalOfSurface_p);
    }

    // ShipObject calls this when docking starts, after GroundScene::setCurrentCamera(4): a current camera that is a FlyByCamera
    // gets the ship as its target (FlyByCamera::setTarget); nothing happens without a GroundScene (the original tests the scene pointer first)
    void shipFlyByCameraSetShip(const ShipObject &ship)
    {
        GroundScene *const scene = dynamic_cast<GroundScene *>(Game::getScene());
        if (!scene)
            return;
        if (FlyByCamera *const camera = dynamic_cast<FlyByCamera *>(scene->getCurrentCamera()))
            camera->setTarget(const_cast<ShipObject *>(&ship));
    }

    // ---- SaddleExternals / WanderController --------------------------------------------------------------------------------
    // SaddleManager's hardpoint objects: operator new (the HardpointObject MemoryBlockManager) + HardpointObject::HardpointObject(CrcString const &)
    Object *saddleCreateHardpointObject(const CrcString &hardpointName) { return new HardpointObject(hardpointName); }
    // dynamic_cast<HardpointObject *> (against the type descriptor); the hardpoint name is the PersistentCrcString at +0xa0
    bool saddleGetHardpointObjectName(const Object &object, const CrcString *&name)
    {
        const HardpointObject *const hardpointObject = dynamic_cast<const HardpointObject *>(&object);
        if (!hardpointObject)
            return false;
        name = &hardpointObject->getHardpointName();
        return true;
    }
    // the seams of the mount / seat transitions of CreatureObject (CreatureMountExternals)
    bool mountIsSpaceScene() { return Game::isSpace(); }                                                              // the "space_" scene id flag
    Object *mountGetSaddleObject(Object &mount) { return SaddleManager::getSaddleObjectFromMount(mount); }
    const CrcString *mountGetRiderPoseNameForMount(const CreatureObject &mount, int seatingCapacity, int riderSeatIndex)
    {
        return SaddleManager::getRiderPoseNameForMountSeatingCapacityAndSeatIndex(mount, seatingCapacity, riderSeatIndex);
    }
    const CrcString *mountGetRiderPoseForSaddleAppearance(const CrcString &saddleAppearanceName, int riderSeatIndex)
    {
        return SaddleManager::getRiderPoseForSaddleAppearanceNameAndRiderSeatIndex(saddleAppearanceName, riderSeatIndex);
    }
    void mountAddDressingToMount(CreatureObject &mount) { SaddleManager::addDressingToMount(mount); }
    Object *mountAddRiderSaddleToMount(CreatureObject &mount) { return SaddleManager::addRiderSaddleToMount(mount); }
    bool mountIsHardpointObject(const Object &object) { return dynamic_cast<const HardpointObject *>(&object) != 0; }   // against
    void mountSitOnSaddle(Object &rider) { GamePlaybackScript::sitOnSaddle(rider, rider, ConstCharCrcString("player")); }   // only the rider is used
    void mountStandFromSaddle(Object &rider) { GamePlaybackScript::standFromSaddle(rider); }
    TransformModifier *mountCreateRiderSpineTransformModifier(const Vector &direction) { return new RiderSpineTransformModifier(direction); }
    void mountShipPilotMounted(Object &ship, CreatureObject &pilot) { static_cast<ShipObject &>(ship).onShipPilotMounted(&pilot); }
    void mountShipPilotDismounted(Object &ship) { static_cast<ShipObject &>(ship).onShipPilotDismounted(); }
    void mountShipGunnerMounted(Object &ship, CreatureObject &gunner, int weaponIndex) { static_cast<ShipObject &>(ship).onShipGunnerMounted(gunner, weaponIndex); }
    void mountShipGunnerDismounted(Object &ship, CreatureObject &gunner, int weaponIndex) { static_cast<ShipObject &>(ship).onShipGunnerDismounted(gunner, weaponIndex); }
    // GroundScene::receiveMessage (UpdateContainmentMessage and SceneDestroyObject): the creature half of the object stream
    void groundSceneCreatureContainmentUpdate(Object &creature, const NetworkId &newContainer)
    {
        if (ClientObject *const clientObject = creature.asClientObject())
            if (CreatureObject *const creatureObject = clientObject->asCreatureObject())
                creatureObject->handleContainmentUpdate(newContainer);
    }
    // ---- the seams of the shared terrain / glow appearance ---------------------------------------------------------------------------
    // ProceduralTerrainAppearance::createFlora (after the position, before addToWorld): operator new + CollisionProperty::CollisionProperty(object), the flora
    // flag (+0x79) set, Object::addProperty -- the collidable flora (tree trunks, boulders) blocks the player and the cameras
    void attachFloraCollision(Object &object)
    {
        CollisionProperty *const collision = new CollisionProperty(object);
        collision->setFlora(true);
        object.addProperty(*collision);
    }
    // TerrainShaderGroup::getFamilySurfaceProperties: ObjectTemplateList::fetch of the family's surface properties template (the footstep sound / effect kinds of
    // the ground the player walks on, read by CombatEffectBindings' animation message callback)
    const ObjectTemplate *fetchSurfacePropertiesTemplate(const char *name) { return ObjectTemplateList::fetch(name); }
    // GlowAppearance::updateVisibility: ClientWorld::collide(the camera's parent cell, camera position, glow position, CollideParameters
    // {quality 1 (setQuality), type 0}, a CollisionInfo, flags 0x18c, no exclude object): true = something is in the way
    bool glowLineOfSight(const Object &camera, const Vector &cameraPosition_w, const Vector &glowPosition_w)
    {
        struct LocalCollideParameters { int quality; int type; };
        const LocalCollideParameters parameters = { 1, 0 };
        CollisionInfo result;
        return ClientWorld::collide(camera.getParentCell(), cameraPosition_w, glowPosition_w, &parameters, result, 0x18cu, nullptr);
    }

    // CollisionWorld::objectWarped: the collision property of a placed object is told it was warped (GroundSceneRealObjects: an existing object placed again by a
    // create, a transform the server forced)
    void groundSceneObjectWarped(Object &object) { CollisionWorld::objectWarped(&object); }
    bool groundSceneIsMountForThisClientPlayer(const Object &creature)
    {
        const ClientObject *const clientObject = creature.asClientObject();
        const CreatureObject *const creatureObject = clientObject ? clientObject->asCreatureObject() : 0;
        return creatureObject && creatureObject->isPlayerMount();
    }
    // WanderController::realAlter: TerrainObject::getConstInstance -> getHeight(position, height); false without a terrain object
    bool wanderGetTerrainHeight(const Vector &position_w, float &height)
    {
        const TerrainObject *const terrain = TerrainObject::getInstance();
        return terrain && terrain->getHeight(position_w, height);
    }

    // ---- WorldSnapshot ----------------------------------------------------------------------------------------------------
    // GroundScene's SceneCreateObject handler passes the low dword of the network id of a client cached object the server replaced
    void worldSnapshotRemoveObject(int64_t id) { WorldSnapshot::removeObject(static_cast<int>(id)); }

    // ---- ClientDataFile -----------------------------------------------------------------------------------------------------
    // the SharedObjectTemplate client data loader -> ClientDataTemplateList::fetch(const char *)
    const SharedObjectTemplateClientData *loadClientData(const char *clientDataFileName) { return ClientDataTemplateList::fetch(clientDataFileName); }
    // dynamic_cast<ClientDataFile *> of the template's client data (+0x350)
    const ClientDataFile *getClientDataFile(const SharedObjectTemplate &objectTemplate) { return dynamic_cast<const ClientDataFile *>(objectTemplate.getClientData()); }
    void clientDataApplyEndBaselines(const ClientDataFile *clientData, ClientObject &object) { if (clientData) clientData->apply(&object); }
    void clientDataApplyOnOff(const ClientDataFile *clientData, ClientObject &object, bool on) { if (clientData) clientData->applyOnOff(&object, on); }
    void clientDataApplyDamageLevel(const ClientDataFile *clientData, ClientObject &object, bool on, float oldLevel, float newLevel)
    {
        if (clientData)
            clientData->applyDamage(&object, on, oldLevel, newLevel);
    }
    bool clientDataHasWearables(const ClientDataFile &clientData) { return clientData.hasWearables(); }

}

// ClientWorld::internalCollide asks the terrain object for CF_terrain and CF_terrainFlora hits.  The hooks' defaults
// answer "no hit", which would let the chase camera's rays (flags 0xcd) go through the ground.
void SetupClientGame::bindClientWorldTerrain()
{
    ClientWorldExternals::Hooks &cw = ClientWorldExternals::hooks();
    cw.hasTerrain = &terrainExists;
    cw.terrainCollide = &terrainCollideWorld;
    cw.terrainCollideObjects = &terrainCollideObjectsWorld;
}

// The mount / seat transitions of CreatureObject reach the saddle tables, the playback scripts, the ships and the ground scene through these seams.
// One function so that a test can assert every hook is bound; the saddle code reaches HardpointObject through SaddleExternals (the original calls it directly).
void SetupClientGame::bindMountSeams()
{
    SaddleExternals::hooks().createHardpointObject = &saddleCreateHardpointObject;
    SaddleExternals::hooks().getHardpointObjectName = &saddleGetHardpointObjectName;    // a dynamic_cast to HardpointObject, then +0xa0
    CreatureMountExternals::Hooks &mh = CreatureMountExternals::hooks();
    mh.isSpaceScene = &mountIsSpaceScene;
    mh.getSaddleObject = &mountGetSaddleObject;
    mh.getRiderPoseNameForMount = &mountGetRiderPoseNameForMount;
    mh.getRiderPoseForSaddleAppearance = &mountGetRiderPoseForSaddleAppearance;
    mh.addDressingToMount = &mountAddDressingToMount;
    mh.addRiderSaddleToMount = &mountAddRiderSaddleToMount;
    mh.createHardpointObject = &saddleCreateHardpointObject;
    mh.isHardpointObject = &mountIsHardpointObject;
    mh.sitOnSaddle = &mountSitOnSaddle;
    mh.standFromSaddle = &mountStandFromSaddle;
    mh.createRiderSpineTransformModifier = &mountCreateRiderSpineTransformModifier;
    mh.shipPilotMounted = &mountShipPilotMounted;
    mh.shipPilotDismounted = &mountShipPilotDismounted;
    mh.shipGunnerMounted = &mountShipGunnerMounted;
    mh.shipGunnerDismounted = &mountShipGunnerDismounted;
    mh.setGroundSceneCamera = &SpaceRuntimeStubBindings::setGroundSceneCamera;
}

// the flora collision, surface properties, glow line of sight and object warp seams (SetupClientGame::install calls it; one function so that a test can assert
// every hook is bound)
void SetupClientGame::bindWiringSeams()
{
    ProceduralTerrainAppearance::setAttachFloraCollisionFunction(&attachFloraCollision);
    TerrainShaderGroup::setFetchObjectTemplateFunction(&fetchSurfacePropertiesTemplate);
    GlowAppearance::setLineOfSightFunction(&glowLineOfSight);
    GroundSceneExternals::hooks().collisionWorldObjectWarped = &groundSceneObjectWarped;              // CollisionWorld::objectWarped after a server placement (UpdateTransform)
    // the banners and flags of the client data files with the wind they read, the non-collidable flora clearing, the terrain modification layers of the objects
    WorldRemaindersBindings::install();
}

void SetupClientGame::installFileAccess(const TreeFile &files)
{
    s_files = &files;
    WorldRemaindersBindings::setFiles(&files);                                        // the .lay files of the terrain modification layers
    IffSource::setTreeFile(&files);
    ObjectTemplateSupport::setFileOpener([&files](const std::string &name, std::vector<uint8_t> &out) { return files.open(name, out); });
    AppearanceTemplateList::setTreeFile(&files);
    PaletteArgb::setFileSource(&files);                                               // palette/*.pal (the customization palettes of the objects); the original opens them through the global TreeFile
    AppearanceTemplateList::setUnboundBindingFunction(&StandInAppearance::create);
    AppearanceTemplateList::setDefaultFallbackObserver(&logDefaultAppearanceFallback);   // the original falls back silently; the log names each one once
    // the libraries that keep the TreeFile out of their code (the original opens these files through the global TreeFile)
    SkelIff::setFileReader(&readSkeletalFile);                                        // skeletons, animations, .ash / .lat, .mgn / .lmg / .sat
    ClientEffectTemplateList::setFileSystem(&files);                                  // clienteffect/*.cef
    ClientEventManager::setFileSystem(&files);                                        // misc/client_event_source_dest_map.iff
    ClientCombatPlaybackManager::setFileSystem(&files);                               // combat/combat_manager.iff
}

const TreeFile *SetupClientGame::getFiles() { return s_files; }

// a subset of the original's install, see the header
void SetupClientGame::install(const Data &data, const ConfigFile &config)
{
    // the UI font locale, [SharedGame] fontLocale (ConfigSharedGame, default empty)
    UITextStyleManager::SetFontLocale(config.getKeyString("SharedGame", "fontLocale", 0, ""));
    s_installed = true;

    // ClientGameAppearanceEvents::install (the five appearance event ids; the lightsaber / thrown sword appearances read the
    // ids before any creature exists, so the lazy install of CreatureController would come too late)
    ClientGameAppearanceEvents::install();
    // the PortalProperty cell object factory (CellObjectHooks; the door style table load inside it is logged)
    CellObjectHooks::install();
    // Portal::createDoor (the DoorObject of a portal of a passable doorway, created when RenderWorld::install switches door creation on) and the door side of
    // Portal::setNeighbor
    PortalDoors::install();
    CellProperty::setAddToRenderWorldHook(&renderWorldAddObjectNotifications);     // RenderWorld::addObjectNotifications
    CellProperty::setPortalBarrierFactory(&portalBarrierAppearanceFactory);
    CellProperty::setForceFieldFactory(&forceFieldAppearanceFactory);

    // the extent statics (SimpleExtent) and the collision world (CollisionWorld::install with the terrain hooks of the world, BoxTree::install
    // The floor part of the world install (for the client): FloorMesh::install (the 'FLOR' binding).  The sharedObject floor seams
    // (appearance template floors, cell floors, PortalProperty's containing cell search) are bound to the floor library: the original calls it directly.
    {
        WalkSeams::installCollision(config);
        FloorMesh::install();
        FloorObjectHooks::install();
    }
    // the CollisionCallbackManager -> CollisionWorld registrations (made by CollisionCallbackManager::install
    // when CollisionCallbacks::install runs below), the slotted container of SlotCustomizationVariable::alter, the Guild / ManufactureSchematic create
    // functions of the object factory, the rotating dynamics of the interesting object disk and the resource container icon
    WorldObjectBindings::bindAll();

    // rendering side: the part of SetupClientGraphics::install (RenderWorld::install, CellProperty texture hooks) that the executable's
    // graphics set-up leaves to the world ----
    if (!DpvsBridge::load("."))
        Log::write("SetupClientGame: dpvs.dll could not be loaded; the world cannot be drawn");
    else if (!RenderWorld::isInstalled())
        RenderWorld::install();
    // the client's SetupClientGraphics::install (ClientGraphicsSetup) runs, at their original places; a host without
    // that install (the tests that start the game systems alone) gets them here
    CellProperty::setTextureHookFunctions(&textureFetch, &textureRelease);
    if (!TextureList::hasCleanupCallbackFunction(&CellProperty::releaseWorldCellEnvironmentTexture))
        TextureList::addCleanupCallbackFunction(&CellProperty::releaseWorldCellEnvironmentTexture);
    if (!CustomizableShaderTemplate::isInstalled())
        CustomizableShaderTemplate::install();

    // the terrain render statics (SetupClientTerrain -> ClientTerrainSorter, ShaderSet, array pools)
    ClientProceduralTerrainAppearance::ShaderSet::install();
    ClientTerrainArrayPools::install(false);
    ClientTerrainSorter::install();
    SetupClientTerrain::install(config, data.systemMemoryMegabytes);
    TerrainWiring::install();                                                         // the seams of the environment / sky classes and the default collaborators of the terrain appearance
    bindWiringSeams();
    EnvironmentExternals::setTreeFile(s_files);                                       // the colour ramps, environment tables and star / cloud data are read through the client's TreeFile

    // ---- the object system ----
    // the customization variables of the appearances: the original installs the manager inside SetupSharedGame::install (the application hands the
    // install to SetupSharedGame through SetupSharedGame::Data, see WorldObjectBindings::bindSharedGameCustomization).  Only a caller that did not run
    // SetupSharedGame with those installs (tests) reaches the fallback; in the client the manager is installed exactly once, there
    if (!AssetCustomizationManager::isInstalled())
        AssetCustomizationManager::install("customization/asset_customization_manager.iff");
    if (!data.viewer)
    {
        // the mount saddle tables, with the three literals, right before
        // CreatureObject::install in the original's game branch; the saddle code reaches HardpointObject through SaddleExternals (the original calls it
        // directly).  createVehicleHoverDynamicsClient is bound by VehicleHoverBinding::install below.
        bindMountSeams();                                                              // the SaddleExternals / CreatureMountExternals hooks, see below
        SaddleManager::install("datatables/mount/logical_saddle_name_map.iff", "datatables/mount/saddle_appearance_map.iff",
                               "datatables/mount/rider_pose_map.iff");
        VehicleHoverBinding::install();                                               // the hover terrain probes and VehicleHoverDynamicsClient for the saddle of hover vehicles
    }
    ClientObjectTemplates::installAll(data.viewer);                                   // the Client*ObjectTemplate installs
    if (!data.viewer)
        ClientObjectTerrainModificationNotification::install();                       // between of that list; it only registers its debug flag
    CreatureBuildingInstall::installCreatureBuilding();                               // CreatureObject::install + the factory functions + ClientController

    ClientObjectExternals::Hooks &co = ClientObjectExternals::hooks();
    co.getObjectById = &getObjectById;
    co.getPlayer = &getPlayer;
    co.hasScene = &hasScene;
    co.getSinglePlayer = &getSinglePlayer;
    co.createContainedByProperty = &createContainedBy;
    co.containedBySetNetworkId = &containedBySetNetworkId;
    co.createSlottedContainmentProperty = &createSlottedContainment;
    co.slottedContainmentAddArrangement = &slottedContainmentAddArrangement;
    co.slottedContainmentGetCurrentArrangement = &slottedContainmentGetCurrentArrangement;
    co.slottedContainmentSetCurrentArrangement = &slottedContainmentSetCurrentArrangement;
    co.createVolumeContainmentProperty = &createVolumeContainment;
    co.volumeContainmentGetVolume = &volumeContainmentGetVolume;
    co.volumeContainmentSetVolume = &volumeContainmentSetVolume;
    co.createSlottedContainer = &createSlottedContainer;
    co.createVolumeContainer = &createVolumeContainer;
    co.volumeContainerRecalculate = &volumeContainerRecalculate;
    co.enqueueCommand = &clientObjectEnqueueCommand;                                  // ClientCommandQueue::enqueueCommand (the container transfers of ContainerInterface)
    co.containerRemoveItem = &containerRemoveItem;
    co.containerAddItem = &containerAddItem;
    co.containerExposesItem = &containerExposesItem;
    co.cellAddItem = &cellAddItem;
    co.slottedContainerAddItem = &slottedContainerAddItem;
    co.slottedContainerChangeArrangement = &slottedContainerChangeArrangement;
    co.cellSetPortalTransitionsEnabled = &cellSetPortalTransitionsEnabled;
    co.createPortalProperty = &createPortalProperty;
    co.portalPropertyCreateAppearance = &portalPropertyCreateAppearance;
    co.renderWorldAddObjectNotifications = &renderWorldAddObjectNotifications;
    co.requestUnknownObject = &WorldSnapshot::loadIfClientCached;
    // TangibleObject::filterLocalizedName and CreatureObject::filterLocalizedName call the prose formatter directly in every mode
    // so the hook is bound here for the viewer as well, not only by VehicleHoverBinding::install in the !viewer branch above (idempotent; VehicleHoverBinding::install
    // also binds it for the tests that install the vehicle seams alone)
    TangibleNameDecoration::install();
    // the client data files (the template's +0x350 through the loader, the apply calls of endBaselines / damage)
    co.getClientDataFile = &getClientDataFile;
    co.clientDataFileApplyEndBaselines = &clientDataApplyEndBaselines;
    co.clientDataFileApplyOnOff = &clientDataApplyOnOff;
    co.clientDataFileApplyDamageLevel = &clientDataApplyDamageLevel;
    CreatureBuildingExternals::hooks().clientDataHasWearables = &clientDataHasWearables;
    CreatureBuildingExternals::hooks().getBuildingNotification = &getBuildingNotification;
    InteriorBindings::install();                                                            // the cell render world notification, environment block, floor
    // bound elsewhere: the rotating dynamics and the resource container icon by WorldObjectBindings::bindAll (above), the "callback manager" (TangibleObject's
    // CallbackReceiver on CuiPreferences' show-interesting-appearance callback) by the CUI screen hosts
    // (ChatPrefsHooks.cpp, ClientScreenHosts::installAll; CuiPreferences links this library, so it cannot be bound from here)

    // the members other installs bound before (SetupClientObject -> SetupClientObjectSpecial::bindClientObjectHost, the shadow seams) are kept
    ClientObjectHost host = ClientObjectHost::get();
    host.renderWorldAddObjectNotification = &renderWorldAddObjectNotificationsPtr;
    ClientObjectHost::set(host);

    // ShipObject::install, DynamicDebrisObject::install, ShipObjectDestruction::install and the K_Ship factory
    // function (operator new(0xdb8) + ShipObject::ShipObject).  The ShipObject controller / power effect seams point at the controllers, and the
    // SpaceControlExternals seams this library can answer are bound here (the ConfigFile, the GroundScene cameras and controller message queue, head
    // tracking, the turret camera collision, the nebula hits, the space dust).  The CUI system messages / damage log (sendSystemMessage, shipDamageMessage) are bound
    // by the user interface libraries, the collision world sweep by SpaceRuntimeStubBindings::install below.  ShipObjectExternals::flyByCameraSetShip
    // relies on the fly by camera 4 that GroundScene::init creates.
    {
        s_spaceControlConfig = &config;
        SpaceControlExternals::Hooks &sc = SpaceControlExternals::hooks();
        sc.configGetFloat = &spaceControlConfigGetFloat;
        sc.getGroundSceneCameraMode = &spaceControlGetGroundSceneCameraMode;
        sc.setCurrentCamera = &SpaceRuntimeStubBindings::setGroundSceneCamera;
        sc.headTrackingEnabled = &ClientHeadTracking::getEnabled;
        sc.headTrackingGetYawAndPitch = &ClientHeadTracking::getYawAndPitch;
        sc.collideCamera = &spaceControlCollideCamera;
        sc.nebulaHandleServerHit = &spaceControlNebulaHit;
        sc.nebulaHandleServerEnvironmentalDamage = &spaceControlNebulaEnvironmentalDamage;
        sc.createDust = &spaceControlCreateDust;                                      // the space dust of the cockpit / turret cameras
        sc.getGameMessageQueue = &Game::getGameMessageQueue;                          // GroundScene (the controllers read the input of the scene's map)
        ShipDynamicsModel::setMapWidthProvider(&spaceControlMapWidth);                // the zone clamp of the ship dynamics (TerrainObject)
        sc.destroyDust = &spaceControlDestroyDust;
        SpaceManagersExternals::hooks().shipControllerRespondToCollision = &spaceManagersShipControllerRespondToCollision;
        SpaceControl::bindShipObjectHooks();
        // ShipObject::addToWorld -> ClientShipObjectTemplate::applyInteriorLayout -> ClientInteriorLayoutManager::applyInteriorLayout
        ShipObjectExternals::hooks().applyInteriorLayout = [](ShipObject &ship) {
            if (const ClientShipObjectTemplate *const shipTemplate = dynamic_cast<const ClientShipObjectTemplate *>(ship.getObjectTemplate()))
                shipTemplate->applyInteriorLayout(ship);
        };
        ShipObjectExternals::hooks().flyByCameraSetShip = &shipFlyByCameraSetShip;
        // the player's ship flying into / out of a nebula (ShipObject nebula tracking): the ambient sound of the nebula fades in and out
        ShipObjectExternals::hooks().nebulaPlayerEnter = &NebulaManagerClient::handlePlayerEnter;
        ShipObjectExternals::hooks().nebulaPlayerExit = &NebulaManagerClient::handlePlayerExit;
        // RenderWorld::addObjectNotifications for the objects the ship code adds below the ship -- the cockpit frame of CockpitCamera::setActive
        // and the component attachments (ShipObjectAttachments).  It gives them the OcclusionNotification; without it their DPVS objects keep
        // the matrix of the moment they entered the world and the cockpit is culled once the ship has flown away
        ShipObjectExternals::hooks().addRenderWorldNotifications = &RenderWorld::addObjectNotifications;
        // `if (ship +0x8c) *(ship +0x8c + 0x7a) = player`: the CollisionProperty of the player's ship collides as the player's
        ShipObjectExternals::hooks().setPlayerCollision = [](Object &ship, bool isPlayer) {
            if (CollisionProperty *const collision = ship.getCollisionProperty())
                collision->setPlayer(isPlayer);
        };
    }
    if (!data.viewer)
    {
        // WanderController::install (after DynamicDebrisObject and before ClientNoBuildNotification
        // TurretObject in the original; it registers its debug flag and exit chain entry and reads the [WanderController] keys) and its terrain height
        WanderController::hooks().getTerrainHeight = &wanderGetTerrainHeight;
        WanderController::install(config);
        // the controller installs of the original list, just before ShipObject::install
        PlayerCreatureController::install();                                          // the controller GroundScene gives the player; before the ship controllers in the original list
        PlayerShipController::install();
        ShipController::install();
        RemoteShipController::install();
        PlayerShipTurretController::install();
    }
    ShipObjectInstall::installShipObject();

    // the structure classes (K_Factory -> FactoryObject, K_BattlefieldMarker -> BattlefieldMarkerObject, the installation
    // synchronized UI, the no-build / lot notifications and the outline objects), TurretObject::install and
    // the LotManager that World::install creates (bound before ClientWorld::install below).  LotManager::TerrainQueries and the
    // StructureVisualExternals terrain / render world / ribbon hooks (StructureSeams) are bound by TerrainSeams::bind below.
    StructureInstall::installStructures();
    TurretObject::install();
    LotManagerInstall::install();
    // the unconditional install block (LightsaberAppearanceTemplate, LightsaberAppearance, LightsaberCollisionManager,
    // Bloom) and the bindings of the lightsaber seams and of the Bloom calls of CuiIoWin::draw
    CombatVisualsInstall::installLightsabersAndBloom(config);

    ObjectExternals::installSharedObjectHooks();                                      // the container / world / alter scheduler hooks (idempotent)
    ClientWorld::install(&ClientWorld::defaultCollisionDetectionFunction);

    ClientWorldExternals::Hooks &cw = ClientWorldExternals::hooks();
    cw.getPlayer = &getPlayer;
    bindClientWorldTerrain();                                                         // hasTerrain, terrainCollide, terrainCollideObjects
    cw.renderCamera = &renderCamera;
    cw.addTerrainRenderHooks = &addTerrainRenderHooks;
    cw.removeTerrainRenderHooks = &removeTerrainRenderHooks;
    cw.executeClientCommands = &executeClientCommands;

    CameraExternals::Hooks &cx = CameraExternals::hooks();
    cx.renderWorldHideObject = &renderWorldHideObject;
    cx.renderWorldDrawScene = &renderWorldDrawScene;
    cx.loadFile = &loadFile;
    cx.gameGetPlayer = &getPlayer;                                                    // DebugPortalCamera (Game::getPlayer)
    cx.playerControllerWarpClient = [](void *controller, const Transform &transform) {
        if (controller)
            static_cast<PlayerCreatureController *>(controller)->sendDataTransform(transform);
    };

    GroundSceneExternals::Hooks &gh = GroundSceneExternals::hooks();
    gh.hasTerrain = &terrainExists;
    gh.isWithinTerrainBoundaries = &withinTerrainBoundaries;
    gh.creatureContainmentUpdate = &groundSceneCreatureContainmentUpdate;
    gh.isMountForThisClientPlayer = &groundSceneIsMountForThisClientPlayer;
    gh.cellSetAccessAllowed = &groundSceneCellSetAccessAllowed;
    gh.isCellObject = &groundSceneIsCellObject;                                       // the dynamic_cast to CellObject in SceneDestroyObject
    gh.collisionWorldObjectWarped = &groundSceneCollisionObjectWarped;                // CollisionWorld::objectWarped
    // the ship cases of the object stream (enter by hyperspace, leave by hyperspace, the piloted ship, the destruction
    // sequence) and the space controller messages 0x3fe / 0x42d / 0x42e / 0x42f of PlayerCreatureController::handleMessage (the live path into space)
    SpaceLiveBindings::install();
    SpaceRuntimeStubBindings::install();                                              // the sphere sweep, the barrel recoil, GroundScene::setCurrentCamera for the ship

    TerrainSeams::bind();                                                             // placement, particles, wander, lots, footprints, creature ground info on the real terrain
    WalkSeams::bind();                                                                // ClientCollisionProperty, the cell and player lights, PlayerCreatureController and chase camera seams

    // the datapad seams this library can answer.  The others (DatapadExternals.h names each) are bound where their targets live: GameNetwork::send
    // (sendGameMessage) by GameNetworkBindings, the quest alarm sound by AudioBindings, the CUI ones by the user interface; the region debug drawing stays on its default.
    DatapadExternals::Hooks &dx = DatapadExternals::hooks();
    dx.getSceneId = &Game::getSceneId;
    dx.getPlayerCreature = &Game::getPlayerCreature;
    dx.getPlayerObject = &Game::getPlayerObject;
    dx.getFrameNumber = &Game::getFrameNumber;

    // the server messages the datapad managers' Listeners receive (AttributeListMessage, GetMapLocationsResponseMessage); the managers are
    // installed by Game::install, so the receivers check that
    gh.attributeListReceived = &attributeListReceived;
    gh.worldSnapshotRemoveObject = &worldSnapshotRemoveObject;
    GroundSceneMessages::clearExternalHandlers();
    // "GetMapLocationsResponseMessage" is not an external handler of the object stream store: PlanetMapManagerClient's own Listener
    // receives it through MessageDispatch and decodes it, as the original does (a handler here as well would apply every answer twice)

    // the particle / client data file / wing / quest alarm / ship sound seams (Object -> AudioObject adapter).  The original calls Audio directly from
    // those libraries in every mode, so the seams are bound outside the !viewer branch (viewer mode included).
    AudioBindings::install();

    if (!data.viewer)
    {
        // the client data files.  The loader is set at the top of the original's game branch, ClientDataTemplateList
        // and ClientDataFile are installed in the template block before the playback steps; no object template is loaded in between.
        SharedObjectTemplate::setClientDataLoader(&loadClientData);
        ClientDataTemplateList::install();
        ClientDataFile::install();

        // the playback, effect and alarm steps of the original list (after the object template block, before GroundScene::install), in their order.  They need
        // SetupClientAnimation (WinMain) to have run.
        ClientEffectExternals::Hooks &fx = ClientEffectExternals::hooks();
        fx.getPlayerCreature = &getPlayerCreatureObject;
        fx.getCamera = &getGameCamera;
        fx.getTerrainHeight = &getEffectTerrainHeight;
        fx.isSpace = &gameIsSpace;
        // left on their defaults: getPlayerPilotedShip (space), getScreenShake (CuiPreferences).  getEffectForEvent (ClientDataFile) and the
        // playSound / attachSound of the effects are bound by CombatEffectBindings::install below.

        SetupClientGamePlayback::install(true);                                       // the action templates, GamePlaybackScript::install
        CombatActionBindings::install();                                              // PlaySkeletalAnimationAction::install ..., the runtime actions of the templates, the projectile hooks
        FireTurretBinding::install();                                                 // the object part of FireTurretActionTemplate::update (GamePlaybackServices::fireTurret)
        ClientEffectTemplateList::install();
        ClientEffectManager::install();
        ClientEventManager::install();
        CombatEffectBindings::install();                                              // the Listeners of ClientEffectManager / ClientEventManager, the weapon effect templates, the animation message callback
        PlayerMusicManager::install();                                                // the performance tables; alter runs in GroundScene
        PlayerMusicManagerPerformance::install();                                     // the sample finished timer and the tear down of the band
        GameMusicBindings::install(&config);                                          // the GameMusicManager world (terrain environment blocks, creature state, space ships); GroundScene::init runs GameMusicManager::install
        AlarmManager::install();
        // CombatSpecialMoveVisualData::install("combat/special_move_visuals.iff") (after the installs of other
        // libraries) and the combat playback's special move effect
        if (s_files)
            CombatVisualsInstall::installSpecialMoveVisuals(*s_files);
        // StartTrailsAction::install (after ClientGameNetworkConnection / InputActivityManager; it only registers its ExitChain entry)
        StartTrailsAction::install();
        SetupClientParticle::setAddNotificationsFunction(&addIntangibleNotification);
        CelestialObject::setCollideFunction(&celestialCollide, 0x1ff);
        // ClientUniverse::install and ResourceClassObject::loadTreeFromIff, right before GroundScene::install in the original.
        // The resource class tree is what ResourceIconManager (the icon of a ResourceContainerObject, bound by WorldObjectBindings) walks up for a class without an icon;
        // without a Universe the first resource container dies in Universe::getInstance (Fatal).
        ClientUniverse::install();
        ResourceClassObject::loadTreeFromIff();
    }

    GroundScene::install();                                                           // in the middle of the original's template block

    if (!data.viewer)
    {
        // the WorldSnapshot.  The building interior layout hooks and the cell notification of CellObject are the seams through which the object
        // library reaches the snapshot library (the original calls them directly).
        BuildingInteriorLayouts::install();
        WorldSnapshot::install(&config);
        WorldSnapshot::setEnvironment(Game::getSinglePlayer(), WorldSnapshot::getIgnorePobChangesSwitch(), WorldSnapshot::getPreloadWorldSnapshotSwitch());
        ClientInteriorLayoutManager::install(&config, false);                          // data byte 1: clear it in WinMain

        SlotCustomizationVariable::install();
        SlotRule::install();
        SlotRuleManager::install("customization/slot_rule_manager.iff");
        ProjectileDynamics::install();

        // the space combat managers, in the original's order.  ConfigClientGame::getPreloadWorldSnapshot
        // is the same switch the WorldSnapshot engine reads.  The other SpaceManagersExternals seams are bound elsewhere: Missile, Countermeasure and
        // ShipProjectile by SpaceCombatInstall::install below, ShipController above, Game::getPlayerPath by the user interface.
        SpaceManagersExternals::hooks().getPreloadWorldSnapshot = &WorldSnapshot::getPreloadWorldSnapshotSwitch;
        // the space visuals seams this library can answer (terrain map width, the space terrain and its environment's lights / objects, the player's commands,
        // waypoints, sounds on objects, Game::getElapsedTime -- accumulated by Game::runGameLoopOnce).  The group mission critical objects
        // are bound by the user interface.
        SpaceVisualsExternals::Hooks &spaceVisuals = SpaceVisualsExternals::hooks();
        spaceVisuals.getTerrainMapWidthInMeters = &spaceVisualsTerrainMapWidth;
        spaceVisuals.querySpaceTerrain = &spaceVisualsQuerySpaceTerrain;              // the ClientSpaceTerrainAppearance cast
        spaceVisuals.getSpaceEnvironmentParallelLights = &spaceVisualsParallelLights;
        spaceVisuals.addSpaceEnvironmentObject = &spaceVisualsAddEnvironmentObject;
        spaceVisuals.playerHasCommand = &spaceVisualsPlayerHasCommand;
        spaceVisuals.getWaypointLists = &spaceVisualsWaypointLists;                   // ClientWaypointObject
        spaceVisuals.attachSoundToObject = &spaceVisualsAttachSound;
        spaceVisuals.detachSoundsFromObject = &spaceVisualsDetachSounds;
        spaceVisuals.getElapsedTime = &Game::getElapsedTime;
        ProjectileManager::install();
        MissileManager::install();
        FormManagerClient::install();
        ClientAsteroidManager::install();
        ShipWeaponGroupManager::install();
        CollisionCallbacks::install();
        ShipTargetAppearanceManager::install();
        // SpaceDeath::install: SpaceCombatInstall::install below
        // NebulaManagerClient::install runs NebulaShellShaderPrimitive::install and NebulaVisualQuad::install first, as the original does
        NebulaManagerClient::install();
        ClientShipTargeting::install();
        DustAppearance::install();
        SpacePreloadedAssetManager::install();
        // ShipComponentDescriptor::fetchSharedObjectTemplates: every ship component descriptor that SetupSharedGame loaded
        // fetches its shared object template (ObjectTemplateList::fetch)
        ShipComponentDescriptor::fetchSharedObjectTemplates();
        CockpitCamera::install();
        // the ship target indicator of the cockpit / turret cameras: its DebugFlags key "disable" (true unless the configuration clears it),
        // the "showTargetStatusForAllShips" option, the dynamic vertex buffer, the ExitChain entry; GroundScene keeps the object (+0xd4) and draws it
        SpaceTargetBracketOverlay::install();
        ZoneMapObject::install();
        HyperspaceIoWin::install();                                                   // scene/hyperspace.iff, the stage sounds
        ShipHitEffectsManagerClient::install();
        ShipComponentPowerEffectsManagerClient::install();
        DroidProgramSizeManager::install();
        // ClientHeadTracking::install, the last call of the list: the "Path" value of the NaturalPoint registry key, NPClient.dll
        // and its signature / registration exports through the Win32 Host (no NPClient installed = not supported, the enable flag stays false)
        ClientHeadTracking::setHost(ClientHeadTracking::getWin32Host());
        ClientHeadTracking::install();
        // the ShipObject seams (ShipObjectExternals) reach the managers installed above; the original calls them directly
        SpaceManagers::bindShipObjectExternals();
        // ShipProjectile::install, SpaceDeath::install, the Missile / Countermeasure / ShipProjectile seams of SpaceManagersExternals and the
        // ClientDataFile seams of ShipObjectExternals
        SpaceCombatInstall::install();
        // the wing of a ship (WingDynamics, made by ClientDataFile for the wing children) follows the ship's "wings opened" condition; unbound, every wing
        // would log UNIMPLEMENTED each frame and stay closed
        WingDynamics::externals().isWingsOpened = &wingDynamicsIsWingsOpened;
    }
    // what is left of the original list.  Installed elsewhere (by the application, after the game exists, because their Hosts live above this library):
    // ClientSecureTradeManager, MatchMakingManager, CustomerServiceManager, ClientTextManager, CommunityManager, ChatLogManager,
    // AwayFromKeyBoardManager (ClientScreenHosts::installAfterGame, AwayFromKeyBoardHost.cpp), ClientObjectTemplate .. (ClientObjectTemplates::installAll), ClientGameAppearanceEvents
    // (above), the SharedObjectTemplate client data loader (above), PlayerCreationManagerClient (CreationPlayerBindings), TerrainWiring::install.
    // Installed above: the UI font locale (at the top of install), the CelestialObject collide function (the
    // sun / moon occlusion query) and SpaceTargetBracketOverlay.  Not installed, with no effect: the explicit creation of the string id registry, which is
    // created on first use anyway, and the audio / particle debug text callbacks, which the original stores
    // into globals that none of its functions reads.
}

void SetupClientGame::remove()
{
    s_installed = false;
}

bool SetupClientGame::isInstalled() { return s_installed; }
