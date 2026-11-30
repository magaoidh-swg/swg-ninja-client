// GroundHudRoutes.cpp -- the routes of the HUD base router SwgCuiHudAction::performAction that open or toggle windows and managers of other
// packages, bound to SwgCuiToolbarHost::Services::routeAction.  The router in the toolbar library cannot link those packages, so it hands the id to this function first; an id that is
// not listed here (false) goes on through the router's own branches.
#include "GroundHudBindings.h"
#include "GroundHudInternal.h"

#include "Clock.h"
#include "CuiChatBubbleManager.h"
#include "CreatureObject.h"
#include "CuiInputBox.h"
#include "CuiIoWin.h"
#include "CuiManager.h"
#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "CuiPreferences.h"
#include "CuiSoundManager.h"
#include "CuiWorkspace.h"
#include "Game.h"
#include "GroupObject.h"
#include "PlanetMapManagerClient.h"
#include "SwgCuiCommandBrowser.h"
#include "SwgCuiCreationSetup.h"
#include "SwgCuiHarassmentMessage.h"
#include "SwgCuiHolocron.h"
#include "SwgCuiHud.h"
#include "SwgCuiHudFactory.h"
#include "SwgCuiHudServices.h"
#include "SwgCuiHudWindowManager.h"
#include "SwgCuiMissionBrowser.h"
#include "SwgCuiMissionDetails.h"
#include "SwgCuiNewMacro.h"
#include "SwgCuiService.h"
#include "SwgCuiSpaceNavigationSetup.h"
#include "SwgCuiTicketSubmission.h"
#include "SwgCuiToolbarHost.h"
#include "UIPage.h"
#include "UnicodeUtils.h"
#include "X87Precision.h"

#include <cstdint>
#include <functional>
#include <typeinfo>

namespace
{
    const char *const cs_gameMenu = "GameMenu";
    const char *const cs_planetMap = "WS_PlanetMap";
    const char *const cs_holocron = "WS_Holocron";
    const char *const cs_commandBrowser = "WS_CommandBrowser";
    const char *const cs_missionBrowser = "MissionBrowser";

    // the fields of the original handler object that the key pairs use (+0xc: the pointer toggle deadline in ms, +0x14: the object names key down time in seconds)
    int s_pointerToggleDeadline = 0;                             // this+0xc
    float s_objectNamesDownTime = 0.0f;                          // this+0x14

    const int kPointerToggleWindowMs = 250;
    const float kObjectNamesHoldSeconds = 0.05f;
    const float kMsToSeconds = 0.001f;

    void unimplemented(const std::string &id, const char *why)
    {
        SwgCuiToolbarHost::reportUnimplemented((std::string("SwgCuiHudAction: the \"") + id + "\" action " + why).c_str());
    }

    // the newbie tutorial answers "openHolocron" / "closeHolocron" once, when the window manager waits for it (flags +0x5a / +0x5b)
    void answerHolocronTutorial(SwgCuiHudWindowManager *windowManager, bool open)
    {
        if (!windowManager)
            return;
        const SwgCuiHudWindowManager::TutorialFlag flag = open ? SwgCuiHudWindowManager::TF_openHolocron : SwgCuiHudWindowManager::TF_closeHolocron;
        if (!windowManager->getTutorialFlag(flag))
            return;
        windowManager->setTutorialFlag(flag, false);
        if (SwgCuiToolbarHost::services().sendNewbieTutorialResponse)
            SwgCuiToolbarHost::services().sendNewbieTutorialResponse(open ? "openHolocron" : "closeHolocron");        // NewbieTutorialResponse + GameNetwork::send
    }

    // the common tail of every window spawn: the new window is put in the workspace and shown
    void showNewWindow(CuiWorkspace &workspace, CuiMediator &window)
    {
        workspace.addMediator(window);
        window.activate();
        workspace.focusMediator(window, true);
        window.setEnabled(true);
    }

