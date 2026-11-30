// RadialMenuHost.cpp -- the production CuiRadialMenuManager host: what the radial menu manager asks of the game -- the facts about
// the target object and the player that populateMenu / performDefaultDoubleClickAction read, the ObjectMenuRequest (controller message 0x146) and ObjectMenuSelectMessage
// senders, the context-widget stack, the out of range message, and the actions a selected entry runs -- bound to the Game, object classes and managers.
#include "CuiRadialMenuManager.h"

#include "ClientCommandQueue.h"
#include "ClientImageDesignerManager.h"
#include "ClientMissionObject.h"
#include "ClientObject.h"
#include "ClientWaypointObject.h"
#include "CellProperty.h"
#include "Clock.h"
#include "ConfigClientUserInterface.h"
#include "Container.h"
#include "ContainerInterface.h"
#include "ControllerWirePayload.h"
#include "Controller.h"
#include "CreatureObject.h"
#include "CuiActionManager.h"
#include "CuiCraftManager.h"
#include "CuiConversationManager.h"
#include "CuiInventoryManager.h"
#include "CuiIoWin.h"
#include "CuiManager.h"
#include "CuiMenuInfoHelper.h"
#include "CuiMenuInfoTable.h"
#include "CuiMissionManager.h"
#include "CuiPersistentMessageManager.h"
#include "CuiPreferences.h"
#include "CuiStringVariablesManager.h"
#include "CuiStringIdsUi.h"
#include "CuiSoundManager.h"
#include "CuiSounds.h"
#include "CuiSystemMessageManager.h"
#include "DroidProgramSizeManager.h"
#include "Game.h"
#include "GameNetwork.h"
#include "GameMessages.h"
#include "GroupObject.h"
#include "IntangibleObject.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "ObjControllerMessages.h"
#include "PlayerObject.h"
#include "RadialMenuRanges.h"
#include "ResourceContainerObject.h"
#include "ShipObject.h"
#include "ScreenHostsInternal.h"
#include "SlottedContainmentProperty.h"
#include "StringId.h"
#include "SwgCuiContainerInterface.h"
#include "TangibleObject.h"
#include "UIManager.h"
#include "UIPage.h"
#include "UIMenuContext.h"
#include "UnicodeUtils.h"
#include "Waypoint.h"

#include <cstdio>
#include <memory>

namespace
{
    typedef CuiRadialMenuManager::ObjectFacts ObjectFacts;
    typedef CuiRadialMenuManager::PlayerFacts PlayerFacts;
    bool s_installed = false;

    UIString toUi(const Unicode::String &text) { return UIString(text.begin(), text.end()); }
    Unicode::String toUnicode(const UIString &text) { return Unicode::String(text.begin(), text.end()); }

    Object *objectOf(const NetworkId &id) { return id != NetworkId::cms_invalid ? NetworkIdManager::getObjectById(id) : nullptr; }

    CreatureObject *playerCreature() { return Game::getPlayerCreature(); }

    // ---- the facts --------------------------------------------------------------------------------------------------------------------------------
    PlayerFacts describePlayer()
    {
        PlayerFacts facts;
        const CreatureObject *const player = playerCreature();
        if (!player)
            return facts;
        facts.exists = true;
        facts.incapacitated = player->isIncapacitated();
        facts.dead = player->isDead();
        facts.inCombat = player->hasState(1);                                   // combat
        facts.mountedOrRiding = player->getHasMount();                          // byte +0x98d: the creature sits on a mount
        facts.networkId = player->getNetworkId();
        return facts;
    }

