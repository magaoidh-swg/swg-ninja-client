// SwgCuiHudAction.cpp -- see SwgCuiHudAction.h.
#include "SwgCuiHudAction.h"

#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "CuiRadialMenuManager.h"
#include "DebugFlags.h"
#include "NetworkId.h"
#include "NetworkIdManager.h"
#include "Object.h"
#include "SwgCuiHud.h"
#include "SwgCuiHudServices.h"
#include "SwgCuiHudWindowManager.h"
#include "UnicodeUtils.h"

namespace
{
    bool s_allowServiceWindow = false;           // debug flag ClientUserInterface/allowServiceWindow, registered by the first constructor
    bool s_flagRegistered = false;

    // the ids of in registration order (the static initialisers store the strings)
    const char *const cs_ids[] = {
        "bugReport", "characterSheet", "chatBubblesClear", "chatRoomBrowser", "chatRoomWho", "commandBrowser", "commandBrowserString", "commandBrowserMacro", "community",
        "conversationStart", "dataPad", "debugPrint", "examine", "inventoryClose", "missionBrowser", "missionCreation", "missionDetails", "permissionList",
        "persistentMessageBrowser", "persistentMessageComposer", "pointerToggleDown", "pointerToggleUp", "service", "skills", "startChat", "startChatCommand",
        "startChatGroup", "startChatReply", "startChatTell", "targetGroup0", "targetGroup1", "targetGroup2", "targetGroup3", "targetGroup4", "targetGroup5", "targetGroup6",
        "targetGroup7", "targetSelf", "terminalAuctionUse", "toggleChatBubblesMinimized", "toggleHud", "toggleObjectNamesDown", "toggleObjectNamesUp", "vendorUse",
        "imageDesignerDesigner", "imageDesignerRecipient", "planetMap", "newMacro", "netStatus", "gameMenuActivate", "untarget", "defaultAction", "radialMenu", "options",
        "targetAtCursor", "targetAtCursorStop", "chatCopy", "chatCut", "chatPaste", "console", "askconsent", "getSample", "expMonitor", "waypointMonitor", "questJournal",
        "ticketPurchase", "keymap", "holocron", "holocronClosed", /* "harvester" (SwgCuiResourceSetup), */ "defaultButton", "notepad", "setName", "ticketSubmission",
        "harassmentMessage", "harassmentMessageFromKBSearch", "manageShipComponents", "spaceZoneMap", "editBiography"
    };

    bool unimplemented(const std::string &id, const char *why)
    {
        SwgCuiToolbarHost::reportUnimplemented((std::string("SwgCuiHudAction: the \"") + id + "\" action " + why).c_str());
        return false;
    }

    bool toggled(CuiMediator *mediator) { (void)mediator; return true; }      // the original answers true whatever the window did

    NetworkId playerId()
    {
        const SwgCuiHudServices::Services &s = SwgCuiHudServices::services();
        return s.getPlayerId ? s.getPlayerId() : NetworkId::cms_invalid;
    }

    // the object the parameter names, else (useLookAtTarget) the player's look-at target
    Object *findActionObject(const Unicode::String &params, bool useLookAtTarget)
    {
        const SwgCuiHudServices::Services &s = SwgCuiHudServices::services();
        if (!s.findActionObject)
        {
            SwgCuiToolbarHost::reportUnimplemented("SwgCuiHudAction: the action's object: SwgCuiHudServices::findActionObject not installed");
            return nullptr;
        }
        const NetworkId id = s.findActionObject(UIString(params.begin(), params.end()), useLookAtTarget);
        return id != NetworkId::cms_invalid ? NetworkIdManager::getObjectById(id) : nullptr;
    }

