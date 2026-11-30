// CuiRadialMenuManager.h -- the object context menu: asks the server which actions an object offers, merges the answer with the client's own entries, shows
// the result as a radial (or popup) menu and carries out / forwards the selection.
//
//   updateCache findOrRequestCache ObjectMenuRequestData constructor isInUsableRange canPickUp
//   canBeManipulated manager (vector of predicates) install remove update
//   createMenu setupCombatMenu populateMenu performDefaultAction findDefaultAction
//   handleObjectMenuRequestMessage mergeWithServerData onHideRadialMenu onHidePopupMenu OnPopupMenuSelection
//   performMenuAction clear setRadial setPopup updateRanges updateRanges(helper, object)
//   waitForServerNotifyState touchCache setObjectMenuDirty performDefaultDoubleClickAction
//
// Everything the manager asks of classes outside this library (CuiInventoryManager, the group / conversation / crafting / mission managers, the object
// classes' predicates ...) goes through Host / ObjectFacts / PlayerFacts below; each member names the original function it stands for.  A hook that is not
// installed is reported once through CuiMediatorHost::reportUnimplemented and behaves as "no / nothing".
#ifndef SWG_CLIENT_HUD_CUIRADIALMENUMANAGER_H
#define SWG_CLIENT_HUD_CUIRADIALMENUMANAGER_H

#include "CuiMenuInfoHelper.h"
#include "NetworkId.h"
#include "UITypes.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

class Object;
class UIPopupMenu;
class UIRadialMenu;
class UIWidget;
class ObjectMenuData;

class CuiRadialMenuManager
{
public:
    typedef std::vector<ObjectMenuRequestData> ObjectMenuRequestDataVector;

