// CreatureBuildingExternals.h -- the seams between the creature / player / building / cell / controller classes (creatures-buildings package) and the
// neighbouring packages that are NOT part of it (render world, Light objects, floor meshes, terrain, user interface, mood tables, game network).
//
#ifndef SWG_CLIENT_GAME_OBJECT_CREATUREBUILDINGEXTERNALS_H
#define SWG_CLIENT_GAME_OBJECT_CREATUREBUILDINGEXTERNALS_H

#include "Colors.h"
#include "CrcString.h"
#include "MessageQueue.h"
#include "NetworkController.h"
#include "NetworkId.h"
#include "Transform.h"
#include "Vector.h"

#include <cstdint>
#include <string>
#include <vector>

class CellObject;
class ClientDataFile;
class ClientController;
class Object;
class ObjectNotification;
class StringId;
class Texture;
class TerrainLayerBase;
namespace FastAlters { struct TerrainHeightReuse; }   // src/shared/fastAlters/FastAlters.h

// the data of one light of a portal cell as CellObject::endBaselines hands it to the Light class (clientObject Light
// constructor, not part of this package)
struct CellLightDescription
{
    int lightType;                 // 0 ambient, 1 parallel, 3 point (the original maps the template type 2 to the Light constructor type 3)
    float diffuse[4];              // a, r, g, b
    float specular[4];             // a, r, g, b
    Transform transform;           // object to parent transform of the light inside the cell (types 1 and 3)
    bool hasTransform;             // types 1, 3: the transform is applied with Object::setTransform_o2p
    bool hasAttenuation;           // type 3 (point light): constant / linear / quadratic attenuation
    float attenuation[3];
    bool diffuseOnly;              // the first light of a pair: the specular part is disabled (Light flag byte +0x11d = 0)
    bool specularOnly;             // the second light of a pair: black diffuse colour, the diffuse part is disabled (Light flag byte +0x11c = 0)
};

// the environment block of a cell (texture and fog)
struct CellEnvironment
{
    const Texture *texture;
    bool fogEnabled;
    VectorArgb fogColor;
    float fogDensity;
    CellEnvironment() : texture(0), fogEnabled(false), fogColor(), fogDensity(0.0f) {}
};

// the data of the floor of a cell that CellObject::endBaselines copies out of the floor mesh
// FloorMesh vtable: vertex count 0x38 / vertex 0x3c / triangle count 0x44, triangle record.  Default: no floor.
struct CellFloorTriangle
{
    int corner[3];                 // vertex indices (+0, +4, +8)
    int edgeType[3];               // +0x28: 1 = ordinary edge
    int neighbor[3];               // +0x4c: neighbouring triangle index, -1 = none
};

struct CellFloorSource
{
    std::vector<Vector> vertices;
    std::vector<int> indices;                  // three vertex indices per triangle (FloorMesh)
    std::vector<CellFloorTriangle> triangles;
    bool valid;
    CellFloorSource() : valid(false) {}
};

class CreatureObject;

namespace CreatureBuildingExternals
{
    // the ground below a creature (CreatureController::getGroundInfo outside buildings): terrain height / normal / water height, or the floor the creature
    // stands on
    struct CreatureGroundInfo
    {
        bool onTerrain;       // the terrain height query succeeded
        bool swimming;        // the water surface is above the swim height limit
        Vector normal;        // defaults to the up vector
        float height;         // the terrain (or floor) height
        float waterHeight;    // the water height (-10000 for a floor)
    };

