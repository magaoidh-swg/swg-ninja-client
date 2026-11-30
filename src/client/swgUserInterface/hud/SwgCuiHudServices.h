// SwgCuiHudServices.h -- the seam between the ground HUD screens (SwgCuiHud, SwgCuiHudGround, SwgCuiStatusGround, SwgCuiMfdStatus) and the game: the objects the HUD
// shows (creature attributes, names, postures), the picking and projection of the 3D world, the cursor and the preferences.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_HUD_SWGCUIHUDSERVICES_H
#define SWG_CLIENT_SWGUSERINTERFACE_HUD_SWGCUIHUDSERVICES_H

#include "NetworkId.h"
#include "UIString.h"
#include "UITypes.h"

#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <vector>

class UIBaseObject;
class UIWidget;

namespace SwgCuiHudServices
{
    static const int kNumAttributes = 9;           // health, strength, constitution, action, quickness, stamina, mind, focus, willpower
    static const uint32_t kCreatureObjectType = 0x53434f54u;      // 'SCOT'  (Object::getObjectType)
    static const int kNumStates = 34;              // loops the state ids 0 .. 0x21

    // What SwgCuiStatusGround reads from its target object.
    struct TargetInfo
    {
        TargetInfo()
            : exists(false), objectType(0), isCreature(false), isTangible(false), isThePlayer(false), isPlayerControlled(false), posture(0), hasPlayerObject(false),
              forcePower(0), maxForcePower(0), hitPoints(0), maxHitPoints(0), onVehicle(false), isVehicle(false), pvpFlags(0), hasDifficultyColor(false), distanceToPlayer(0.0f), hasPosition(false), x(0.0f), z(0.0f),
              playerX(0.0f), playerZ(0.0f), playerForwardX(0.0f), playerForwardZ(1.0f)
        {
            for (int i = 0; i < kNumAttributes; ++i)
                attributes[i] = maxAttributes[i] = wounds[i] = 0;
        }
        bool exists;                         // CachedNetworkId::getObject != 0
        uint32_t objectType;                 // Object::getObjectType
        bool isCreature;                     // objectType == 'SCOT'
        bool isTangible;                     // dynamic_cast<TangibleObject *>
        bool isThePlayer;                    // object == Game::getPlayer
        bool isPlayerControlled;             // TangibleObject::isPlayer (the creature is a player character)
        int attributes[kNumAttributes];      // CreatureObject attribute vector (+0x410)
        int maxAttributes[kNumAttributes];   // (+0x448)
        int wounds[kNumAttributes];          // (+0x4b8)
        int posture;                         // CreatureObject +0x3d4 (visual posture)
        bool hasPlayerObject;                // CreatureObject::getPlayerObject != 0
        int forcePower;                      // PlayerObject +0x380 (the value the Force bar shows)
        int maxForcePower;                   // PlayerObject +0x36c (the bar is shown while it is > 0)
        // the single bar of a non-creature or of a vehicle (a creature of game object type 0x10000): a ship's chassis values (vtable +0x78 asShipObject,
        // converted through __ftol), else hitPoints = TangibleObject::getMaxHitPoints - getDamageTaken and maxHitPoints = getMaxHitPoints
        int hitPoints;
        int maxHitPoints;
        std::set<int> activeStates;          // CreatureObject::hasState for 0 .. 33
        bool onVehicle;                      // CreatureObject (the mounted creature) != 0 and its game object type is a vehicle (0x10000)
        bool isVehicle;                      // ClientObject::getGameObjectType isTypeOf 0x10000 (sends such a target to updateNonCreature)
        uint32_t pvpFlags;                   // Object vtable +0xa0 (CreatureObject::getPvpFlags): bit 3 = "tef"
        bool hasDifficultyColor;             // CuiCombatManager (the con colour of the creature for the player)
        UIColor difficultyColor;
        float distanceToPlayer;              // metres between the target and the player
        bool hasPosition;
        float x, z;                          // the target's world position (the direction arrow)
        float playerX, playerZ;              // the viewer's (Game::getCamera) world position: Transform +0xc / +0x2c
        float playerForwardX, playerForwardZ;     // the viewer's frame K vector (Transform +0x8 / +0x28)
        UIString name;                       // ClientObject::getLocalizedName
    };

    // A rectangle in screen pixels in the order the original stores it: [0] left, [1] top, [2] right, [3] bottom.
    struct ScreenRect
    {
        ScreenRect() : left(0), top(0), right(0), bottom(0) {}
        ScreenRect(int l, int t, int r, int b) : left(l), top(t), right(r), bottom(b) {}
        int left, top, right, bottom;
    };

    // A mission critical object of the player: every entry of the set (the first id of the pair, node +0x18); exists = the object resolves
    // (CachedNetworkId::getObject and its vtable +0x44 object are set); gameColorIndex = CuiGameColorManager(creature, 1) when that object
    // is a creature (vtable +0x6c), else 12
    struct TaggedObject
    {
        TaggedObject() : exists(false), gameColorIndex(12) {}
        NetworkId id;
        bool exists;
        int gameColorIndex;
    };

