// SwgCuiManager.cpp -- see SwgCuiManager.h.
#include "SwgCuiManager.h"

#include "CuiChatBubbleManager.h"
#include "CuiDamageManager.h"
#include "CuiIconManager.h"
#include "CuiInventoryManager.h"
#include "CuiIoWin.h"
#include "CuiKeymap.h"
#include "CuiLoadingManager.h"
#include "CuiLoadingPicker.h"
#include "CuiManager.h"
#include "CuiManagerManager.h"
#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "CuiMessageQueueManager.h"
#include "CuiObjectTextManager.h"
#include "CuiPersistentMessageManager.h"
#include "Emitter.h"
#include "Message.h"
#include "NetworkId.h"
#include "StringId.h"
#include "SwgCuiCoreHost.h"
#include "SwgCuiHudFactory.h"
#include "SwgCuiLoadingGround.h"
#include "SwgCuiLoadingSpace.h"
#include "SwgCuiLoginHost.h"
#include "SwgCuiLoginSetup.h"
#include "SwgCuiMediatorFactorySetup.h"
#include "UnicodeUtils.h"

#include <chrono>
#include <cstdio>
#include <thread>

const char *const SwgCuiManager::MessageNames[5] =
{
    "ConnectionServerConnectionClosed",
    "Game::SCENE_CHANGED",
    "CuiLoadingManager::FullscreenLoadingEnabled",
    "CuiLoadingManager::FullscreenLoadingDisabled",
    "ClientMfdStatusUpdateMessage"
};

namespace
{
    // the statics
    MessageDispatch::Receiver *s_listener = nullptr;
    bool s_installed = false;
    bool s_hudPending = false;                                  // the scene changed, the HUD is built by the next update
    bool s_loggedIn = false;                                    // the login chat line and the quest timers request went out
    bool s_announcingFromUpdate = false;
    bool s_loadingSpace = false;                                // the space loading page is the one in use
    bool s_previousPlanetEmpty = false;
    bool s_consoleEnabled = false;                              // never written in this build
    float s_fadeWaitSeconds = 1.0f;                             // the two 1.0 constants of the scene change waits

    const char *const kBackdrop = "Backdrop";
    const char *const kServerDisconnected = "ServerDisconnected";
    const char *const kConsole = "Console";
    const char *const kLoadingGround = "LoadingGround";
    const char *const kLoadingSpace = "LoadingSpace";