    // toggle the window of the workspace when there is one, else create it (center)
    template <class Window, class Factory, class Prepare>
    Window *spawnToggle(SwgCuiHudWindowManager &windowManager, bool center, Factory create, Prepare prepare)
    {
        CuiWorkspace &workspace = windowManager.getWorkspace();
        if (CuiMediator *const existing = workspace.findMediatorByType(typeid(Window)))
        {
            windowManager.toggleWorkspaceWindow(*existing);
            prepare(static_cast<Window &>(*existing));
            return static_cast<Window *>(existing);
        }
        Window *const window = create(workspace.getPage());
        if (!window)
            return nullptr;
        window->setSettingsAutoSizeLocation(true, true);
        if (center)
            window->getPage().Center();
        prepare(*window);
        showNewWindow(workspace, *window);
        return window;
    }

    bool gameMenuActivate()
    {
        CuiMediator *const menu = CuiMediatorFactory::activate(cs_gameMenu, nullptr, true);
        if (menu && menu->isActive())
        {
            SwgCuiHudFactory::setHudActive(false);
            CuiMediatorFactory::activate(cs_gameMenu, nullptr, true);
        }
        else
        {
            CuiMediatorFactory::deactivate(cs_gameMenu, true);
            SwgCuiHudFactory::setHudActive(true);
        }
        return true;
    }

    bool planetMap(const std::string &id, const Unicode::String &params)
    {
        (void)id;
        // the player sits in a ship (Game::getPlayerCreature): the space zone map of the parameter's scene (SpaceHudBindings binds the
        // ship hook)
        const SwgCuiHudServices::Services &s = SwgCuiHudServices::services();
        const NetworkId player = s.getPlayerId ? s.getPlayerId() : NetworkId::cms_invalid;
        if (player != NetworkId::cms_invalid && s.getPlayerShip && s.getPlayerShip(player) != NetworkId::cms_invalid)
        {
            SwgCuiSpaceNavigationSetup::spawnSpaceZoneMap(params);
            return true;
        }
        if (PlanetMapManagerClient::isPlanetaryMapEnabled(Game::getSceneId()))
            CuiMediatorFactory::toggleInWorkspace(cs_planetMap);
        else
            CuiMediatorFactory::deactivateInWorkspace(cs_planetMap);
        return true;
    }

    bool holocron(const Unicode::String &params, SwgCuiHudWindowManager *windowManager)
    {
        if (!params.empty())
        {
            const std::string page = Unicode::wideToNarrow(params);
            CuiMediator *window = CuiMediatorFactory::getInWorkspace(cs_holocron, false, false, true);
            if (!window)
            {
                window = CuiMediatorFactory::activateInWorkspace(cs_holocron, false, true);
                if (SwgCuiHolocron *const holocron = dynamic_cast<SwgCuiHolocron *>(window))
                    holocron->setPendingPage(page);
            }
            else if (!window->isActive())
            {
                if (SwgCuiHolocron *const holocron = dynamic_cast<SwgCuiHolocron *>(window))
                    holocron->setPendingPage(page);
                CuiMediatorFactory::activateInWorkspace(cs_holocron, false, true);
            }
            else if (SwgCuiHolocron *const holocron = dynamic_cast<SwgCuiHolocron *>(window))
                holocron->showPage(page, false, true);
            answerHolocronTutorial(windowManager, true);
            return true;
        }
        CuiMediator *const window = CuiMediatorFactory::toggleInWorkspace(cs_holocron);
        if (window && window->isActive())
            answerHolocronTutorial(windowManager, true);
        return true;
    }

    bool pointerToggleDown()                                    // "pointerToggleDown"
    {
        const int now = static_cast<int>(Clock::timeMs());
        if (CuiManager::getInputToggleActive() && s_pointerToggleDeadline < now)
            s_pointerToggleDeadline = now + kPointerToggleWindowMs;
        return true;
    }

    bool pointerToggleUp()                                      // "pointerToggleUp"
    {
        const int now = static_cast<int>(Clock::timeMs());
        if (CuiManager::getInputToggleActive() && now < s_pointerToggleDeadline)
        {
            s_pointerToggleDeadline = now;
            const bool pointerOn = CuiManager::getPointerInputActive();
            if (CuiIoWin *const ioWin = CuiManager::getIoWin())
                ioWin->setPointerToggledOn(!pointerOn);
            CuiSoundManager::play("toggle_mouse_mode");
        }
        return true;
    }