    struct Services
    {
        // ---- time and the game -------------------------------------------------------------------------------------------------------------------
        std::function<float()> getElapsedTime;                              // Game::getElapsedTime
        std::function<NetworkId()> getPlayerId;                             // Game::getPlayer() -> Object::getNetworkId (invalid when there is no player)
        std::function<bool()> isSpace;                                      // Game::isSpace
        // what the status panel's MFD update handler (SwgCuiStatusGround) asks of the game -
        std::function<std::string()> getSceneId;                            // the scene id string (Game::getSceneId): "tatooine", "naboo" ...
        std::function<bool(float &x, float &y, float &z)> getPlayerPosition;     // Game::getPlayer -> Object::findPosition_w; false without a player
        // Game::getCamera -> the object's transform: position x / z (+0xc / +0x2c) and the frame K vector x / z (+0x8 / +0x28); false without a camera
        std::function<bool(float &x, float &z, float &forwardX, float &forwardZ)> getViewerFrame;
        std::function<UIString(const std::string &scene)> getPlanetName;    // StringId("planet_n", scene).localize (the string "planet_n" is)
        // ---- objects ------------------------------------------------------------------------------------------------------------------------------
        std::function<bool(const NetworkId &id, TargetInfo &out)> describeTarget;                       // CachedNetworkId::getObject + the getters above
        std::function<UIString(int attribute)> attributeName;                // StringId("att_n", key).localize (Attributes::getAttributeName)
        std::function<UIString(int attribute)> attributeDescription;         // StringId("att_d", key).localize
        std::function<UIString(int posture)> postureTooltip;                 // the posture description StringId
        std::function<UIString(const std::string &key, bool description)> stateText;     // StringId("state_n" / "state_d", key).localize
        std::function<std::string(int posture)> postureKey;                  // Postures::getPostureName
        std::function<std::string(int state)> stateKey;                      // States::getStateName
        std::function<std::string(int posture)> postureIconPath;             // ConfigClientUserInterface + '.' + the posture name
        std::function<std::string(const std::string &key)> stateIconPath;    // ConfigClientUserInterface + '.' + the state name
        // UIImage::SetStyle(UIManager::GetObjectFromPath(path, TUIImageStyle)); a missing style leaves the default style.  For a state icon
        // the original also tints the icon with the style's "Color" property (through SetColor): the hook applies that tint too.
        std::function<void(UIWidget &icon, const std::string &stylePath)> setIconStyle;
        // ---- picking and projection (SwgCuiHud) -----------------------------------------------------------------------------------------------------
        // the object under the screen point (Null when there is none / it cannot be selected)
        std::function<NetworkId(const UIPoint &screenPoint, const NetworkId &player)> pickObject;
        // the object's bounding box projected to the screen (false: not visible)
        std::function<bool(const NetworkId &id, ScreenRect &rect)> projectObjectBounds;
        // the screen position of the object's centre
        std::function<bool(const NetworkId &id, UIPoint &position)> projectObjectCenter;
        // the selection boxes
        // runs updateObjectTags only while TerrainObject::getInstance is set
        std::function<bool()> hasTerrain;
        // the HUD's space mode: a space scene (Game::isSpace), or the player sits in a ship while the ground scene's type
        // is neither 3 nor 5.  The mission critical objects and the group's ships get boxes only in this mode; the two target boxes only outside it.
        std::function<bool()> isShipMode;
        // the ShipObject that contains the player; invalid when there is none (no mission / group ship boxes then)
        std::function<NetworkId(const NetworkId &player)> getPlayerShip;
        // CreatureObject::m_missionCriticalObjects (+0x6f4, the std::set at +0x700) in set order (see TaggedObject)
        std::function<void(const NetworkId &player, std::vector<TaggedObject> &objects)> getMissionCriticalObjects;
        // the camera (Game) is a CockpitCamera in its cockpit view: the player's own ship gets no group box then
        std::function<bool()> isCockpitView;
        // the player's group (CreatureObject +0x7b8; false: none): the ship of every member in the GroupObject member order (+0x2b8, stride 0x18; GroupObject
        // member -> ship id; invalid when the ship does not resolve to a ShipObject (vtable +0x40 -> +0x74)) and the ship of the leader (the first member)
        std::function<bool(const NetworkId &player, std::vector<NetworkId> &memberShips, NetworkId &leaderShip)> getGroupMemberShips;
        // the two targets, each invalid when it is unset or does not resolve to an object
        std::function<NetworkId(const NetworkId &player)> getLookAtTarget;        // CreatureObject::getLookAtTarget (+0x598, written by setLookAtTarget)
        std::function<NetworkId(const NetworkId &player)> getFirstDefender;       // the first entry of TangibleObject::m_defenders (+0x2f0, vector begin +0x2fc)
        // the action routes of SwgCuiHudAction
        // the object an action's parameter names (a network id, "@<unique id>" or the start of a name near the player), else
        // with useLookAtTarget the player's look-at target; invalid when there is none
        std::function<NetworkId(const UIString &params, bool useLookAtTarget)> findActionObject;
        // the "examine" route: opens WS_Examine on the object; false when the object or the window is missing
        std::function<bool(const NetworkId &id)> examineObject;
        // the cursor over the hovered object -
        // UIManager::GetObjectFromPath(path, TUICursor): the cursor object, null when the skin has none
        std::function<UIBaseObject *(const std::string &path)> findCursor;
        // CuiObjectTextManager::setNameRender(object, true, 0 or 2.0 s for the game object type 0x200b, 1.0, false): the hovered object's name tag
        std::function<void(const NetworkId &id)> showHoveredObjectName;
        // switches on the name tag of the first defender and of the look-at target: CuiObjectTextManager::setNameRender(object, true, 0.0, 1.0, false), and
        // limits the tag to the top of the object's selection box: CuiObjectTextManager::setObjectHeadPointMaxY(id, the box's top)
        std::function<void(const NetworkId &id)> showTargetObjectName;
        std::function<void(const NetworkId &id, int top)> setObjectHeadPointMaxY;
        // the cursor of the object's default radial action (CuiRadialMenuManager::findDefaultAction -> the table); null when it has none
        std::function<UIBaseObject *(const NetworkId &id)> getObjectCursor;
        // ---- cursor and mouse --------------------------------------------------------------------------------------------------------------------
        std::function<void(const std::string &cursorPath)> setReticleCursor;      // UIManager ("/styles.cursors.reticle.default")
        std::function<UIPoint()> getMouseLocation;                                // UIManager::GetLastMouseCoordinates
        std::function<float()> getTargetingRange;
        std::function<float()> getMouseDragThreshold;                             // UIManager +0x48 (the movement that cancels a pending radial menu)
        std::function<bool()> isReticleSuppressed;                                // inverted: UIManager byte +0x5c or CuiIoWin
        std::function<UIColor(int index)> getGameColor;                           // CuiGameColorManager (11: target, 12: the other boxes, 2 / 3: a group member's / the leader's ship)
        std::function<std::string()> getSettingsPath;                             // login id / cluster / player name from Game::getPlayerPath
        std::function<void(const NetworkId &player, const NetworkId &target)> setIntendedTarget;   // CreatureObject::setLookAtTarget (+0x588 / +0x598)
        std::function<bool()> getHudDisabled;                                     // ConfigClientGame ("ClientGame" / "hudDisabled", default false)
        // ---- preferences -------------------------------------------------------------------------------------------------------------------------
        std::function<bool()> getModalChat;                                       // CuiPreferences (the modal chat preference of the scene type)
        std::function<bool()> getTargetNothingUntargets;                             // CuiPreferences: a click on nothing clears the target
        // CuiPreferences: the byte while the scene type is not 1, else false; true selects the tab targeting
        std::function<bool()> getShowPlayerNames;
        // the settings the HUD saves when it goes away
        // SwgCuiHud::performDeactivate: CuiSettings::save, CurrentUserOptionManager::save and LocalMachineOptionManager::save (in that order)
        std::function<void()> saveUserSettings;
        // the drag and drop onto the world (OnMessage: DragOver / DragEnd fill the CuiDragInfo at +0x1a8 from the dragged object)
        // a game object may be dropped on the hovered object when CuiDragManager::isDropOk (no slot name) agrees; a command / macro drag info that
        // has a command value and whose command string starts with "/ui action chatTab " (a chat tab dragged out of its window) may be dropped anywhere.  True sets the
        // HUD page's DropFlagOk (the page's IsDropOk, UIWidget slot 53).  Unset: nothing may be dropped (and the first use is reported).
        std::function<bool(const UIWidget &dragObject, const NetworkId &hovered)> isWorldDropOk;
        // the drop -- the game object onto the hovered object (CuiDragManager::handleDrop, no slot name), or (with a window manager) the chat tab into a
        // new chat window at `dropPoint` (the pick point +0x19c / +0x1a0 plus the drag echo offset, UIManager; > SwgCuiChatWindow with the
        // drag info's command value as the tab id); the drag info is cleared afterwards
        std::function<void(const UIWidget &dragObject, const NetworkId &hovered, const UIPoint &dropPoint, bool haveWindowManager)> dropOnWorld;
        // the chat tab branch of the drop (bound by SwgCuiChatWindowBindings, chat/screens)
        // the drag info test of the branch (CuiDragInfo: a command / macro type, a command value, the command string starts with "/ui action chatTab "); `tabId`
        // receives the command value (__ftol)
        std::function<bool(const UIWidget &dragObject, int &tabId)> readChatTabDrag;
        // SwgCuiHudWindowManager -> SwgCuiChatWindow: the chat window holding the tab moves it into a new window at the point
        std::function<void(const UIPoint &dropPoint, int tabId)> dropChatTabIntoWorld;
    };

    Services &services();
    void reset();
    // logs "UNIMPLEMENTED: <what>" once per distinct text
    void unimplemented(const char *what);
    unsigned int unimplementedCount();
    void resetUnimplementedLog();

    // Attributes::getAttributeName / Description: the StringId keys of the nine attributes (tables "att_n" and "att_d")
    const char *attributeKey(int attribute);
}

#endif