    class Listener : public MessageDispatch::Receiver
    {
    public:
        Listener() : MessageDispatch::Receiver()
        {
            for (int i = 0; i < 5; ++i)
                connectToMessage(SwgCuiManager::MessageNames[i]);
        }
        virtual ~Listener() {}
        virtual void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message);
    };

    // the wait of the scene change: Audio::alter(dt, NULL) every 5 ms for `seconds`
    void waitFading(float seconds)
    {
        SwgCuiCoreHost::Services &services = SwgCuiCoreHost::services();
        typedef std::chrono::steady_clock Clock;
        Clock::time_point last = Clock::now();
        float total = 0.0f;
        while (total < seconds)
        {
            const Clock::time_point now = Clock::now();
            const float elapsed = std::chrono::duration<float>(now - last).count();
            last = now;
            total += elapsed;
            if (services.alterAudio)
                services.alterAudio(elapsed);
            std::this_thread::sleep_for(std::chrono::milliseconds(5));  // Sleep(5)
        }
    }

    void onConnectionClosed()
    {
        SwgCuiCoreHost::Services &services = SwgCuiCoreHost::services();
        s_loggedIn = false;
        SwgCuiCoreHost::call(services.resetLoginState, "SwgCuiManager (hook not installed)");
        CuiPersistentMessageManager::clear();
        const SwgCuiLoginHost::Services &login = SwgCuiLoginHost::services();
        const bool hasScene = login.hasScene && login.hasScene();
        if (hasScene && !SwgCuiCoreHost::isSceneLoading())
        {
            CuiMediatorFactory::activate(kServerDisconnected, nullptr, true);
            SwgCuiCoreHost::call(services.scheduleSceneCleanup, "SwgCuiManager: Game::scheduleSceneCleanup (hook not installed)");
        }
    }

    void onSceneChanged()
    {
        SwgCuiCoreHost::Services &services = SwgCuiCoreHost::services();
        const SwgCuiLoginHost::Services &login = SwgCuiLoginHost::services();
        const bool hasScene = login.hasScene && login.hasScene();       // iVar3 (read when the message arrives)

        CuiMediator *const console = CuiMediatorFactory::get(kConsole, false);
        const bool consoleWasActive = console && console->isActive();   // the states word & 0x800
        const bool space = SwgCuiCoreHost::isSpaceInterface();
        CuiIconManager::setActiveStyleMap(space ? 1 : 0);
        CuiMediatorFactory::deactivateAll();
        CuiManager::raiseToTop();
        SwgCuiCoreHost::call(services.resetInventoryState, "SwgCuiManager: CuiInventoryState (hook not installed)");
        CuiMediatorFactory::deactivate(kServerDisconnected, true);
        CuiObjectTextManager::reset();

        if (!hasScene)
        {
            SwgCuiCoreHost::call(services.resetResourceIcons, "SwgCuiManager: ResourceIconManager::reset (hook not installed)");
            CuiMediatorFactory::activate(kBackdrop, nullptr, true);
            const bool singlePlayer = login.getSinglePlayer && login.getSinglePlayer();
            CuiMediatorFactory::activate(singlePlayer ? SwgCuiLoginSetup::MediatorNames::SceneSelection : SwgCuiLoginSetup::MediatorNames::AvatarSelection, nullptr, true);
            CuiManager::restartMusic(false);
        }
        else
        {
            // the backdrop goes with deactivateAll above (reaches every created mediator; the original has no Backdrop call in this branch).  A backdrop the
            // application never created is the application's to hide (CuiRuntime's createGroundScene / prepareWorldReplay).
            if (!SwgCuiCoreHost::isSameCharacterAsLast())
            {
                SwgCuiCoreHost::call(services.resetDraftSchematics, "SwgCuiManager: DraftSchematicManager::reset (hook not installed)");
                SwgCuiCoreHost::call(services.clearLastRegion, "SwgCuiManager: ClientRegionManager::clearLastRegion (hook not installed)");
                SwgCuiCoreHost::call(services.saveUserOptions, "SwgCuiManager: CurrentUserOptionManager::save (hook not installed)");
                std::string account;
                std::string cluster;
                int64_t networkId = 0;
                if (login.getPlayerLoginInfo && login.getPlayerLoginInfo(account, cluster, networkId))
                {
                    // concatenations: "profiles/" + login id + "/" + cluster + "/" + NetworkId::getValueString + ".opt"
                    const std::string fileName = "profiles/" + account + "/" + cluster + "/" + NetworkId(networkId).getValueString() + ".opt";
                    if (services.setUserOptionsFileName)
                        services.setUserOptionsFileName(fileName);
                    else
                        SwgCuiCoreHost::reportUnimplemented("SwgCuiManager: CurrentUserOptionManager::setFileName (hook not installed)");
                }
                else if (!login.getPlayerLoginInfo)
                    SwgCuiLoginHost::reportUnimplemented("SwgCuiManager: Game::getPlayerPath (SwgCuiLoginHost::getPlayerLoginInfo not installed)");
                SwgCuiCoreHost::call(services.customerServiceGameStart, "SwgCuiManager: CustomerServiceManager::gameStart (hook not installed)");
                SwgCuiCoreHost::call(services.communityGameStart, "SwgCuiManager: CommunityManager::gameStart (hook not installed)");
                SwgCuiCoreHost::call(services.chatLogGameStart, "SwgCuiManager: ChatLogManager::gameStart (hook not installed)");
                SwgCuiCoreHost::call(services.resetShipWeaponGroups, "SwgCuiManager: ShipWeaponGroupManager::reset (hook not installed)");
            }
            if (services.setActionManagerSceneType)
                services.setActionManagerSceneType(-1);
            else
                SwgCuiCoreHost::reportUnimplemented("SwgCuiManager: CuiActionManager::setSceneType (hook not installed)");
            SwgCuiHudFactory::deactivateHud();
            CuiInventoryManager::reset();
            SwgCuiCoreHost::call(services.resetAwayFromKeyboard, "SwgCuiManager: AwayFromKeyBoardManager::resetAwayFromKeyBoard (hook not installed)");
            SwgCuiCoreHost::call(services.loadClientText, "SwgCuiManager: ClientTextManager::loadUserSettings (hook not installed)");
            SwgCuiCoreHost::call(services.loadMatchMakingSettings, "SwgCuiManager: MatchMakingManager::loadUserSettings (hook not installed)");
            CuiManager::stopMusic(1.0f);
            SwgCuiCoreHost::call(services.stopSounds, "SwgCuiManager: Audio::stopSound (hook not installed)");
            waitFading(s_fadeWaitSeconds);                              // the wait of SwgCuiAvatarCreationHelper::stopMusic
            if (!s_announcingFromUpdate)
                waitFading(s_fadeWaitSeconds);                          // the explicit wait
            s_hudPending = true;
        }
        SwgCuiManager::showLoadingIfNeeded();
        if (consoleWasActive)
            CuiMediatorFactory::activate(kConsole, nullptr, true);
        if (CuiIoWin *const ioWin = CuiManager::getIoWin())
            ioWin->resetInputMaps();
        if (services.updateHudCursor)
            services.updateHudCursor(SwgCuiCoreHost::isSpaceInterface());
        else
            SwgCuiCoreHost::reportUnimplemented("SwgCuiManager: UIManager cursor set (hook not installed)");
    }

    void Listener::receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
    {
        if (message.isType(SwgCuiManager::MessageNames[0]))
            onConnectionClosed();
        else if (message.isType(SwgCuiManager::MessageNames[1]))
            onSceneChanged();
        else if (message.isType(SwgCuiManager::MessageNames[2]))
            SwgCuiManager::showLoadingScreen();
        else if (message.isType(SwgCuiManager::MessageNames[3]))
            SwgCuiManager::hideLoadingScreen();
        else if (message.isType(SwgCuiManager::MessageNames[4]))
        {
            if (SwgCuiCoreHost::services().mfdStatusUpdate)
                SwgCuiCoreHost::services().mfdStatusUpdate(message);    // after unpacking the ClientMfdStatusUpdateMessage
            else
                SwgCuiCoreHost::reportUnimplemented("SwgCuiManager: the ClientMfdStatusUpdateMessage handler (hook not installed)");
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiManager::install()
{
    SwgCuiMediatorFactorySetup::install();
    SwgCuiCoreHost::call(SwgCuiCoreHost::services().installAvatarCreationHelper, "SwgCuiManager::install: SwgCuiAvatarCreationHelper::install (hook not installed)");
    s_listener = new Listener;                                          // operator new(0xc) and the five connectToMessage calls
    SwgCuiHudFactory::install();
    s_installed = true;
    if (CuiIoWin *const ioWin = CuiManager::getIoWin())                 // the console Callback -> attachReceiver(CallbackConsole)
        ioWin->setConsoleCallback([]() { SwgCuiManager::toggleConsole(); });
}

void SwgCuiManager::remove()
{
    if (CuiIoWin *const ioWin = CuiManager::getIoWin())
        ioWin->setConsoleCallback(std::function<void()>());             // detachReceiver
    delete s_listener;                                                  // vtable slot 0 with 1
    s_listener = nullptr;
    SwgCuiCoreHost::call(SwgCuiCoreHost::services().removeAvatarCreationHelper, "SwgCuiManager::remove: SwgCuiAvatarCreationHelper::remove (hook not installed)");
    SwgCuiMediatorFactorySetup::remove();
    s_installed = false;
}

void SwgCuiManager::update(float)
{
    SwgCuiCoreHost::Services &services = SwgCuiCoreHost::services();
    // the HUD of a new scene is built by the first update after the scene change, while the scene may still be loading: has no Game::isSceneLoading test and
    // its caller (Game -> CuiManager::update -> the implementation update) runs every frame; the full-screen loading page covers it until hidden
    if (!s_hudPending)
    {
        // the interface kind changed under a running scene (the player sat down in a ship): the scene change is announced again, quietly (no second wait)
        const int hudSceneType = SwgCuiCoreHost::getHudSceneType();
        if ((SwgCuiCoreHost::isSpaceInterface() ? 1 : 0) != hudSceneType && hudSceneType != 3)
        {
            s_announcingFromUpdate = true;
            SwgCuiCoreHost::call(services.announceSceneChanged, "SwgCuiManager::update: Game::announceSceneChanged (hook not installed)");
            s_announcingFromUpdate = false;
        }
        return;
    }
    s_hudPending = false;
    const bool space = SwgCuiCoreHost::isSpaceInterface();
    if (services.setActionManagerSceneType)
        services.setActionManagerSceneType(space ? 1 : 0);
    else
        SwgCuiCoreHost::reportUnimplemented("SwgCuiManager: CuiActionManager::setSceneType (hook not installed)");
    SwgCuiHudFactory::createHud();
    if (!s_loggedIn)
    {
        s_loggedIn = true;
        // the login: the chat log date line and the quest timers request
        std::string date;
        if (services.formatCurrentDate)
            date = services.formatCurrentDate();
        else
            SwgCuiCoreHost::reportUnimplemented("SwgCuiManager::update: CuiUtils::FormatDate (hook not installed)");
        if (services.enqueueCommand)
            services.enqueueCommand("requestQuestTimersAndCounters", NetworkId::cms_invalid, Unicode::String());
        else
            SwgCuiCoreHost::reportUnimplemented("SwgCuiManager::update: ClientCommandQueue::enqueueCommand (hook not installed)");
        char line[256];
        std::snprintf(line, sizeof(line), "Logging In [%s]\n", date.c_str());
        if (services.printToChat)
            services.printToChat(line);
        else
            SwgCuiCoreHost::reportUnimplemented("SwgCuiManager::update: the chat line output (hook not installed)");
    }
    if (CuiIoWin *const ioWin = CuiManager::getIoWin())
        ioWin->resetDeadZone();
}

bool SwgCuiManager::test(std::string &)
{
    return false;
}

bool SwgCuiManager::isInstalled() { return s_installed; }

void SwgCuiManager::bindToCuiManager()
{
    CuiManager::setImplementationInstallFunctions(&SwgCuiManager::install, &SwgCuiManager::remove, &SwgCuiManager::update);
    CuiManager::setImplementationTestFunction(&SwgCuiManager::test);
    CuiManager::setUpdateStep(0x9051e0, [](float) { CuiMessageQueueManager::update(); });
    // ticks the chat bubbles (CuiChatBubbleManager::update) and the damage numbers (CuiDamageManager::update) right after
    // CuiMediator::updateAll; without them a bubble never expired
    CuiManager::setUpdateStep(0x953a50, [](float dt) { CuiChatBubbleManager::update(dt); });
    CuiManager::setUpdateStep(0x9568e0, [](float dt) { CuiDamageManager::update(dt); });
    // the CuiManagerManager steps of CuiMessageQueueManager: install (the 3rd call) and remove (the 3rd from last call)
    CuiManagerManager::setHandler(CuiManagerManager::Install, 0x9051b0, [](const CuiManagerManager::StepArgs &) { CuiMessageQueueManager::install(); });
    CuiManagerManager::setHandler(CuiManagerManager::Remove, 0x9051d0, [](const CuiManagerManager::StepArgs &) { CuiMessageQueueManager::remove(); });
    // the key / shift name texts of the controls menu (CuiKeymap): install (the 7th call) and remove.  The file reader of input/inputnames.iff
    // is CuiKeymap::setFileReader (the application's TreeFile); without one the install fails quietly and is tried again by the first user of the texts.
    CuiManagerManager::setHandler(CuiManagerManager::Install, 0x9ea920, [](const CuiManagerManager::StepArgs &) { CuiKeymap::install(); });
    CuiManagerManager::setHandler(CuiManagerManager::Remove, 0x9eaa40, [](const CuiManagerManager::StepArgs &) { CuiKeymap::remove(); });
}

void SwgCuiManager::unbindFromCuiManager()
{
    CuiMessageQueueManager::remove();
    CuiManagerManager::setHandler(CuiManagerManager::Install, 0x9051b0, CuiManagerManager::Handler());
    CuiManagerManager::setHandler(CuiManagerManager::Remove, 0x9051d0, CuiManagerManager::Handler());
    CuiManagerManager::setHandler(CuiManagerManager::Install, 0x9ea920, CuiManagerManager::Handler());
    CuiManagerManager::setHandler(CuiManagerManager::Remove, 0x9eaa40, CuiManagerManager::Handler());
    CuiManager::setUpdateStep(0x9051e0, nullptr);
    CuiManager::setUpdateStep(0x953a50, nullptr);
    CuiManager::setUpdateStep(0x9568e0, nullptr);
    CuiManager::setImplementationInstallFunctions(nullptr, nullptr, nullptr);
    CuiManager::setImplementationTestFunction(nullptr);
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiManager::showLoadingScreen()
{
    if (CuiLoadingStages::isLoadingGroundShowing())
        return;

    StringId title;
    StringId description;
    std::string screenshot;
    CuiLoadingManager::setPlanetName(SwgCuiLoginHost::services().getSceneId ? SwgCuiLoginHost::services().getSceneId() : std::string());
    const std::string planetName = CuiLoadingManager::getPlanetName();  // copied

    std::string specialTable;
    if (SwgCuiCoreHost::services().getSpecialLoadingTable)
        specialTable = SwgCuiCoreHost::services().getSpecialLoadingTable();
    const bool firstShown = CuiLoadingManager::getFirstLoadingScreenHasBeenShown();

    if (!s_loadingSpace && (!CuiLoadingPicker::isFirstLoadingScreenPending() || specialTable.empty()))
    {
        CuiLoadingPicker::pick(title, description, screenshot);
        const bool space = SwgCuiCoreHost::isSpaceSceneId(CuiLoadingManager::getPlanetName());
        const char *const name = space ? kLoadingSpace : kLoadingGround;
        CuiMediator *const mediator = CuiMediatorFactory::get(name, true);
        if (!space)
        {
            if (SwgCuiLoadingGround *const page = dynamic_cast<SwgCuiLoadingGround *>(mediator))
                if (!firstShown || s_previousPlanetEmpty)
                    page->setLoadingInfo(planetName, title, description, screenshot);
        }
        else if (SwgCuiLoadingSpace *const page = dynamic_cast<SwgCuiLoadingSpace *>(mediator))
        {
            if (!firstShown || s_previousPlanetEmpty)
                page->setupPage(planetName, title, description, screenshot);
        }
        CuiMediatorFactory::activate(name, nullptr, true);
    }
    else
    {
        // the special first loading page: the strings come from the UI file's string table (text, title and image keys)
        title = StringId(specialTable, "text");
        description = StringId(specialTable, "title");
        screenshot = Unicode::wideToNarrow(StringId(specialTable, "image").localize());
        s_loadingSpace = true;
        if (SwgCuiLoadingSpace *const page = dynamic_cast<SwgCuiLoadingSpace *>(CuiMediatorFactory::get(kLoadingSpace, true)))
            if (!firstShown || s_previousPlanetEmpty)
                page->setupPage(planetName, title, description, screenshot);
        CuiMediatorFactory::activate(kLoadingSpace, nullptr, true);
        CuiLoadingPicker::clearFirstLoadingScreenPending();
    }
    s_previousPlanetEmpty = planetName.empty();                         // planet name begin == end
}

void SwgCuiManager::hideLoadingScreen()
{
    if (!CuiLoadingStages::isLoadingGroundShowing())
        return;
    if (!s_loadingSpace)
    {
        const bool space = SwgCuiCoreHost::isSpaceSceneId(CuiLoadingManager::getPlanetName());
        CuiMediatorFactory::deactivate(space ? kLoadingSpace : kLoadingGround, true);
    }
    else
    {
        CuiMediatorFactory::deactivate(kLoadingSpace, true);
        s_loadingSpace = false;
    }
    CuiLoadingManager::setPlanetName(std::string());
}

void SwgCuiManager::showLoadingIfNeeded()
{
    const SwgCuiLoginHost::Services &login = SwgCuiLoginHost::services();
    if (!s_announcingFromUpdate && login.hasScene && login.hasScene())
        if (!CuiLoadingStages::isLoadingGroundShowing() || s_previousPlanetEmpty)
            showLoadingScreen();
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
void SwgCuiManager::toggleConsole()
{
    if (!s_consoleEnabled)
        return;
    if (CuiMediator *const console = CuiMediatorFactory::get(kConsole, true))
    {
        if (console->isActive())
            console->deactivate();
        else
            console->activate(nullptr);
    }
}

void SwgCuiManager::setConsoleEnabled(bool enabled) { s_consoleEnabled = enabled; }

MessageDispatch::Receiver *SwgCuiManager::getListener() { return s_listener; }
void SwgCuiManager::setFadeWaitSeconds(float seconds) { s_fadeWaitSeconds = seconds; }
bool SwgCuiManager::isHudPending() { return s_hudPending; }
bool SwgCuiManager::isLoggedIn() { return s_loggedIn; }
bool SwgCuiManager::isLoadingSpaceShowing() { return s_loadingSpace; }
bool SwgCuiManager::wasPreviousPlanetNameEmpty() { return s_previousPlanetEmpty; }

void SwgCuiManager::resetStateForTesting()
{
    s_hudPending = false;
    s_loggedIn = false;
    s_announcingFromUpdate = false;
    s_loadingSpace = false;
    s_previousPlanetEmpty = false;
    s_consoleEnabled = false;
    s_fadeWaitSeconds = 1.0f;
}
