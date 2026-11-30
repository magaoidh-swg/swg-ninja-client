// GroundSceneMessages.h -- the in-world game message dispatcher of the client (the part of GroundScene::receiveMessage that handles the object stream),
// retargeted onto REAL clientGame objects in the real sharedObject World.
//
#ifndef SWG_CLIENT_GAME_NETWORK_GROUNDSCENEMESSAGES_H
#define SWG_CLIENT_GAME_NETWORK_GROUNDSCENEMESSAGES_H

#include "BaselineMessages.h"
#include "GameMessages.h"
#include "ObjControllerMessages.h"
#include "Watcher.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

class ClientObject;
class NetworkId;
class Object;
class Vector;

// The seams of the object stream handlers: pieces of GroundScene::receiveMessage that call into packages this one does not own.  The defaults are the
// reconstructed real functions where they exist, otherwise "UNIMPLEMENTED" (logged once) and the most conservative result.
namespace GroundSceneExternals
{
    struct Hooks
    {
        // ObjectTemplateList::lookUp(crc).getString; NULL when the crc is not in the template list.  Default: ObjectTemplateList.
        const char *(*lookUpTemplateName)(uint32_t crc);
        // ObjectTemplate::createObject(name).  Default: ObjectTemplate::createObject.
        Object *(*createObject)(const char *templateName);
        // whether a real object world is set up at all (ObjectTemplateList installed).  Default: ObjectTemplateList::isInstalled.
        bool (*isRealWorldAvailable)();
        // TerrainObject::getInstance != NULL / ->isWithinTerrainBoundaries(position).  Default: no terrain.
        bool (*hasTerrain)();
        bool (*isWithinTerrainBoundaries)(const Vector &position);
        // WorldSnapshot::removeObject(id) (a client cached object is replaced by the server's).  Default: UNIMPLEMENTED
        void (*worldSnapshotRemoveObject)(int64_t id);
        // CollisionWorld::objectWarped(object) (the collision property is not reconstructed).  Default: UNIMPLEMENTED when the object has one.
        void (*collisionWorldObjectWarped)(Object &object);
        // ship objects: Game::getPlayerPilotedShip (ShipObject is a class of another library).  Default: false.
        bool (*isPlayerPilotedShip)(const Object &object);
        // the ship parts of the handlers (ShipObject is a class of another library; bound by SpaceLiveBindings, src/client/game/core)
        //   shipCreated, after beginBaselines of a NEW object that is a ShipObject (Object vtable +0x78): unless it is the ship the
        //                                        player is in (Game::getPlayerContainingShip), a ship of a player controlled template (dynamic_cast<SharedShipObjectTemplate>
        //                                        of +0x10, getPlayerControlled) or a create with the hyperspace byte enters by hyperspace (ShipObject)
        //   shipLeaveByHyperspace, SceneDestroyObject with the hyperspace byte: ShipObject::onLeaveByHyperspace
        //   shipSetKillableByDestructionSequence, a ship in its destruction sequence (condition bit 17): ShipObject(true)
        // Defaults: UNIMPLEMENTED (logged once), nothing done.
        void (*shipCreated)(Object &ship, bool hyperspace);
        void (*shipLeaveByHyperspace)(Object &ship);
        void (*shipSetKillableByDestructionSequence)(Object &ship, bool killable);
        // CreatureObject mount / ship station handling of UpdateContainmentMessage and of SceneDestroyObject.  Default
        // UNIMPLEMENTED (CreatureObject is a class of another library).
        void (*creatureContainmentUpdate)(Object &creature, const NetworkId &newContainer);
        bool (*isMountForThisClientPlayer)(const Object &creature);
        // CellObject::setAccessAllowed (UpdateCellPermissionMessage) and "is this a CellObject" (dynamic_cast typeinfo).
        void (*cellSetAccessAllowed)(Object &cell, bool allowed);
        bool (*isCellObject)(const Object &object);
        // ObjectAttributeManager's Listener: the original GameNetwork emits every received message by name through MessageDispatch and the
        // listener of "AttributeListMessage" stores the list (updateAttributes).  Default: nothing (no receiver installed).  Bound by SetupClientGame.
        void (*attributeListReceived)(const AttributeListMessage &message);
    };
    Hooks &hooks();
    void resetHooks();
    void unimplemented(const char *what);
}