    // Everything populateMenu / performDefaultDoubleClickAction read about the TARGET object.  The original reads these through the object
    // vtables and managers outside this library; the comments give the callee.  All fields are false / 0 by default.
    struct ObjectFacts
    {
        ObjectFacts()
            : isClientObject(false), hasTangible(false), isIntangible(false), hasCreature(false), isMission(false), isWaypoint(false), gameObjectType(0),
              condition(0), count(0), attackable(false), playerOrAttackerFlagged(false), dead(false), incapacitated(false), nestedInventory(false),
              nestedEquipped(false), hasVolumeContainer(false), hasContainedBy(false), containedByHasCell(false), objectType(0), resourceQuantity(0),
              hasArrangements(false), canPotentiallyEquip(false), itemIsEquipped(false), canSitOn(false), playerClosestChairIsThis(false),
              nestedInPlayerBank(false), playerInInteriorCell(false), playerHasGroup(false), creatureInPlayersGroup(false), imageDesignSkillMods(false),
              groupExists(false), groupInviterIsThis(false), groupHasCreature(false), playerIsGroupLeader(false), autoFollowTargetIsThis(false),
              combatTargetIsThis(false), shareGroupForFollow(false), waypointActive(false), waypointPoiOrGroup(false),
              waypointOnCurrentPlanet(false), missionIsDuty(false), missionIsSpaceMission(false), missionHasVisibleWaypoint(false), missionWaypointActive(false), droidProgrammable(false),
              isEnemy(false), creatureMasterIsPlayer(false), creatureRiderIsPlayer(false), clientObjectField280(0), shipInControlDevice()
        {
        }
        bool isClientObject;            // Object::asClientObject() != 0 (vtable +0x40)
        bool hasTangible;               // ClientObject::asTangibleObject() (vtable +0x6c)
        bool isIntangible;              // dynamic_cast<IntangibleObject *>
        bool hasCreature;               // TangibleObject::asCreatureObject() (vtable +0x5c)
        bool isMission;                 // dynamic_cast<ClientMissionObject *>
        bool isWaypoint;                // dynamic_cast<ClientWaypointObject *>
        int gameObjectType;             // ClientObject::getGameObjectType (0 without a client object)
        uint32_t condition;             // TangibleObject::getCondition (+0x38c): bit 1 vendor, bit 3 conversable, bit 6, bit 12 mount
        int count;                      // TangibleObject::getCount (+0x378) / IntangibleObject::getCount (+0x294)
        bool attackable;                // TangibleObject::isAttackable
        bool playerOrAttackerFlagged;   // TangibleObject::isPlayerOrAttackerFlagged (of the creature for the creature branch)
        bool dead;                      // CreatureObject::isDead
        bool incapacitated;             // CreatureObject::isIncapacitated
        bool nestedInventory;           // CuiInventoryManager::isNestedInventory
        bool nestedEquipped;            // CuiInventoryManager::isNestedEquipped
        bool hasVolumeContainer;        // ContainerInterface::getVolumeContainer
        bool hasContainedBy;            // ContainerInterface::getContainedByObject != 0
        bool containedByHasCell;        // Object::getCellProperty of that object != 0
        uint32_t objectType;            // Object::getObjectType ('RCCT' = 0x52434354 resource container)
        int resourceQuantity;           // ResourceContainerObject::getQuantity
        bool hasArrangements;           // ContainerInterface::getSlottedContainmentProperty and getNumberOfArrangements > 0
        bool canPotentiallyEquip;       // CuiInventoryManager::canPotentiallyEquip(tangible, player)
        bool itemIsEquipped;            // CuiInventoryManager::itemIsEquipped(tangible, player)
        bool canSitOn;                  // TangibleObject
        bool playerClosestChairIsThis;  // CreatureObject (player) == this object
        bool nestedInPlayerBank;        // CuiInventoryManager::isNestedInContainer(tangible, player bank, 0) (false without a bank)
        bool playerInInteriorCell;      // Object::getParentCell (player) is neither 0 nor CellProperty::getWorldCellProperty
        // creature branch
        bool playerHasGroup;            // the player's group id is valid (+0x7b8)
        bool creatureInPlayersGroup;    // creature group == player group
        bool imageDesignSkillMods;      // ClientImageDesignerManager::getSkillModsForDesigner(player): any of the four values > 0
        bool groupExists;               // the player's CachedNetworkId group resolves to a GroupObject
        bool groupInviterIsThis;        // player->groupInviter (+0x7f0) == creature id
        bool groupHasCreature;          // GroupObject::findMember(creature id) found it
        bool playerIsGroupLeader;       // GroupObject::findMember(player id, isLeader) leader flag
        bool autoFollowTargetIsThis;    // PlayerCreatureController::getAutoFollowTarget == creature
        bool combatTargetIsThis;        // the player's current combat target (+0x2fc) resolves to this creature
        bool shareGroupForFollow;       // both group ids valid and equal
        // waypoint / mission
        bool waypointActive;            // ClientWaypointObject +0x2ac
        bool waypointPoiOrGroup;        // ClientWaypointObject flags (+0x3c0) & 3
        bool waypointOnCurrentPlanet;   // the waypoint's planet name == Game::getNonInstanceSceneId
        bool missionIsDuty;             // ClientMissionObject
        bool missionIsSpaceMission;     // ClientMissionObject
        bool missionHasVisibleWaypoint; // the first contained ClientWaypointObject whose colour is not Invisible and whose planet name is not empty exists
        bool missionWaypointActive;     // that waypoint's +0x2ac
        bool droidProgrammable;         // DroidProgramSizeManager::isDroidProgrammable
        // double click
        bool isEnemy;                   // CreatureObject
        bool creatureMasterIsPlayer;    // creature->getMasterId (+0x890) == the player id
        bool creatureRiderIsPlayer;     // creature->getRider() == the player
        int clientObjectField280;       // ClientObject +0x280, the third argument
        NetworkId shipInControlDevice;  // the first ShipObject (vtable +0x74) in the container of a ship control device; invalid when none
    };

    // The player (Game::getPlayerCreature)
    struct PlayerFacts
    {
        PlayerFacts() : exists(false), incapacitated(false), dead(false), inCombat(false), mountedOrRiding(false) {}
        bool exists;
        bool incapacitated;
        bool dead;
        bool inCombat;                  // CreatureObject::hasState(1)
        bool mountedOrRiding;
        NetworkId networkId;
    };