    struct Hooks
    {
        // ---- render world / lights / terrain / interior layout --------------------------------------------------------------------------
        // Object::addNotification, called by the CellObject constructor.  Default: not added.
        void (*renderWorldAddCellNotification)(Object &cell);
        // the notification singleton (a portal / door notification class) every BuildingObject gets.  Default: none.
        const ObjectNotification *(*getBuildingNotification)();
        // creates a Light object of the description (operator new(0x128) + Light constructor); the caller attaches it to the cell.  Default: NULL.
        Object *(*createCellLight)(const CellLightDescription &light);
        // create one extra white debug light in every cell.  Default: false.
        bool (*cellDebugLight)();
        // the floor of the cell (CellProperty::getFloor -> FloorMesh).  Default: false (the edge / triangle lists of the cell stay empty).
        bool (*getCellFloor)(CellObject &cell, CellFloorSource &out);
        // the environment block of the cell (table lookup of "<layout short name>_<cell name>", then "<layout short name>_default", then "default_default";
        // block accessors texture, fog enabled, fog colour, fog density).  Default: false (no block).
        bool (*getCellEnvironment)(const char *layoutShortName, const char *cellName, CellEnvironment &out);
        // TerrainModificationHelper::importLayer(file name): the terrain modification layer loaded from the template's terrainModificationFileName (BuildingObject)
        // or from "terrain/poi_small.lay" (IntangibleObject::makeFlattenedTheater); NULL when it cannot be loaded.  Default: NULL.
        TerrainLayerBase *(*findTerrainLayer)(const char *fileName);
        // BuildingObject::addToWorld:(template, building) -> creates the client-only interior layout objects of the template.  Default: nothing.
        void (*buildingAddInteriorLayout)(Object &building);
        // BuildingObject::getInteriorLayout: the InteriorLayoutReaderWriter the client building template keeps at +0x448 (an empty one when the template has no
        // layout file).  Default: NULL, logs UNIMPLEMENTED once.  Bound by src/client/game/snapshot/BuildingInteriorLayouts.
        const void *(*buildingGetInteriorLayout)(const Object &building);
        // TerrainObject::isPositionInMap (|x|, |z| inside half the map width and |y| inside the height range); only asked while a terrain is installed.
        bool (*terrainIsPositionValid)(const Vector &position);

        // ---- game network / controllers --------------------------------------------------------------------------------------------------
        // the sync stamp of the game connection (0 without a connection)
        uint32_t (*getSyncStamp)();
        // GameNetwork::send(ObjControllerMessage, reliable) when a connection exists; the message is built from the request.  Default: dropped.
        void (*sendControllerMessage)(const ControllerSendRequest &request, bool reliable);
        // the controller messages of the user interface / combat / fly text (0xcc, 0xee, 0x102, 0x103, 0x10c, 0x113, 0x140, 0x1bd, 0x1be, 0x1c2, 0x22b, 0x22c)
        void (*clientControllerMessage)(ClientController &controller, int message, const MessageQueue::Data *data);

        // outside buildings: TerrainObject::getHeightAt / getWaterHeight or the active collision floor of the creature.  Returns what the
        // original returns (false: no terrain / the creature is inside a building).  Default: false.
        bool (*getCreatureGroundInfo)(const CreatureObject &creature, CreatureGroundInfo &out);
        // improvement ([ClientImprovements] fastObjectWork; new code, no counterpart in the original): getCreatureGroundInfo with the creature controller's record of the terrain
        // chunk's last answer (TerrainObject::getHeightReusing: the same answers, the chunk's triangle search left out while the creature stands on the same x / z of the
        // same chunk geometry).  CreatureController::getGroundInfo calls it instead of getCreatureGroundInfo only with the switch on.  Default: NULL (not called).
        bool (*getCreatureGroundInfoReusing)(const CreatureObject &creature, CreatureGroundInfo &out, FastAlters::TerrainHeightReuse &reuse);

        // ---- moods / groups --------------------------------------------------------------------------------------------------------------
        // the animation mood name of a mood id (id 0 is the default name); false when the id is unknown.  Default: false.
        bool (*getMoodAnimationName)(uint8_t mood, std::string &name);
        // *(short *)(groupObject + 0x328): the level of a group object (GroupObject is not part of this package).  Default: logs UNIMPLEMENTED once and
        // returns false (the creature's own level is used).
        bool (*getGroupLevel)(const Object &group, int &level);
        // ConfigClientGame "ClientGame" / "enablePostIncapDeathPostureChangeLockoutPeriod" (default false).  While it is
        // set, CreatureObject::setVisualPosture ignores a change from dead / incapacitated to any other posture.  Default: false (the config default).
        bool (*postIncapDeathPostureChangeLockout)();
        // ConfigClientGame "ClientGame" / "disableVehicleRiderCombatAnimationState" (default 1).  While it is set a rider of a creature
        // mount does not get the aimed ("combat") animation state (CreatureController::getLookAtTarget).  Default: true (the config default).
        bool (*disableVehicleRiderCombatAnimationState)();
        // ConfigClientGame "ClientGame" / "disableCreatureTurningAnimation" (also a DebugFlag; default 0).  While it is set the turn
        // direction of the skeletal appearance stays 0 (CreatureController::updateTurnState).  Default: false (the config default).
        bool (*disableCreatureTurningAnimation)();
        // ClientDataFile::hasWearables (the client data file of the shared template lists wearables): such a creature gets no default underwear objects
        // CreatureObject::updateDefaultClothing.  The ClientDataFile class is not part of this package.  Default: logs UNIMPLEMENTED once, returns false.
        bool (*clientDataHasWearables)(const ClientDataFile &clientData);