    // the time the object names keys use: the low 32 bits of Clock::timeMs zero-extended to a qword, `fild qword; fmul dword` (0.001f, a
    // float constant) rounded once to the precision control (the int has up to 32 significant bits, so X87::Rounder::mul), then `fstp dword`
    float secondsNow(const X87::Rounder &q)
    {
        const uint32_t ms = static_cast<uint32_t>(Clock::timeMs());
        return static_cast<float>(q.mul(static_cast<double>(ms), static_cast<double>(kMsToSeconds)));
    }

    bool toggleObjectNamesDown()
    {
        const X87::Rounder q;
        const bool shown = CuiPreferences::getDrawObjectNames();
        s_objectNamesDownTime = secondsNow(q);                                                       // fstp dword [this + 0x14]
        CuiPreferences::setDrawObjectNames(!shown);
        return true;
    }

    bool toggleObjectNamesUp()
    {
        const X87::Rounder q;
        const bool shown = CuiPreferences::getDrawObjectNames();
        const float now = secondsNow(q);                                                             // fstp dword [ebp + 0xc]
        // fsubr dword now; fsub dword [this + 0x14]; fcomp dword; test ah, 0x41: the two subtractions stay in the register (rounded to the
        // precision control, never to float); toggles only when strictly greater (less, equal and unordered skip)
        const X87::Ext held = (q.e(static_cast<double>(now)) - static_cast<double>(Clock::frameTime())) - static_cast<double>(s_objectNamesDownTime);
        if (held > static_cast<double>(kObjectNamesHoldSeconds))                                     // a long press is a hold: the names go away again on release
            CuiPreferences::setDrawObjectNames(!shown);
        return true;
    }

    bool commandBrowser(const std::string &id, const Unicode::String &params)
    {
        if (id == "commandBrowser" && params.empty())
        {
            CuiMediatorFactory::toggleInWorkspace(cs_commandBrowser);
            return true;
        }
        CuiMediator *const window = CuiMediatorFactory::activateInWorkspace(cs_commandBrowser, false, true);
        SwgCuiCommandBrowser *const browser = dynamic_cast<SwgCuiCommandBrowser *>(window);
        if (!browser)
            return true;
        const std::string text = Unicode::wideToNarrow(params);
        if (id == "commandBrowser")
            browser->selectCommandString(text);
        else if (id == "commandBrowserString")
            browser->selectCommand(text);
        else
            browser->selectMacro(text);
        return true;
    }
}