    void describeCreatureBranch(const CreatureObject &creature, const CreatureObject &player, ObjectFacts &f)
    {
        const NetworkId &playerGroup = player.getGroup().getNetworkId();
        const NetworkId &creatureGroup = creature.getGroup().getNetworkId();
        f.playerHasGroup = playerGroup != NetworkId::cms_invalid;                             // +0x7b8
        f.creatureInPlayersGroup = f.playerHasGroup && creatureGroup == playerGroup;
        f.shareGroupForFollow = f.playerHasGroup && creatureGroup != NetworkId::cms_invalid && creatureGroup == playerGroup;
        {
            const SharedImageDesignerManager::SkillMods mods = ClientImageDesignerManager::getSkillModsForDesigner(player.getNetworkId());
            f.imageDesignSkillMods = mods.faceSkillMod > 0 || mods.bodySkillMod > 0 || mods.markingsSkillMod > 0 || mods.hairSkillMod > 0;
        }
        const GroupObject *const group = dynamic_cast<const GroupObject *>(objectOf(playerGroup));
        f.groupExists = group != nullptr;
        f.groupInviterIsThis = player.getGroupInviter().first == creature.getNetworkId();       // +0x7f0
        if (group)
        {
            bool isLeader = false;
            f.groupHasCreature = group->findMember(creature.getNetworkId(), isLeader) != nullptr;
            isLeader = false;
            if (group->findMember(player.getNetworkId(), isLeader))
                f.playerIsGroupLeader = isLeader;
        }
        // the player's current combat target (+0x2fc: the first defender) is this creature
        const std::vector<NetworkId> &defenders = player.getDefenders();
        f.combatTargetIsThis = !defenders.empty() && defenders.front() == creature.getNetworkId();
        f.isEnemy = creature.isEnemyFlagSet();
        f.creatureMasterIsPlayer = creature.getMasterId() == player.getNetworkId();             // +0x890
        f.creatureRiderIsPlayer = creature.getRider() == &player;
    }

    // CuiRadialMenuManager::ObjectFacts of an object: the questions populateMenu and performDefaultDoubleClickAction ask (see the member comments)
    void describeObject(const Object &object, ObjectFacts &f)
    {
        f = ObjectFacts();
        const ClientObject *const clientObject = object.asClientObject();                       // vtable +0x40
        f.isClientObject = clientObject != nullptr;
        const CreatureObject *const player = playerCreature();
        const TangibleObject *tangible = nullptr;
        if (clientObject)
        {
            tangible = clientObject->asTangibleObject();                                        // vtable +0x6c
            f.hasTangible = tangible != nullptr;
            f.hasCreature = tangible && clientObject->asCreatureObject() != nullptr;            // vtable +0x5c
            f.gameObjectType = clientObject->getGameObjectType();
            f.clientObjectField280 = static_cast<int>(clientObject->getUniqueId());             // +0x280
        }
        if (const IntangibleObject *const intangible = dynamic_cast<const IntangibleObject *>(&object))
        {
            f.isIntangible = true;
            f.count = intangible->getCount();                                                   // +0x294
        }
        f.isMission = dynamic_cast<const ClientMissionObject *>(&object) != nullptr;
        f.isWaypoint = dynamic_cast<const ClientWaypointObject *>(&object) != nullptr;
        f.objectType = object.getObjectType();
        if (const ResourceContainerObject *const container = dynamic_cast<const ResourceContainerObject *>(&object))
            f.resourceQuantity = container->getQuantity();
        f.hasVolumeContainer = SwgCuiContainerInterface::getVolumeContainer(object) != nullptr;
        if (const Object *const containedBy = SwgCuiContainerInterface::getContainedByObject(object))
        {
            f.hasContainedBy = true;
            f.containedByHasCell = containedBy->getCellProperty() != nullptr;
        }
        if (const SlottedContainmentProperty *const slotted = static_cast<const SlottedContainmentProperty *>(object.getProperty(SlottedContainmentProperty::getClassPropertyId())))
            f.hasArrangements = slotted->getNumberOfArrangements() > 0;

        if (tangible)
        {
            f.condition = tangible->getCondition();                                             // +0x38c
            f.count = tangible->getCount();                                                     // +0x378
            f.attackable = tangible->isAttackable();
            f.playerOrAttackerFlagged = tangible->isPlayerOrAttackerFlagged();
            f.canSitOn = tangible->hasFootHardpoint();
            f.nestedInventory = CuiInventoryManager::isNestedInventory(*clientObject);
            f.nestedEquipped = CuiInventoryManager::isNestedEquipped(*clientObject);
            if (player)
            {
                f.canPotentiallyEquip = CuiInventoryManager::canPotentiallyEquip(*tangible, *player);
                f.itemIsEquipped = CuiInventoryManager::itemIsEquipped(*tangible, *player);
                if (const ClientObject *const bank = SwgCuiContainerInterface::getObjectInSlot(*player, "bank"))
                    f.nestedInPlayerBank = CuiInventoryManager::isNestedInContainer(*clientObject, *bank);
            }
        }
        if (const CreatureObject *const creature = clientObject ? clientObject->asCreatureObject() : nullptr)
        {
            f.dead = creature->isDead();
            f.incapacitated = creature->isIncapacitated();
            if (player)
                describeCreatureBranch(*creature, *player, f);
        }
        if (player)
        {
            const CellProperty *const cell = player->getParentCell();
            f.playerInInteriorCell = cell && cell != CellProperty::getWorldCellProperty();
        }
        if (const ClientWaypointObject *const waypoint = dynamic_cast<const ClientWaypointObject *>(&object))
        {
            f.waypointActive = waypoint->isWaypointActive();                                    // +0x2ac
            f.waypointPoiOrGroup = waypoint->isPoi() || waypoint->isGroupWaypoint();            // +0x3c0 & 3
            f.waypointOnCurrentPlanet = waypoint->getPlanetName() == Game::getNonInstanceSceneId();
        }
        if (const ClientMissionObject *const mission = dynamic_cast<const ClientMissionObject *>(&object))
        {
            f.missionIsDuty = mission->isDuty();
            f.missionIsSpaceMission = mission->isSpaceMission();
            if (const ClientWaypointObject *const waypoint = mission->getLocalWaypoint())
            {
                f.missionHasVisibleWaypoint = waypoint->getColor() != "invisible" && !waypoint->getPlanetName().empty();
                f.missionWaypointActive = waypoint->isWaypointActive();
            }
        }
        if (clientObject && f.gameObjectType == 0x80b)
            f.droidProgrammable = DroidProgramSizeManager::isDroidProgrammable(clientObject->getTemplateName());
        // case 0x40 (SHIP_MANAGE_COMPONENTS): the ship of a ship control device (game object type 0x80a) is the first object of its container (the
        // iteration) whose ClientObject (vtable +0x40) answers asShipObject (vtable +0x74); no container, or no ship in it, leaves the id invalid
        if (clientObject && f.gameObjectType == 0x80a)
        {
            // the non-const getContainer is the plain property of the object (+0x88), not the slotted / volume lookup of the const overload; the walk is the const one
            if (const Container *const container = ContainerInterface::getContainer(const_cast<Object &>(object)))
            {
                for (ContainerConstIterator i = container->begin(); i != container->end(); ++i)
                {
                    const Object *const contained = (*i).getObject();
                    const ClientObject *const containedClient = contained ? contained->asClientObject() : nullptr;
                    if (containedClient && containedClient->asShipObject())
                    {
                        f.shipInControlDevice = containedClient->getNetworkId();
                        break;
                    }
                }
            }
        }
        // not reconstructed (the facts keep their false default): playerClosestChairIsThis (CreatureObject), autoFollowTargetIsThis
    }