    // The actions performMenuAction forwards: the classes behind them belong to other packages.
    struct Actions
    {
        std::function<bool(int type, const NetworkId &target, int param)> executeMenuCommand;       // Cui::MenuInfoTypes::executeCommandForMenu (data driven client commands)
        std::function<void(const NetworkId &target, int responseIndex)> conversationRespond;        // CuiConversationManager::respond (CONVERSE_RESPONSE)
        std::function<void(const NetworkId &target)> startCrafting;                                 // CuiCraftManager::startCrafting (CRAFT_START)
        std::function<void(const NetworkId &target)> craftHopperInput;                              // CuiCraftManager hopper + CuiInventoryManager::requestItemOpen
        std::function<void(const NetworkId &target)> missionSetTerminal;                            // CuiMissionManager::setTerminalId
        std::function<void(const NetworkId &target)> missionSetDetails;                             // CuiMissionManager::setDetails
        std::function<void(const NetworkId &target)> missionRemove;                                 // CuiMissionManager::removeMission
        std::function<void(const char *action, const UIString &parameters)> performAction;          // CuiActionManager::performAction
        std::function<UIString()> localizeWaypointName;                                             // CuiStringIds::waypoint_name.localize()
    };

    struct Host
    {
        std::function<float()> getElapsedTime;                  // Game::getElapsedTime
        std::function<float()> getFrameTime;                    // Clock::frameTime
        std::function<bool()> getSinglePlayer;
        std::function<Object *()> getPlayer;                    // Game::getPlayer
        std::function<PlayerFacts()> describePlayer;            // Game::getPlayerCreature and the predicates above
        std::function<void(const Object &, ObjectFacts &)> describeObject;     // see ObjectFacts
        // GameController::appendMessage(0x146, 0, MessageQueueObjectMenuRequest, SEND | RELIABLE | DEST_AUTH_SERVER) (false: the player has no controller)
        std::function<bool(const NetworkId &target, const NetworkId &requestor, const ObjectMenuRequestDataVector &data, uint8_t sequence)> sendObjectMenuRequest;
        // ObjectMenuSelectMessage, sent reliably through the GameNetwork
        std::function<void(const NetworkId &target, uint8_t selection)> sendObjectMenuSelect;
        std::function<bool(const NetworkId &id)> isWaypointId;           // Waypoint::getWaypointById(id).isValid
        std::function<const Object *(const Object &)> getTopmostContainer;   // ContainerInterface::getFirstParentInWorld
        std::function<void(UIWidget &widget, int direction, bool b)> pushContextWidget;   // UIManager::PushContextWidget
        std::function<void(UIWidget *keep)> popContextWidgets;           // UIManager::PopContextWidgets
        std::function<UIWidget *()> getTopContextWidget;                 // UIManager
        // the "out of range" system message: CuiStringVariablesManager::process (StringId) with the object's name and `label`, then
        // CuiSystemMessageManager::sendFakeSystemMessage
        std::function<void(const Object &target, const UIString &label)> reportOutOfRange;
        std::function<void(const UIString &text)> sendFakeSystemMessage;   // CuiSystemMessageManager::sendFakeSystemMessage
        std::function<bool(const NetworkId &id)> isFakeNetworkId;        // ClientObject::isFakeNetworkId
        std::function<NetworkId()> getPlayerPilotedShipId;               // Game::getPlayerPilotedShip (the ship's id, invalid when none)
        std::function<void()> playNegativeSound;                         // CuiSoundManager::play
        std::function<void()> playActionSound;                           // CuiSoundManager::play
        std::function<void(int x, int y)> warpCursor;                    // CuiIoWin::warpCursor
        std::function<UIString(int type, int gameObjectType)> getLocalizedLabel;     // CuiMenuInfoTypes::getLocalizedLabel
        std::function<bool()> getAllowTargetAnything;                    // CuiPreferences
        std::function<bool()> getAllowRadialMenuPickup;                  // ConfigClientUserInterface
        std::function<bool()> getTestImageDesignWithNpcs;                // ConfigClientUserInterface
        std::function<bool()> getTestGroupWithNpcs;                      // ConfigClientUserInterface
        std::function<int()> getCompositionWindowCount;                  // CuiPersistentMessageManager
        std::function<bool()> isAdmin;                                   // PlayerObject::isAdmin
        std::function<bool()> isSpace;                                   // Game::isSpace
        std::function<uint32_t()> getGameFeatureBits;
        std::function<bool()> getUiManagerCursorWarpFlag;                // UIManager byte +0xe8 (tested by onHideRadialMenu)
        std::function<bool()> isCrafting;                                // CuiCraftManager
        std::function<void(const char *commandName, const NetworkId &target)> enqueueCommand;   // ClientCommandQueue::enqueueCommand (crc of the name)
        Actions actions;
    };
    static Host &host();
    static void resetHost();