// The replay / diagnostic record of one object of the stream.
struct WorldObjectRecord
{
    int64_t id = 0;
    uint32_t templateCrc = 0;
    std::string templateName;       // SceneCreateObjectByName only
    NetTransform transform;          // world transform, or cell-local when `parentId` is a cell
    bool transformFromQuantized = false; // last update came from UpdateTransform (int16 position)
    int8_t direction = 0;            // last quantised heading byte of UpdateTransform
    int8_t speed = 0;
    int32_t transformSequence = 0;
    int64_t parentId = 0;            // containment parent (UpdateContainment) or cell (WithParent)
    int32_t containmentSlot = -1;
    bool created = false;
    bool baselinesComplete = false;  // SceneEndBaselines received
    uint32_t tag = 0;                // object type tag of the first baseline ('CREO', 'TANO', ...)
    std::map<uint8_t, std::shared_ptr<ParsedBaseline>> baselines; // package id -> parsed package
    uint32_t baselinePackages = 0;
    uint32_t deltasApplied = 0;
    uint32_t pvpFlags = 0, pvpFactionCrc = 0;
    std::vector<AttributeEntry> attributes;
    uint8_t posture = 0;             // CREO3 posture (baseline + delta + controller 0x131)
    std::u16string name;             // custom name from the shared package, if any
    bool allowedInCell = true;       // UpdateCellPermissionMessage
    Object *object = nullptr;        // the real object, when the real object world is available and the template could be created
};

struct WorldMessageStats
{
    uint64_t handled = 0;
    uint64_t parseErrors = 0;     // ReadException or unknown package/controller data that failed to parse
    uint64_t leftoverMessages = 0; // messages that left unread bytes behind
    uint64_t leftoverBytes = 0;
    uint64_t unimplementedPackages = 0; // baseline/delta packages without a parser (still stored as raw count)
};

class GroundSceneMessages
{
public:
    GroundSceneMessages();
    ~GroundSceneMessages();

    enum class Result { Handled, Unimplemented, ParseError, Malformed };
    // A message type the world store does not decode itself, decoded by the client layer that owns its receiver (the original GameNetwork emits each
    // received message by name through MessageDispatch and the receiving manager decodes it, e.g. PlanetMapManagerClient's Listener for
    // GetMapLocationsResponseMessage).  Registered process-wide (SetupClientGame); every GroundSceneMessages created afterwards dispatches it with the same
    // parse-error / leftover-byte accounting as its own types.
    typedef std::function<void(Archive::ReadIterator &)> ExternalHandler;
    static void addExternalHandler(const char *name, const ExternalHandler &handler);
    static void clearExternalHandlers();
    // The names of the message types this dispatcher handles (its own and the external ones registered when it was built): what the MessageDispatch router
    // (GameMessageRouter) connects to.  Sorted, no duplicates.
    std::vector<std::string> handledNames() const;
    // the handled names whose entry only parses and counts the message (regNoop, not replaced by an external handler): the store keeps no state for them (audit)
    std::vector<std::string> parseOnlyNames() const;
    // Feed one application message (u16 count, u32 type, ...). Never throws.
    Result handleMessage(const uint8_t *data, size_t size);

    // ---- object records ----
    const WorldObjectRecord *find(int64_t id) const;
    size_t objectCount() const { return m_objects.size(); }
    const std::unordered_map<int64_t, WorldObjectRecord> &objects() const { return m_objects; }
    int64_t playerId() const { return m_playerId; }              // object id from CmdStartScene
    const WorldObjectRecord *player() const { return find(m_playerId); }
    bool hasStartScene() const { return m_haveScene; }
    const std::string &sceneName() const { return m_sceneName; }
    NetworkVector startPosition() const { return m_startPosition; }

    // ---- real objects ----
    // The real object of an id (NULL when none was created); real objects die through SceneDestroyObject (kill + alter) or with the dispatcher.
    Object *realObject(int64_t id) const;
    size_t realObjectCount() const { return m_realObjects.size(); }
    // number of real objects created by their C++ class name (typeid), for the tests
    const std::map<std::string, uint64_t> &createdPerClass() const { return m_createdPerClass; }
    // the ids queued for destruction by a create (GroundScene::m_destroyObjectSet, +0xd8)
    size_t destroyQueueSize() const { return m_destroyObjectSet.size(); }
    uint64_t realCreatedCount() const { return m_realCreated; }
    uint64_t realNotCreatedCount() const { return m_realNotCreated; }       // template known but no object (class of another library)
    uint64_t templateNotFoundCount() const { return m_templateNotFound; }  // SceneCreateObjectByCrc crc not in the template list
    uint64_t realWorldAddedCount() const { return m_realAddedToWorld; }    // objects that handleEndBaselines added to the World
    uint64_t realReplacedCount() const { return m_realReplaced; }          // creates for an existing object: placed again, no new object

    // The client is authoritative for its own movement: it applies the DataTransform it sends to the player object (the server
    // only sends UpdateTransform for OTHER objects and a DataTransform when it teleports us).
    void noteLocalMovement(const NetTransform &transform, uint32_t counter);

