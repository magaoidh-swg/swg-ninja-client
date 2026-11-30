// CreatureBuildingExternals.cpp -- default implementations of the creature / building seams (see CreatureBuildingExternals.h).  Every default that stands for
// behaviour logs "UNIMPLEMENTED: ..." once and returns the most conservative result.
#include "CreatureBuildingExternals.h"
#include <cstdio>

#include "ObjectExternals.h"

namespace
{
    using ObjectExternals::unimplemented;

    void defaultRenderWorldAddCellNotification(Object &)
    {
        unimplemented("CellObject: RenderWorld cell notification: not added to the cell object");
    }
    const ObjectNotification *defaultGetBuildingNotification()
    {
        unimplemented("BuildingObject: portal / door notification singleton: not added to the building");
        return 0;
    }
    Object *defaultCreateCellLight(const CellLightDescription &)
    {
        unimplemented("CellObject::endBaselines: Light objects of the portal cell are not created");
        return 0;
    }
    bool defaultCellDebugLight() { return false; }   // the configuration flag is zero-initialised
    bool defaultGetCellFloor(CellObject &, CellFloorSource &out)
    {
        unimplemented("CellObject::endBaselines: floor mesh triangles / free edges of the cell (FloorMesh)");
        out.valid = false;
        return false;
    }
    bool defaultGetCellEnvironment(const char *, const char *, CellEnvironment &)
    {
        unimplemented("CellObject::endBaselines: environment block of the cell: no environment texture / fog");
        return false;
    }
    TerrainLayerBase *defaultFindTerrainLayer(const char *)
    {
        unimplemented("BuildingObject / IntangibleObject: TerrainModificationHelper::importLayer is not bound");
        return 0;
    }
    void defaultBuildingAddInteriorLayout(Object &)
    {
        unimplemented("BuildingObject::addToWorld: client only interior layout objects");
    }
    const void *defaultBuildingGetInteriorLayout(const Object &)
    {
        unimplemented("BuildingObject::getInteriorLayout: the InteriorLayoutReaderWriter of ClientBuildingObjectTemplate (+0x448) is not reconstructed");
        return 0;
    }
    bool defaultTerrainIsPositionValid(const Vector &)
    {
        unimplemented("ClientController: TerrainObject::isPositionInMap: every position is accepted");
        return true;
    }

    uint32_t defaultGetSyncStamp() { return 0; }   // without a connection
    void defaultSendControllerMessage(const ControllerSendRequest &, bool)
    {
        unimplemented("ClientController::sendControllerMessage: GameNetwork::send: the message is dropped");
    }
    void defaultClientControllerMessage(ClientController &, int message, const MessageQueue::Data *)
    {
        // the message id is part of the text, so each unconsumed id is logged once
        char text[160];
        std::snprintf(text, sizeof(text), "ClientController::handleMessage: no consumer of controller message 0x%x", static_cast<unsigned>(message));
        unimplemented(text);
    }

    bool defaultGetCreatureGroundInfo(const CreatureObject &, CreatureBuildingExternals::CreatureGroundInfo &)
    {
        unimplemented("CreatureController::getGroundInfo: terrain height / water height / floor of the creature");
        return false;
    }

    bool defaultGetMoodAnimationName(uint8_t, std::string &)
    {
        // answers "neutral" for mood 0 and the emote animation of the mood table (MoodManagerClient, string table "mood_types") otherwise.  The table is not
        // installed by the application yet, so no id is answered: the animation mood stays what the server sent (answering "neutral" for the fallback lookup of an
        // unknown id would overwrite the server's animation mood of every creature with a mood)
        unimplemented("CreatureObject::moodChanged: mood animation table: MoodManagerClient is not installed, the animation mood stays");
        return false;
    }
    bool defaultGetGroupLevel(const Object &, int &)
    {
        unimplemented("CreatureObject::getLevel: level of the group object (*(short *)(group + 0x328)): the creature's own level is used");
        return false;
    }
    bool defaultPostIncapDeathPostureChangeLockout() { return false; }   // ConfigFile::getKeyBool default false
    bool defaultDisableVehicleRiderCombatAnimationState() { return true; }   // ConfigFile::getKeyBool default 1
    bool defaultClientDataHasWearables(const ClientDataFile &)
    {
        unimplemented("CreatureObject::updateDefaultClothing: ClientDataFile::hasWearables: the client data wearables do not suppress the default underwear");
        return false;
    }
    bool defaultDisableCreatureTurningAnimation() { return false; }          // ConfigFile::getKeyBool default 0