    // ---- the senders ---------------------------------------------------------------------------------------------------------------------------------
    RadialMenuEntry toEntry(const ObjectMenuRequestData &d)
    {
        RadialMenuEntry e;
        e.id = d.m_id;
        e.parent = d.m_parent;
        e.radialType = d.m_menuItemType;
        e.flags = d.m_flags;
        e.label.assign(d.m_label.begin(), d.m_label.end());
        return e;
    }

    // GameController::appendMessage(0x146, 0, MessageQueueObjectMenuRequest, 0x23): the player's controller sends the request (ObjControllerMessage, reliable
    // to the authoritative server)
    bool sendObjectMenuRequest(const NetworkId &target, const NetworkId &requestor, const CuiRadialMenuManager::ObjectMenuRequestDataVector &data, uint8_t sequence)
    {
        Object *const player = Game::getPlayer();
        Controller *const controller = player ? player->getController() : nullptr;
        if (!controller)
            return false;
        std::shared_ptr<ObjectMenuData> payload(new ObjectMenuData(ControllerMessageId::ObjectMenuRequest));
        payload->target = target.getValue();
        payload->requestor = requestor.getValue();
        for (size_t i = 0; i < data.size(); ++i)
            payload->entries.push_back(toEntry(data[i]));
        payload->sequence = sequence;
        controller->appendMessage(ControllerMessageId::ObjectMenuRequest, 0.0f, new MessageQueueWirePayload(ControllerMessageId::ObjectMenuRequest, payload), 0x23);
        return true;
    }

    ScreenHostsInternal::ObjectMenuSelectObserver s_selectObserver = nullptr;