bool GroundHudBindings::routeAction(const std::string &id, const Unicode::String &params, SwgCuiHud *hud, SwgCuiHudWindowManager *windowManager)
{
    (void)hud;
    if (id == "gameMenuActivate")
        return gameMenuActivate();
    if (id == "planetMap")
        return planetMap(id, params);
    if (id == "holocron")
        return holocron(params, windowManager);
    if (id == "holocronClosed")
    {
        answerHolocronTutorial(windowManager, false);
        return true;
    }
    if (id == "pointerToggleDown")
        return pointerToggleDown();
    if (id == "pointerToggleUp")
        return pointerToggleUp();
    if (id == "toggleObjectNamesDown")
        return toggleObjectNamesDown();
    if (id == "toggleObjectNamesUp")
        return toggleObjectNamesUp();
    if (id == "toggleChatBubblesMinimized")
    {
        CuiChatBubbleManager::setBubblesMinimized(!CuiChatBubbleManager::hasFlag(CuiChatBubbleManager::BF_minimized));     // the argument is ~(flags >> 3) & 1
        return true;
    }
    if (id == "chatBubblesClear")
    {
        CuiChatBubbleManager::clearAll();
        return true;
    }
    if (id == "console")
    {
        // the CuiIoWin's console Callback at +0x60 (Callback::performCallback: every connected receiver; SwgCuiManager connects its
        // console toggle).  Nothing happens when nothing is connected.
        if (CuiIoWin *const ioWin = CuiManager::getIoWin())
            if (const std::function<void()> &consoleCallback = ioWin->getConsoleCallback())
                consoleCallback();
        return true;
    }
    if (id == "commandBrowser" || id == "commandBrowserString" || id == "commandBrowserMacro")
        return commandBrowser(id, params);
    // "setName" (the branch after "notepad"): CuiSetName::openFromCommand(params), the route answers true.  The radial menu's SET_NAME entry of a
    // waypoint (and of other renamable objects) performs this action with "<object id> <question>".
    if (id == "setName")
    {
        CuiSetName::openFromCommand(params);
        return true;
    }
    // "targetGroup0" .. "targetGroup7": the player creature looks at the N-th other member of its group; the route answers
    // true, also without a player creature
    if (id.size() == 12 && id.compare(0, 11, "targetGroup") == 0 && id[11] >= '0' && id[11] <= '7')
    {
        if (CreatureObject *const creature = Game::getPlayerCreature())
            GroupObject::targetGroupMember(*creature, id[11] - '0');
        return true;
    }
    // "editBiography": the administrator's biography editor (WS_BiographyEdit) asks for the biography of the player the parameter
    // names (SwgCuiBiographyEdit::requestBiography with the CachedNetworkId made from the parameter text); the route answers true, with or without the window
    if (id == "editBiography")
    {
        SwgCuiCreationSetup::openBiographyEdit(NetworkId(Unicode::wideToNarrow(params)).getValue());
        return true;
    }
    if (id == "missionBrowser")
    {
        CuiMediator *const window = CuiMediatorFactory::activateInWorkspace(cs_missionBrowser, false, true);
        if (SwgCuiMissionBrowser *const browser = dynamic_cast<SwgCuiMissionBrowser *>(window))
            browser->refreshList();
        return true;
    }

    // the window spawns of the window manager need it
    if (id == "service" || id == "ticketSubmission" || id == "harassmentMessage" || id == "harassmentMessageFromKBSearch" || id == "newMacro" || id == "missionDetails")
    {
        if (!windowManager)
            return false;
        SwgCuiHudWindowManager &wm = *windowManager;
        if (id == "service")
            spawnToggle<SwgCuiService>(wm, true, [](UIPage &page) { return SwgCuiService::create(page); }, [](SwgCuiService &) {});
        else if (id == "missionDetails")
            spawnToggle<SwgCuiMissionDetails>(wm, false, [](UIPage &page) { return SwgCuiMissionDetails::createInto(page); }, [](SwgCuiMissionDetails &) {});
        else if (id == "harassmentMessage" || id == "harassmentMessageFromKBSearch")
        {
            const bool fromSearch = id == "harassmentMessageFromKBSearch";
            spawnToggle<SwgCuiHarassmentMessage>(wm, true, [](UIPage &page) { return SwgCuiHarassmentMessage::create(page); },
                [fromSearch](SwgCuiHarassmentMessage &window) { window.setFromKnowledgeBaseSearch(fromSearch); });
        }
        else if (id == "ticketSubmission")
        {
            CuiWorkspace &workspace = wm.getWorkspace();
            CuiMediator *window = workspace.findMediatorByType(typeid(SwgCuiTicketSubmission));
            if (!window)
            {
                window = SwgCuiTicketSubmission::create(workspace.getPage());
                if (window)
                {
                    window->setSettingsAutoSizeLocation(true, true);
                    window->getPage().Center();
                    workspace.addMediator(*window);
                }
            }
            else if (window->isActive())
                return true;
            if (window)
            {
                window->activate();
                workspace.focusMediator(*window, true);
                window->setEnabled(true);
            }
        }
        else                                                                                         // newMacro
        {
            CuiWorkspace &workspace = wm.getWorkspace();
            CuiMediator *window = workspace.findMediatorByType(typeid(SwgCuiNewMacro));
            if (!window)
            {
                window = SwgCuiNewMacro::createInto(workspace.getPage());
                window->setSettingsAutoSizeLocation(true, true);
                workspace.addMediator(*window);
            }
            workspace.focusMediator(*window, true);
            window->setEnabled(true);
            window->activate();
            static_cast<SwgCuiNewMacro *>(window)->setMacro(params);
        }
        return true;
    }
    return false;
}