    Object *defaultFindClosestChair(const NetworkId &, const Vector &)
    {
        unimplemented("CreatureController::handleMessage 0x13b: findClosestInRangeChair (the world query is not bound): the creature sits on the ground");
        return 0;
    }
    void defaultSitCreatureOnChair(Object &, Object &) { unimplemented("CreatureController::handleMessage 0x13b: GamePlaybackScript::sitCreatureOnChair"); }
    void defaultStandFromChair(Object &) { unimplemented("CreatureObject::setVisualPosture: GamePlaybackScript::standFromChair is not bound"); }
    void defaultQueueFlourish(Object &, int) { unimplemented("CreatureController::handleMessage 0x166: PlayerMusicManager::queueFlourish"); }
    void defaultAddModifier(uint32_t, float) { unimplemented("CreatureController::handleMessage 0x229: CuiModifierManager::addModifier"); }
    void defaultRemoveModifier(uint32_t) { unimplemented("CreatureController::handleMessage 0x22a: CuiModifierManager::removeModifier"); }
    Object *defaultCreateShadowBlob(float)
    {
        unimplemented("CreatureObject::endBaselines: ShadowBlobObject (the blob shadow of the creature): the creature has no blob shadow");
        return 0;
    }

    void defaultStartPerformance(CreatureObject &) { unimplemented("CreatureObject::performanceTypeChanged: PlayerMusicManager::startPerformance is not bound"); }
    void defaultStopPerformance(CreatureObject &) { unimplemented("CreatureObject::performanceTypeChanged: PlayerMusicManager::stopPerformance is not bound"); }
    void defaultAnimationMessage(Object &, const CrcString &)
    {
        unimplemented("creature animation message callback: client events / swing and hit effects of animation messages are not played");
    }
    void defaultSendPostureMessage(const StringId &)
    {
        unimplemented("CreatureObject::setVisualPosture: CuiSystemMessageManager::sendFakeSystemMessage is not bound; the posture message is not shown");
    }
    void defaultDetachSounds(Object &, float)
    {
        unimplemented("CreatureObject::setVisualPosture: Audio::detachSound is not bound; the sounds of the dying creature keep playing");
    }

    void defaultGroupInviterChanged(CreatureObject &)
    {
        unimplemented("CreatureObject::groupInviterChanged: GroupManager is not bound; a group invitation is neither answered nor shown");
    }

    CreatureBuildingExternals::Hooks makeDefaults()
    {
        CreatureBuildingExternals::Hooks h;
        h.renderWorldAddCellNotification = &defaultRenderWorldAddCellNotification;
        h.getBuildingNotification = &defaultGetBuildingNotification;
        h.createCellLight = &defaultCreateCellLight;
        h.cellDebugLight = &defaultCellDebugLight;
        h.getCellFloor = &defaultGetCellFloor;
        h.getCellEnvironment = &defaultGetCellEnvironment;
        h.findTerrainLayer = &defaultFindTerrainLayer;
        h.buildingAddInteriorLayout = &defaultBuildingAddInteriorLayout;
        h.buildingGetInteriorLayout = &defaultBuildingGetInteriorLayout;
        h.terrainIsPositionValid = &defaultTerrainIsPositionValid;
        h.getSyncStamp = &defaultGetSyncStamp;
        h.sendControllerMessage = &defaultSendControllerMessage;
        h.clientControllerMessage = &defaultClientControllerMessage;
        h.getCreatureGroundInfo = &defaultGetCreatureGroundInfo;
        h.getCreatureGroundInfoReusing = nullptr;   // the improved path only: TerrainSeams binds it
        h.getMoodAnimationName = &defaultGetMoodAnimationName;
        h.getGroupLevel = &defaultGetGroupLevel;
        h.postIncapDeathPostureChangeLockout = &defaultPostIncapDeathPostureChangeLockout;
        h.disableVehicleRiderCombatAnimationState = &defaultDisableVehicleRiderCombatAnimationState;
        h.disableCreatureTurningAnimation = &defaultDisableCreatureTurningAnimation;
        h.clientDataHasWearables = &defaultClientDataHasWearables;
        h.findClosestChair = &defaultFindClosestChair;
        h.sitCreatureOnChair = &defaultSitCreatureOnChair;
        h.standFromChair = &defaultStandFromChair;
        h.queueFlourish = &defaultQueueFlourish;
        h.addModifier = &defaultAddModifier;
        h.removeModifier = &defaultRemoveModifier;
        h.createShadowBlob = &defaultCreateShadowBlob;
        h.startPerformance = &defaultStartPerformance;
        h.stopPerformance = &defaultStopPerformance;
        h.animationMessage = &defaultAnimationMessage;
        h.sendPostureMessage = &defaultSendPostureMessage;
        h.detachSounds = &defaultDetachSounds;
        h.groupInviterChanged = &defaultGroupInviterChanged;
        return h;
    }

    CreatureBuildingExternals::Hooks s_hooks = makeDefaults();
}

CreatureBuildingExternals::Hooks &CreatureBuildingExternals::hooks() { return s_hooks; }

void CreatureBuildingExternals::resetHooks() { s_hooks = makeDefaults(); }