    void setTarget(const NetworkId &player, const NetworkId &target)       // CreatureObject::setLookAtTarget
    {
        const SwgCuiHudServices::Services &s = SwgCuiHudServices::services();
        if (s.setIntendedTarget)
            s.setIntendedTarget(player, target);
        else
            SwgCuiToolbarHost::reportUnimplemented("SwgCuiHudAction: CreatureObject::setLookAtTarget (SwgCuiHudServices::setIntendedTarget not installed)");
    }
}

SwgCuiHudAction::SwgCuiHudAction(SwgCuiHud *hud, SwgCuiHudWindowManager *windowManager)
: m_hud(hud),
  m_windowManager(windowManager)
{
    for (size_t i = 0; i < sizeof(cs_ids) / sizeof(cs_ids[0]); ++i)
        SwgCuiToolbarHost::addAction(cs_ids[i], this);
    if (!s_flagRegistered)
    {
        s_flagRegistered = true;
        DebugFlags::registerFlag(s_allowServiceWindow, "ClientUserInterface", "allowServiceWindow");
    }
}

SwgCuiHudAction::~SwgCuiHudAction()
{
    SwgCuiToolbarHost::removeAction(this);
}

const std::vector<std::string> &SwgCuiHudAction::getActionIds()
{
    static const std::vector<std::string> ids(cs_ids, cs_ids + sizeof(cs_ids) / sizeof(cs_ids[0]));
    return ids;
}