        // the creature messages of CreatureController::handleMessage
        // findClosestInRangeChair(cell id, position): the tangible object with a "foot" hardpoint closest to the position (within 2 metres), searched in the
        // world around the position (invalid cell id) or in the contents of the cell / container object.  Default: NULL, logs UNIMPLEMENTED once.
        Object *(*findClosestChair)(const NetworkId &cell, const Vector &position);
        // GamePlaybackScript::sitCreatureOnChair(creature, chair, 0).  Default: logs UNIMPLEMENTED once.
        void (*sitCreatureOnChair)(Object &creature, Object &chair);
        // GamePlaybackScript::standFromChair(creature): CreatureObject::setVisualPosture plays it when a creature whose chair animation flag (+0x8d9) is set
        // leaves the sitting posture.  Default: logs UNIMPLEMENTED once.
        void (*standFromChair)(Object &creature);
        // PlayerMusicManager::queueFlourish(creature, flourish id).  Default: logs UNIMPLEMENTED once.
        void (*queueFlourish)(Object &creature, int flourish);
        // CuiModifierManager::addModifier(id, duration) / removeModifier(id).  Default: log UNIMPLEMENTED once.
        void (*addModifier)(uint32_t modifierId, float duration);
        void (*removeModifier)(uint32_t modifierId);
        // operator new(0xa8) + ShadowBlobObject(radius): the blob shadow object of a creature, which the caller adds as a child object.
        // Default: NULL (no shadow), logs UNIMPLEMENTED once.
        Object *(*createShadowBlob)(float radius);

        // ---- performances ---------------------------------------------------------------------------------------------------------
        // CreatureObject::performanceTypeChanged: PlayerMusicManager::startPerformance (type > 0) / stopPerformance (type == 0).
        // Default: log UNIMPLEMENTED once.
        void (*startPerformance)(CreatureObject &musician);
        void (*stopPerformance)(CreatureObject &musician);
        // GameAnimationMessageCallback::animationMessageToClientEventCallback(creature, message name): the client events ("event_", "hpevent_", the "swing_" / "hit_"
        // effects of the weapon) an animation message of the creature's skeletal appearance triggers (registered).  Default: logs UNIMPLEMENTED once.
        void (*animationMessage)(Object &creature, const CrcString &messageName);

        // ---- the combat flow ------------------------------------------------------------------------------------------------------
        // StringId::localize + CuiSystemMessageManager::sendFakeSystemMessage(text, false): CreatureObject::setVisualPosture tells the player
        // "shared:player_stand" / "player_kneel" / "player_prone" (the binding localizes: the library runs without a LocalizationManager in tests).  Default: logs
        // UNIMPLEMENTED once, nothing is shown.
        void (*sendPostureMessage)(const StringId &message);
        // Audio::detachSound(object, fadeOutTime): CreatureObject::setVisualPosture stops the sounds attached to a creature that dies (posture 14).
        // Default: logs UNIMPLEMENTED once.
        void (*detachSounds)(Object &object, float fadeOutTime);

        // ---- groups ----------------------------------------------------------------------------------------------------------------
        // GroupManager's handler of the creature's group inviter variable: CreatureObject::groupInviterChanged calls it first (before the transceiver).
        // Only the local player's own variable matters.  Default: logs UNIMPLEMENTED once (no invitation window / auto rejection).
        void (*groupInviterChanged)(CreatureObject &creature);
    };

    Hooks &hooks();
    void resetHooks();
}

#endif