    // ---- the cache ----------------------------------------------------------------------------------------------------------------------------------
    struct CacheData
    {
        CacheData() : sequence(0), timestamp(0.0f), ok(false), responsePending(false), lastCounter(0), lastCondition(0) {}
        uint8_t sequence;                           // +0x18
        ObjectMenuRequestDataVector clientData;     // +0x1c
        ObjectMenuRequestDataVector combinedData;   // +0x28
        float timestamp;                            // +0x34
        bool ok;                                    // +0x38
        bool responsePending;                       // +0x39
        int lastCounter;                            // +0x3c
        int lastCondition;                          // +0x40
    };
    struct PendingResponse
    {
        NetworkId networkId;     // +0x08
        uint8_t sequence;        // +0x10
        float timestamp;         // +0x14
    };

    static const float CacheExpireSeconds;
    static const float ResponseTimeoutSeconds;
    static const float DoubleClickDebounceSeconds;

    static void updateCache(const NetworkId &id, int sequence, const ObjectMenuRequestDataVector &combinedData);
    // returns whether `combinedData` is final (the server answer is cached and fresh, or no server round trip is needed); sends a request otherwise
    static bool findOrRequestCache(const NetworkId &id, const ObjectMenuRequestDataVector &clientData, float expireSeconds, ObjectMenuRequestDataVector &combinedData, uint8_t &sequence);
    static const CacheData *findCache(const NetworkId &id);
    static const std::vector<PendingResponse> pendingResponses();

    // ---- the manager -----------------------------------------------------------------------------------------------------------------------------------
    static void install();
    static void remove();
    static bool isInstalled();
    static void update();
    static bool createMenu(Object &object, const UIPoint &pt, bool usePopup = false);
    static void performDefaultAction(Object &object, bool allowOpenOnly = false, int typeToUse = 0);
    static int findDefaultAction(Object &object);
    static bool performDefaultDoubleClickAction(Object &object);
    static void handleObjectMenuRequestMessage(const ObjectMenuData &msg);
    static void setObjectMenuDirty(const NetworkId &id);
    static void touchCache(const NetworkId &id);
    static bool updateRanges();
    static bool updateRanges(CuiMenuInfoHelper &helper, const Object &object);
    static void clear();
    static bool isActive() { return ms_radial != nullptr || ms_popup != nullptr; }
    static void OnPopupMenuSelection(UIWidget *context);
    static void onHideRadialMenu(UIWidget *menu);
    static void onHidePopupMenu(UIWidget *menu);

    typedef bool (*CanBeManipulatedFunction)(const Object *object);
    static void registerCanBeManipulated(CanBeManipulatedFunction function);
    static bool canBeManipulated(const Object *object);

    // false for the object types that cannot be picked up
    static bool canPickUp(unsigned int gameObjectType);
    // true when (distance between the objects - the sum of their appearance radii) < range, all in the x87's extended precision
    static bool isInUsableRange(const Object *a, const Object *b, float range);
    static bool populateMenu(CuiMenuInfoHelper &helper, const Object &object, bool defaultOnly);

    // state views (tests / tools)
    static UIRadialMenu *getRadial() { return ms_radial; }
    static UIPopupMenu *getPopup() { return ms_popup; }
    static const CuiMenuInfoHelper &getHelper();
    static Object *getTarget();
    static bool getRadialComplete();
    static uint8_t getSequenceGlobal();
    static uint8_t getSequenceActive();
    static const std::vector<std::pair<std::pair<NetworkId, uint8_t>, uint8_t> > getPendingServerNotifications();
    static void resetForTests();

    static void setRadial(UIRadialMenu *menu);
    static void setPopup(UIPopupMenu *menu);
    static void waitForServerNotifyState(uint16_t selection, const NetworkId &id, uint8_t sequence);
    static void mergeWithServerData(const ObjectMenuRequestDataVector &dataVector);
    static void performMenuAction(int sel, int index, bool serverNotify, uint8_t sequence, bool radialComplete);

private:
    static UIRadialMenu *ms_radial;
    static UIPopupMenu *ms_popup;
};

#endif