bool SwgCuiHudAction::performAction(const std::string &id, const Unicode::String &params) const
{
    SwgCuiToolbarHost::Services &host = SwgCuiToolbarHost::services();
    const bool noParams = params.empty();

    // the routes that need the windows and managers of other libraries (gameMenuActivate, planetMap, holocron, pointerToggle*, toggleObjectNames*, chat bubbles, console,
    // missionBrowser's refresh, service, ticketSubmission, harassmentMessage*, newMacro, missionDetails, commandBrowser*): bound by GroundHudBindings
    if (host.routeAction && host.routeAction(id, params, m_hud, m_windowManager))
        return true;

    // ---- window toggles ------------------------------------------------------------------------------------------------------------------------
    if (id == "notepad")
        return toggled(CuiMediatorFactory::toggleInWorkspace("Notepad"));
    if (id == "persistentMessageBrowser")
        return toggled(CuiMediatorFactory::toggleInWorkspace("WS_PersistentMessageBrowser"));
    if (id == "persistentMessageComposer")
        return toggled(CuiMediatorFactory::activateInWorkspace("WS_PersistentMessageComposer", true, true));
    if (id == "chatRoomBrowser")
    {
        if (noParams)
            return toggled(CuiMediatorFactory::toggleInWorkspace("WS_ChatRooms"));
        CuiMediatorFactory::activateInWorkspace("WS_ChatRooms", false, true);
        return unimplemented(id, "selects the room named by the parameter in the room tree (SwgCuiChatRooms is not reachable from the HUD library)") || true;
    }
    if (id == "options")
        return toggled(CuiMediatorFactory::toggleInWorkspace("WS_Opt"));
    if (id == "skills")
        return toggled(CuiMediatorFactory::toggleInWorkspace("WS_Skills2"));
    if (id == "dataPad")
        return toggled(CuiMediatorFactory::toggleInWorkspace("WS_DataStorage"));
    if (id == "debugPrint")
    {
        CuiMediatorFactory::toggle("DebugInfoPage");
        return true;
    }
    if (id == "missionBrowser")
    {
        CuiMediatorFactory::activateInWorkspace("MissionBrowser", false, true);
        unimplemented(id, "refreshes the browser it opened (SwgCuiMissionBrowser is not reachable from the HUD library)");
        return true;
    }
    if (id == "netStatus")
    {
        if (noParams)
            return toggled(CuiMediatorFactory::toggleInWorkspace("WS_NetStatus"));
        if (params[0] == '0')
            return toggled(CuiMediatorFactory::deactivateInWorkspace("WS_NetStatus"));
        return toggled(CuiMediatorFactory::activateInWorkspace("WS_NetStatus", false, true));
    }
    if (id == "expMonitor")
    {
        const bool show = host.getShowExpMonitor && host.getShowExpMonitor();           // CuiPreferences
        return toggled(show ? CuiMediatorFactory::activateInWorkspace("WS_ExpMonitorBox", false, true) : CuiMediatorFactory::deactivateInWorkspace("WS_ExpMonitorBox"));
    }
    if (id == "waypointMonitor")
    {
        const bool show = host.getShowWaypointMonitor && host.getShowWaypointMonitor();
        return toggled(show ? CuiMediatorFactory::activateInWorkspace("WS_WaypointMonitorBox", false, true) : CuiMediatorFactory::deactivateInWorkspace("WS_WaypointMonitorBox"));
    }
    if (id == "questJournal")
    {
        if (!noParams && params[0] != 0)
            return toggled(CuiMediatorFactory::activateInWorkspace("WS_QuestJournal", false, true));
        return toggled(CuiMediatorFactory::toggleInWorkspace("WS_QuestJournal"));
    }
    if (id == "ticketPurchase")
        return toggled(CuiMediatorFactory::activateInWorkspace("WS_TicketPurchase", false, true));
    if (id == "keymap")
    {
        if (!noParams && params[0] != 0)
            return toggled(CuiMediatorFactory::activateInWorkspace("WS_ControlsMenu", false, true));
        return toggled(CuiMediatorFactory::toggleInWorkspace("WS_ControlsMenu"));
    }

    // ---- the HUD ---------------------------------------------------------------------------------------------------------------------------------
    if (id == "toggleHud")
    {
        if (!m_hud)
            return false;
        m_hud->setInteractive(!m_hud->isInteractive());                                 // toggles the HUD's interactive state
        return true;
    }
    if (id == "targetAtCursor" || id == "targetAtCursorStop")
    {
        if (!m_hud)
            return false;
        m_hud->selectTargetKey(id == "targetAtCursor");
        return true;
    }

    // ---- the window manager's spawns -----------------------------------------------------------------------------------------------------------------
    if (id == "inventoryClose")
    {
        if (!m_windowManager)
            return false;
        m_windowManager->toggleInventory(NetworkId::cms_invalid);
        return true;
    }
    if (id == "community" || id == "characterSheet")
    {
        if (!m_windowManager)
            return false;
        if (host.toggleHudWindow && host.toggleHudWindow(id.c_str(), *m_windowManager))
            return true;
        return unimplemented(id, "(the window manager's spawn: toggleHudWindow hook not installed)");
    }

    // ---- targeting ---------------------------------------------------------------------------------------------------------------------------------
    if (id == "untarget")
    {
        const NetworkId player = playerId();
        if (player == NetworkId::cms_invalid)
            return true;
        setTarget(player, NetworkId::cms_invalid);
        return true;
    }
    if (id == "targetSelf")
    {
        const NetworkId player = playerId();
        if (player == NetworkId::cms_invalid)
            return true;
        const SwgCuiHudServices::Services &s = SwgCuiHudServices::services();
        const NetworkId current = s.getLookAtTarget ? s.getLookAtTarget(player) : NetworkId::cms_invalid;
        const NetworkId ship = s.getPlayerShip ? s.getPlayerShip(player) : NetworkId::cms_invalid;
        // the player is already the target and sits in a ship: the ship becomes the target, else the player does
        if (current == player && ship != NetworkId::cms_invalid)
            setTarget(player, ship);
        else
            setTarget(player, player);
        return true;
    }

    // ---- the object routes ---------------------------------------------------------------------------------------------------------------
    // "radialMenu": with a menu up it closes it; else the menu of the object the parameter names (the look-at target on the ground, not in the ship
    // interface) opens at the object's screen centre, at the mouse when the object is off screen.  Every branch answers true.
    if (id == "radialMenu")
    {
        if (CuiRadialMenuManager::isActive())
        {
            CuiRadialMenuManager::clear();
            return true;
        }
        const SwgCuiHudServices::Services &s = SwgCuiHudServices::services();
        const bool ground = !(s.isShipMode && s.isShipMode());
        if (Object *const object = findActionObject(params, ground))
        {
            UIPoint point(0, 0);
            if (!(s.projectObjectCenter && s.projectObjectCenter(object->getNetworkId(), point)))
                point = s.getMouseLocation ? s.getMouseLocation() : UIPoint(0, 0);
            CuiRadialMenuManager::createMenu(*object, point, false);
        }
        return true;
    }
    // "defaultAction": the default action of the object; answers true even without an object
    if (id == "defaultAction")
    {
        if (Object *const object = findActionObject(params, true))
            CuiRadialMenuManager::performDefaultAction(*object, false, 0);
        return true;
    }
    // "examine": opens the examine window on the object ("WS_Examine").  The debug branch in front of it (CuiPreferences::getDebugExamine,
    // default false) copies the object's attribute dump to the clipboard and is not implemented.
    if (id == "examine")
    {
        if (Object *const object = findActionObject(params, true))
        {
            const SwgCuiHudServices::Services &s = SwgCuiHudServices::services();
            if (s.examineObject)
                s.examineObject(object->getNetworkId());
            else
                SwgCuiToolbarHost::reportUnimplemented("SwgCuiHudAction: the examine window (WS_Examine): SwgCuiHudServices::examineObject not installed");
        }
        return true;
    }

    // ---- the chat start routes ---------------------------------------------------------------------------------------------------------
    // The original hands the static Unicode string of the route to the chat window through a message callback.  The strings are function statics built at the
    // first call: "/", " ", "/tell " and "/" + the chat room name "GroupChat" + " ".  startChat -> "", startChatCommand -> "/", startChatTell -> "/tell ",
    // startChatGroup -> "/GroupChat ".  startChatReply ("/tell <last sender> ", CuiInstantMessageManager) goes through Services::getReplyChatText.
    if (id == "startChat" || id == "startChatCommand" || id == "startChatGroup" || id == "startChatTell")
    {
        const char *const text = id == "startChat" ? "" : (id == "startChatCommand" ? "/" : (id == "startChatGroup" ? "/GroupChat " : "/tell "));
        CuiMediator *const chat = m_windowManager ? m_windowManager->getChatWindow() : nullptr;
        if (!chat)
            return unimplemented(id, "has no chat window to start (the HUD window manager made none)");
        if (!host.startChatText)
            return unimplemented(id, "(startChatText hook not installed)");
        host.startChatText(*chat, Unicode::narrowToWide(text));
        return true;
    }
    // startChatReply -> "/tell <last sender> " (CuiInstantMessageManager::getLastChatId, the same cluster test, ChatAvatarId name
    // full name) handed to the same chat start callback
    if (id == "startChatReply")
    {
        CuiMediator *const chat = m_windowManager ? m_windowManager->getChatWindow() : nullptr;
        if (!chat)
            return unimplemented(id, "has no chat window to start (the HUD window manager made none)");
        if (!host.startChatText)
            return unimplemented(id, "(startChatText hook not installed)");
        if (!host.getReplyChatText)
            return unimplemented(id, "(getReplyChatText hook not installed: needs the last sender of a tell, CuiInstantMessageManager)");
        Unicode::String text;
        const bool hasLastSender = host.getReplyChatText(text);
        host.startChatText(*chat, text);
        return hasLastSender;           // no last sender: "/tell  " is sent and the branch answers false
    }

    // ---- registered like the original, not reconstructed -----------------------------------------------------------------------------------------------
    const std::vector<std::string> &ids = getActionIds();
    for (size_t i = 0; i < ids.size(); ++i)
        if (ids[i] == id)
            return unimplemented(id, "is registered but its route is not reconstructed (it calls windows or managers of other packages)");
    return false;
}