    // ObjectMenuSelectMessage(target, selection) through GameNetwork::send, reliable.  Without a GameNetwork (the headless replays and tests) nothing
    // is sent; the observer (test infrastructure) is told either way.
    void sendObjectMenuSelect(const NetworkId &target, uint8_t selection)
    {
        if (s_selectObserver)
            s_selectObserver(target, selection);
        if (!GameNetwork::isInstalled())
            return;
        const ObjectMenuSelectMessage message(target.getValue(), selection);
        GameNetwork::send(message, true);
    }

    // ---- the string seams ----------------------------------------------------------------------------------------------------------------------------
    // StringId("ui", "radial_out_of_range_prose") with the target's name and the item's label, shown as a system message
    void reportOutOfRange(const Object &target, const UIString &label)
    {
        const ClientObject *const clientObject = target.asClientObject();
        const Unicode::String name = clientObject ? clientObject->getLocalizedName() : Unicode::String();
        Unicode::String text;
        CuiStringVariablesManager::process(StringId("ui", "radial_out_of_range_prose"), Unicode::String(), name, toUnicode(label), text);
        CuiSystemMessageManager::sendFakeSystemMessage(text, false);
    }

    // Cui::MenuInfoTypes::getLocalizedLabel
    UIString getLocalizedLabel(int type, int gameObjectType)
    {
        const Cui::MenuInfoTypes::LabelInfo *const info = Cui::MenuInfoTypes::findLabelInfo(type, static_cast<unsigned int>(gameObjectType));
        if (!info)
            return UIString(Cui::MenuInfoTypes::cs_unknownLabel, Cui::MenuInfoTypes::cs_unknownLabel + std::strlen(Cui::MenuInfoTypes::cs_unknownLabel));
        return toUi(StringId(Cui::MenuInfoTypes::cs_labelTable, info->stringKey).localize());
    }

    // Cui::MenuInfoTypes::executeCommandForMenu: the data driven client command of a menu type (datatables/player/radial_menu.iff columns 2 / 3)
    bool executeMenuCommand(int type, const NetworkId &target, int param)
    {
        std::string command;
        bool passesTarget = false;
        if (!RadialMenuRanges::getCommandForMenuType(type, command, passesTarget) || command.empty())
            return false;
        NetworkId id = NetworkId::cms_invalid;
        Unicode::String params;
        if (passesTarget)
        {
            id = target;
            if (target == NetworkId::cms_invalid && param != 0)
            {
                char text[64];
                std::snprintf(text, sizeof(text), "@%ld", static_cast<long>(param));
                params = Unicode::narrowToWide(text);
                id = NetworkId::cms_invalid;
            }
        }
        ClientCommandQueue::enqueueCommand(command, id, params);
        return true;
    }

    void enqueueCommand(const char *commandName, const NetworkId &target)
    {
        ClientCommandQueue::enqueueCommand(std::string(commandName), target, Unicode::String());     // the radial's mount / dismount / crafting session requests
    }