    // ---- statistics ----
    const std::map<std::string, WorldMessageStats> &stats() const { return m_stats; }
    const std::map<uint32_t, uint64_t> &unimplementedTypes() const { return m_unimplemented; } // type CRC -> count
    const std::map<int32_t, uint64_t> &controllerCounts() const { return m_controllerCounts; }
    const std::map<int32_t, uint64_t> &unknownControllerCounts() const { return m_unknownControllers; }
    // Short descriptions (type tag / package / size only, never contents) of the first parse problems, for test output.
    const std::vector<std::string> &problems() const { return m_problems; }
    // census of applied delta operands, key "TAG#package:operandIndex"
    const std::map<std::string, uint64_t> &deltaOperands() const { return m_deltaOperands; }
    uint64_t createdCount() const { return m_created; }
    uint64_t destroyedCount() const { return m_destroyed; }
    uint64_t endBaselinesCount() const { return m_endBaselines; }
    uint64_t baselinesForUnknownObject() const { return m_baselinesNoObject; } // baseline arrived before SceneCreate*
    uint64_t endBaselinesForUnknownObject() const { return m_endBaselinesNoObject; }
    uint64_t transformsForUnknownObject() const { return m_transformsNoObject; }
    // Observers
    std::function<void(const ChatSystemMessage &)> onChatSystemMessage;
    std::function<void(const SpatialChatData &, int64_t actor)> onSpatialChat;
    std::function<void(const WorldObjectRecord &)> onObjectCreated;
    std::function<void(const WorldObjectRecord &)> onBaselinesComplete;

private:
    typedef std::function<Result(Archive::ReadIterator &)> Handler;
    struct Entry
    {
        std::string name;
        Handler handler;
        bool noop = false;      // a regNoop entry (parsed, no state): an external handler of the same type replaces it
    };
    template <typename Msg>
    void reg(const char *name, void (GroundSceneMessages::*fn)(const Msg &));
    template <typename Msg>
    void regNoop(const char *name); // parsed and counted, no world state
    void registerAll();
    WorldObjectRecord &touch(int64_t id);
    void applyBaseline(WorldObjectRecord &o, const BaselinesMessage &m);
    void applyDelta(WorldObjectRecord &o, const DeltasMessage &m);
    void applyController(const ObjControllerMessage &m);

    void onCreateByCrc(const SceneCreateObjectByCrc &m);
    void onCreateByName(const SceneCreateObjectByName &m);
    void onEndBaselines(const SceneEndBaselines &m);
    void onDestroy(const SceneDestroyObject &m);
    void onBaselines(const BaselinesMessage &m);
    void onDeltas(const DeltasMessage &m);
    void onContainment(const UpdateContainmentMessage &m);
    void onTransform(const UpdateTransformMessage &m);
    void onTransformWithParent(const UpdateTransformWithParentMessage &m);
    void onPvp(const UpdatePvpStatusMessage &m);
    void onCellPermission(const UpdateCellPermissionMessage &m);
    void onAttributes(const AttributeListMessage &m);
    void onController(const ObjControllerMessage &m);
    void onStartScene(const CmdStartScene &m);
    void onChatSystem(const ChatSystemMessage &m);

    // the real object parts of the handlers
    void createRealObject(WorldObjectRecord &record, const char *templateName, const NetTransform &transform, bool hyperspace);
    void handleEndBaselines(ClientObject &object);
    void destroyRealObject(int64_t id, bool hyperspace);
    void updateRealContainment(int64_t id, int64_t containerId, int32_t slotArrangement);
    void forgetRealObject(Object *object);

    std::unordered_map<uint32_t, Entry> m_handlers;
    std::unordered_map<int64_t, WorldObjectRecord> m_objects;
    std::map<std::string, WorldMessageStats> m_stats;
    std::map<uint32_t, uint64_t> m_unimplemented;
    std::map<int32_t, uint64_t> m_controllerCounts, m_unknownControllers;
    uint64_t m_created = 0, m_destroyed = 0, m_endBaselines = 0, m_baselinesNoObject = 0, m_endBaselinesNoObject = 0, m_transformsNoObject = 0;
    int64_t m_playerId = 0;
    bool m_haveScene = false;
    std::string m_sceneName;
    NetworkVector m_startPosition;
    std::vector<std::string> m_problems;
    std::map<std::string, uint64_t> m_deltaOperands;
    void problem(const std::string &text) { if (m_problems.size() < 40) m_problems.push_back(text); }
    WorldMessageStats *m_currentStats = nullptr;

    // ours: watched, not raw: the scene deletes these objects at a disconnect while the store lives on until the next connection server session
    // (with raw pointers, switching galaxies deleted them a second time)
    std::map<int64_t, Watcher<Object> > m_realObjects;
    std::map<std::string, uint64_t> m_createdPerClass;
    std::set<int64_t> m_destroyObjectSet;   // GroundScene +0xd8
    uint64_t m_realCreated = 0, m_realNotCreated = 0, m_templateNotFound = 0, m_realAddedToWorld = 0, m_realReplaced = 0;
};

// Pure helpers used by the replay test.
const char *postureName(uint8_t posture);

#endif