    // the actions performMenuAction forwards
    void bindActions(CuiRadialMenuManager::Actions &a)
    {
        a.executeMenuCommand = &executeMenuCommand;
        a.conversationRespond = [](const NetworkId &target, int index) { CuiConversationManager::respond(target, index); };
        a.startCrafting = [](const NetworkId &target) { CuiCraftManager::startCrafting(target); };
        a.craftHopperInput = [](const NetworkId &) {
            if (ClientObject *const hopper = CuiCraftManager::getCraftingStationHopperInput())
                CuiInventoryManager::requestItemOpen(*hopper, std::string(), 0, 0, true, false);
        };
        a.missionSetTerminal = [](const NetworkId &target) { CuiMissionManager::setTerminalId(target); };
        a.missionSetDetails = [](const NetworkId &target) {
            if (const ClientMissionObject *const mission = dynamic_cast<const ClientMissionObject *>(objectOf(target)))
                CuiMissionManager::setDetails(mission);
        };
        a.missionRemove = [](const NetworkId &target) { CuiMissionManager::removeMission(target, false); };
        a.performAction = [](const char *action, const UIString &parameters) { CuiActionManager::performAction(action, toUnicode(parameters)); };
        a.localizeWaypointName = []() { return toUi(CuiStringIdsUi::waypoint_name().localize()); };
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void ScreenHostsInternal::setObjectMenuSelectObserver(ObjectMenuSelectObserver observer) { s_selectObserver = observer; }

// Cui::MenuInfoTypes::executeCommandForMenu for the callers outside the radial menu (the crafting session examines the look-at target with it)
bool ScreenHostsInternal::executeCommandForMenu(int type, const NetworkId &target, int param) { return executeMenuCommand(type, target, param); }

void ScreenHostsInternal::installRadialMenuHost()
{
    if (s_installed)
        return;
    s_installed = true;
    CuiRadialMenuManager::Host &h = CuiRadialMenuManager::host();
    h.getElapsedTime = []() { return Game::getElapsedTime(); };
    h.getFrameTime = []() { return Clock::frameTime(); };
    h.getSinglePlayer = []() { return Game::getSinglePlayer(); };
    h.getPlayer = []() -> Object * { return Game::getPlayer(); };
    h.describePlayer = &describePlayer;
    h.describeObject = &describeObject;
    h.sendObjectMenuRequest = &sendObjectMenuRequest;
    h.sendObjectMenuSelect = &sendObjectMenuSelect;
    h.isWaypointId = [](const NetworkId &id) { return Waypoint::getWaypointById(id).isValid(); };
    h.getTopmostContainer = &ContainerInterface::getFirstParentInWorld;
    h.pushContextWidget = [](UIWidget &widget, int placement, bool clip) { UIMenuContext::PushContextWidget(&widget, placement, clip); };
    h.popContextWidgets = [](UIWidget *keep) { UIMenuContext::PopContextWidgets(keep); };
    h.getTopContextWidget = []() -> UIWidget * { return static_cast<UIWidget *>(UIMenuContext::GetContextPage()); };
    h.reportOutOfRange = &reportOutOfRange;
    h.sendFakeSystemMessage = [](const UIString &text) { CuiSystemMessageManager::sendFakeSystemMessage(toUnicode(text), false); };
    h.isFakeNetworkId = [](const NetworkId &id) { return ClientObject::isFakeNetworkId(id); };
    h.warpCursor = [](int x, int y) {
        if (CuiIoWin *const ioWin = CuiManager::getIoWin())
            ioWin->warpCursor(x, y);
    };
    h.getLocalizedLabel = &getLocalizedLabel;
    h.getAllowTargetAnything = []() { return CuiPreferences::getAllowTargetAnything(); };
    h.getAllowRadialMenuPickup = []() { return ConfigClientUserInterface::getAllowRadialMenuPickup(); };
    h.getTestImageDesignWithNpcs = []() { return ConfigClientUserInterface::getTestImageDesignWithNpcs(); };
    h.getTestGroupWithNpcs = []() { return ConfigClientUserInterface::getTestGroupWithNpcs(); };
    h.getCompositionWindowCount = []() { return CuiPersistentMessageManager::getCompositionWindowCount(); };
    h.isAdmin = []() { return PlayerObject::getHasAdminCommand(); };
    h.isSpace = []() { return Game::isSpace(); };
    h.playNegativeSound = []() { CuiSoundManager::play(CuiSounds::negative()); };
    h.playActionSound = []() { CuiSoundManager::play(CuiSounds::select()); };
    h.getGameFeatureBits = []() { return Game::getGameFeatureBits(); };
    h.isCrafting = []() { return CuiCraftManager::isCrafting(); };
    h.enqueueCommand = &enqueueCommand;
    bindActions(h.actions);
    // CuiMenuInfoHelper: the label lookup and the StringId decoder the menu tree uses
    CuiMenuInfoHelper::services().getLocalizedLabel = &getLocalizedLabel;
    CuiMenuInfoHelper::services().decodeString = [](const UIString &label) { return toUi(StringId::decodeString(toUnicode(label))); };
    // not bound (the originals are not reconstructed): getPlayerPilotedShipId (Game::getPlayerPilotedShip), getUiManagerCursorWarpFlag (UIManager byte +0xe8)
}

void ScreenHostsInternal::removeRadialMenuHost()
{
    CuiRadialMenuManager::resetHost();
    CuiMenuInfoHelper::services().getLocalizedLabel = nullptr;
    CuiMenuInfoHelper::services().decodeString = nullptr;
    s_installed = false;
}

bool ScreenHostsInternal::isRadialMenuHostInstalled() { return s_installed; }
