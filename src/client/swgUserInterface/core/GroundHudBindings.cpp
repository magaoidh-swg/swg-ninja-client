// GroundHudBindings.cpp -- see GroundHudBindings.h.
#include "GroundHudBindings.h"
#include "GroundHudInternal.h"

#include "Camera.h"
#include "ConfigClientUserInterface.h"
#include "ConfigClientUserInterfaceChat.h"
#include "ConfigFile.h"
#include "ControllerMessageBindings.h"
#include "CommandHost.h"
#include "CuiActionManager.h"
#include "CuiConversationMenu.h"
#include "CuiIoWin.h"
#include "CuiKeymap.h"
#include "CuiManager.h"
#include "CuiManagerManager.h"
#include "CuiLoadingManager.h"
#include "CuiMediatorFactory.h"
#include "CuiMediatorHost.h"
#include "SwgCuiLoadingGround.h"
#include "CuiPreferences.h"
#include "CuiSettings.h"
#include "CuiSettingsExternals.h"
#include "SwgCuiStatusGround.h"
#include "Game.h"
#include "GroundScene.h"
#include "Message.h"
#include "MiscServerClientMessages.h"
#include "NetworkId.h"
#include "PlayerMessageExternals.h"
#include "SwgCuiCommandParserUI.h"
#include "SwgCuiCoreHost.h"
#include "SwgCuiHud.h"
#include "Object.h"
#include "SwgCuiAttributeModifiers.h"
#include "SwgCuiButtonBar.h"
#include "SwgCuiToolbar.h"
#include "SwgCuiHudAction.h"
#include "SwgCuiHudFactory.h"
#include "CuiMediator.h"
#include "CuiWorkspace.h"
#include "SwgCuiHudActionGround.h"
#include "SwgCuiHudGround.h"
#include "SwgCuiHudServices.h"
#include "SwgCuiHudWindowManagerGround.h"
#include "SwgCuiGroundRadarHost.h"
#include "SwgCuiToolbarHost.h"
#include "UIManager.h"
#include "UIVolumePage.h"
#include "UnicodeUtils.h"
#include "ClientObject.h"
#include "CreatureObject.h"
#include "SwgCuiInventory.h"
#include "SwgCuiProviderHost.h"
#include "CombatHudNetStats.h"
#if defined(SWG_SPACE_HUD_BINDINGS)
#include "SpaceHudBindings.h"
#endif

#include <cstdio>
#include <map>
#include <memory>

namespace
{
    bool s_installed = false;

    // ---- the action adapters ---------------------------------------------------------------------------------------------------------------------
    class FunctionAction : public CuiAction
    {
    public:
        explicit FunctionAction(const GroundHudBindings::ActionFunction &function) : m_function(function) {}
        virtual bool performAction(const std::string &id, const Unicode::String &params) const { return m_function(id, params); }
    private:
        GroundHudBindings::ActionFunction m_function;
    };
    std::map<const void *, FunctionAction *> s_adapters;

    // ---- SwgCuiHudGround::hooks() --------------------------------------------------------------------------------------------------------------
    // The HUD owns the window manager through SwgCuiHud::WindowManager; the handle owns the ground window manager and forwards the four calls the HUD makes.
    class GroundWindowManagerHandle : public SwgCuiHud::WindowManager
    {
    public:
        explicit GroundWindowManagerHandle(SwgCuiHud &hud) : m_manager(new SwgCuiHudWindowManagerGround(hud, *hud.getWorkspace())) {}
        virtual ~GroundWindowManagerHandle() {}
        virtual void update() { m_manager->update(); }
        virtual void activate() { m_manager->activate(); }
        virtual void deactivate() { m_manager->deactivate(); }
        virtual void update(float deltaTimeSecs) { m_manager->update(deltaTimeSecs); }
        virtual void startChat(bool force) { m_manager->startChat(force); }
        SwgCuiHudWindowManagerGround &get() { return *m_manager; }
    private:
        std::unique_ptr<SwgCuiHudWindowManagerGround> m_manager;
    };

    // SwgCuiHudActionGround with its base: the base registers its ids first
    class GroundActionHandle : public SwgCuiHud::ActionHandler
    {
    public:
        GroundActionHandle(SwgCuiHud &hud, SwgCuiHudWindowManagerGround &manager) : m_base(&hud, &manager), m_ground(manager) { m_ground.setBaseRouter(&m_base); }
        virtual ~GroundActionHandle() {}
        SwgCuiHudAction &getBase() { return m_base; }
        SwgCuiHudActionGround &getGround() { return m_ground; }
    private:
        SwgCuiHudAction m_base;
        SwgCuiHudActionGround m_ground;
    };

    // the ground conversation UI of SwgCuiHudGround (new CuiConversationMenu(page), stored at +0x1e0; deleted by the HUD's destructor, update
    // asks it to follow the partner with the camera of the ground scene (dynamic_cast<GroundScene *>(Game::getScene()), getCurrentCamera)).
    // Without this binding an NPC's words and the response buttons are never shown.
    class ConversationHandle : public SwgCuiHudGround::ConversationUi
    {
    public:
        explicit ConversationHandle(UIPage &page) : m_menu(new CuiConversationMenu(page)) {}
        virtual ~ConversationHandle() { delete m_menu; }
        virtual bool isActive() const { return m_menu->isActive(); }                    // +0x14
        virtual bool updatePosition()
        {
            const GroundScene *const scene = dynamic_cast<const GroundScene *>(Game::getScene());
            const Camera *const camera = scene ? dynamic_cast<const Camera *>(scene->getCurrentCamera()) : nullptr;
            return camera && m_menu->updatePosition(camera);
        }
    private:
        CuiConversationMenu *m_menu;
    };

    void bindGroundHudHooks()
    {
        SwgCuiHudGround::Hooks &hooks = SwgCuiHudGround::hooks();
        hooks.createConversation = [](UIPage &page) -> SwgCuiHudGround::ConversationUi * { return new ConversationHandle(page); };
        hooks.createWindowManager = [](SwgCuiHud &hud) -> SwgCuiHud::WindowManager * { return new GroundWindowManagerHandle(hud); };
        hooks.createActionHandler = [](SwgCuiHud &hud) -> SwgCuiHud::ActionHandler * {
            GroundWindowManagerHandle *const manager = dynamic_cast<GroundWindowManagerHandle *>(hud.getWindowManager());
            if (!manager)
                return nullptr;
            return new GroundActionHandle(hud, manager->get());
        };
        hooks.resendMouseMove = []() { UIManager::gUIManager().SendMouseMove(); };
    }

    // ---- the CuiManagerManager steps ---------------------------------------------------------------------------------------------------------------
    void bindManagerSteps(const ConfigFile &config)
    {
        (void)config;
        CuiManagerManager::setHandler(CuiManagerManager::Install, 0x8cc0c0, [](const CuiManagerManager::StepArgs &) { CuiActionManager::install(); });
        CuiManagerManager::setHandler(CuiManagerManager::Remove, 0x8cc240, [](const CuiManagerManager::StepArgs &) { CuiActionManager::remove(); });
        // reads the two [ClientGame] keys through ConfigClientGame; the file is the client's
        static const ConfigFile *s_config = nullptr;
        s_config = &config;
        CuiManagerManager::setHandler(CuiManagerManager::Install, 0x90fa10, [](const CuiManagerManager::StepArgs &) { CuiPreferences::install(s_config); });
        CuiManagerManager::setHandler(CuiManagerManager::Remove, 0x9106d0, [](const CuiManagerManager::StepArgs &) { CuiPreferences::remove(); });
        CuiManagerManager::setHandler(CuiManagerManager::Install, 0x9ccb50, [](const CuiManagerManager::StepArgs &) { CuiSettings::install(); });
        CuiManagerManager::setHandler(CuiManagerManager::Remove, 0x9ccb70, [](const CuiManagerManager::StepArgs &) { CuiSettings::remove(); });
        CuiManagerManager::setHandler(CuiManagerManager::Update, 0x9cd340, [](const CuiManagerManager::StepArgs &args) { CuiSettings::update(args.elapsedTime); });

        // the steps of CuiManagerManager::install / remove whose state is kept elsewhere (the first pair below does nothing in the original):
        //   the second pair fills / empties the std::map of the radial menu labels (Cui::MenuInfoTypes): CuiMenuInfoTable keeps the same 94 rows as a const table
        //                        (always present; the remove step does not empty it)
        //   the third pair is the character loadout manager: install sets a flag that nothing reads; remove deletes the map that fills on
        //                        first use (CuiAvatarViewerBindings keeps that map and loads it on first use as well)
        //   the fourth pair empties the chatter list; the original install loads it again at once, here ChatterSpeech::getCommands loads it on first use
        const CuiManagerManager::Handler nothing = [](const CuiManagerManager::StepArgs &) {};
        const CuiManagerManager::Handler resetChatter = [](const CuiManagerManager::StepArgs &) { ChatterSpeech::reload(); };
        CuiManagerManager::setHandler(CuiManagerManager::Install, 0x97fd60, nothing);
        CuiManagerManager::setHandler(CuiManagerManager::Remove, 0x97fd70, nothing);
        CuiManagerManager::setHandler(CuiManagerManager::Install, 0xa02d60, nothing);
        CuiManagerManager::setHandler(CuiManagerManager::Remove, 0xa08c90, nothing);
        CuiManagerManager::setHandler(CuiManagerManager::Install, 0x9c8500, nothing);
        CuiManagerManager::setHandler(CuiManagerManager::Remove, 0x9c8510, nothing);
        CuiManagerManager::setHandler(CuiManagerManager::Install, 0xa0d800, resetChatter);
        CuiManagerManager::setHandler(CuiManagerManager::Remove, 0xa0d8f0, resetChatter);
    }

    // ---- SwgCuiCoreHost (the HUD subset of the 17 hooks SwgCuiCoreBindings leaves) -------------------------------------------------------------------
    void bindCoreHost()
    {
        SwgCuiCoreHost::Services &s = SwgCuiCoreHost::services();
        s.setActionManagerSceneType = [](int sceneType) { CuiActionManager::setSceneType(sceneType); };
        s.setCuiSettingsPrefix = [](const std::string &prefix) { CuiSettings::setPrefixString(prefix); };
        s.loadCuiSettings = []() { CuiSettings::load(); };
        s.loadCuiPreferences = []() { CuiPreferences::refreshValues(); };
        // SwgCuiManager::showLoadingScreen reads the special first loading table through ([ClientUserInterface]
        // messageOfTheDayTable; the live client config sets "live_motd"): while it is set the first loading page of the session is /SpaceLoading with that table's
        // text / title / image, every later one the planet's page
        s.getSpecialLoadingTable = []() { return ConfigClientUserInterface::getMessageOfTheDayTable(); };
        s.getGameInputMap = []() -> InputMap * { return Game::getGameInputMap(); };
        s.getInputMapKeyBinding = [](InputMap &inputMap, const std::string &commandName, Unicode::String &binding) -> bool {
            return CuiKeymap::getInputMapKeyBinding(inputMap, commandName, binding);
        };
        s.mfdStatusUpdate = [](const MessageDispatch::MessageBase &message) {                                              // for the message's source
            typedef MessageDispatch::Message<Archive::ByteStream> PayloadMessage;
            const PayloadMessage *const payload = dynamic_cast<const PayloadMessage *>(&message);
            if (!payload)
                return;
            Archive::ReadIterator ri = payload->getValue().begin();
            const ClientMfdStatusUpdateMessage update(ri);
            SwgCuiStatusGround::onMfdStatusUpdate(update);                                                                // slot 20 of the panels showing the source
        };
    }

    // ---- CuiMediatorHost: what every mediator asks of CuiSettings / CuiPreferences / the game --------------------------------------------------------------------
    void bindMediatorHostSettings()
    {
        CuiMediatorHost::Services &m = CuiMediatorHost::services();
        m.getPlayer = []() -> Object * { return Game::getPlayer(); };
        m.getShowPopupHelp = []() { return CuiPreferences::getShowPopupHelp(); };
        m.settingsClearDataForOwner = [](const std::string &owner) { CuiSettings::clearDataForOwner(owner); };
        m.settingsSaveBoolean = [](const std::string &owner, const char *name, bool value) { CuiSettings::saveBoolean(owner, name, value); };
        m.settingsLoadBoolean = [](const std::string &owner, const char *name, bool &value) { CuiSettings::loadBoolean(owner, name, value); };
        m.settingsSaveSize = [](const std::string &owner, const UISize &size) { CuiSettings::saveSize(owner, size); };
        m.settingsSaveLocation = [](const std::string &owner, const UIPoint &location) { CuiSettings::saveLocation(owner, location); };
        m.settingsLoadSize = [](const std::string &owner, UISize &size) { CuiSettings::loadSize(owner, size); };
        m.settingsLoadLocation = [](const std::string &owner, UIPoint &location) { CuiSettings::loadLocation(owner, location); };
        m.settingsSetDirty = [](bool dirty) { CuiSettings::setDirty(dirty); };
    }

    // ---- CuiSettingsExternals -------------------------------------------------------------------------------------------------------------------------
    void bindSettingsExternals()
    {
        // the server's UI actions (controller messages 0x23a, 0x43c, 0x43d: imageDesignerDesigner / Recipient, spawn / closeGroupLootLottery) reach the CuiActionManager directly
        PlayerMessageExternals::hooks().performUiAction = [](const std::string &actionId, const std::u16string &params) { CuiActionManager::performAction(actionId, Unicode::String(params.begin(), params.end())); };
        // the server's UiPlayEffect (controller message 0x401) -> CuiManager::playUiEffect
        PlayerMessageExternals::hooks().uiPlayEffect = [](const std::string &effect) { CuiManager::playUiEffect(effect); };
        CuiSettingsExternals::Hooks &h = CuiSettingsExternals::hooks();
        h.getPlayerPath = [](CuiSettingsExternals::PlayerPath &path) -> bool {                                             // Game::getPlayerPath
            return Game::getPlayerPath(path.loginId, path.clusterName, path.playerName, path.id);
        };
        h.performAction = [](const std::string &id, const std::string &params) -> bool {
            return CuiActionManager::performAction(id, Unicode::narrowToWide(params));
        };
        // CuiIoWin::setPointerInputActive ends with performAction("onPointerToggled", "") on the action manager
        CuiIoWin::services().performPointerToggledAction = []() { CuiActionManager::performAction("onPointerToggled", Unicode::String()); };
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------
bool GroundHudBindings::addAdapterAction(const std::string &id, const void *key, const ActionFunction &function)
{
    FunctionAction *adapter = nullptr;
    const std::map<const void *, FunctionAction *>::iterator existing = s_adapters.find(key);
    if (existing != s_adapters.end())
        adapter = existing->second;
    else
        adapter = new FunctionAction(function);
    const bool added = CuiActionManager::addAction(id, adapter, false);
    if (existing == s_adapters.end())
    {
        if (added)
            s_adapters[key] = adapter;
        else
            delete adapter;
    }
    return added;
}

void GroundHudBindings::removeAdapterAction(const void *key)
{
    const std::map<const void *, FunctionAction *>::iterator it = s_adapters.find(key);
    if (it == s_adapters.end())
        return;
    CuiActionManager::removeAction(it->second);
    delete it->second;
    s_adapters.erase(it);
}

void GroundHudBindings::destroyAdapters()
{
    for (std::map<const void *, FunctionAction *>::iterator it = s_adapters.begin(); it != s_adapters.end(); ++it)
    {
        CuiActionManager::removeAction(it->second);
        delete it->second;
    }
    s_adapters.clear();
}

size_t GroundHudBindings::getAdapterCount() { return s_adapters.size(); }

void GroundHudBindings::install(const ConfigFile &clientConfig)
{
    if (s_installed)
        return;
    s_installed = true;
    // the toolbar, the button bar and the buff window are VolumePages: the loader extension of that page type must exist before ui_root.ui is read (CuiManager::install)
    UIVolumePage::registerLoader();
    ConfigClientUserInterface::install(clientConfig);                              // the start of CuiManager::install
    ConfigClientUserInterfaceChat::install(clientConfig);
    bindManagerSteps(clientConfig);
    bindCoreHost();
    bindSettingsExternals();
    bindMediatorHostSettings();
    bindGroundHudHooks();
    bindHudServices(clientConfig);
    bindToolbarHost(clientConfig);
    bindRadarHost();
    bindCombatHudActions();
    bindCombatHudServices();
    bindCommandParserHost();
    bindPlayerObjectCallbacks();                                                   // PlayerObject change callbacks -> the screens
    bindChatInput();
    ControllerMessageBindings::install();                                          // ClientController::handleMessage cases 0x140 / 0x22b / 0x22c
#if defined(SWG_SPACE_HUD_BINDINGS)
    SpaceHudBindings::install();                                                   // the space HUD's SpaceHud::Host
#endif
}

bool GroundHudBindings::isInstalled() { return s_installed; }

void GroundHudBindings::installAfterManagers()
{
    // SwgCuiChatScreensSetup::installBindings (run by CuiManager::install through the mediator registrations) points the "/ui action <id> <params>" parser at CuiManagersHost; the
    // key bindings of the input map (CMD_uiInventoryClose, CMD_uiToolbarSlot00 ...) run such commands, so they reach the CuiActionManager here, after it
    SwgCuiCommandParserUI::host().performAction = [](const std::string &action, const Unicode::String &parameter) -> bool { return CuiActionManager::performAction(action, parameter); };
}

void GroundHudBindings::shutdown()
{
    ControllerMessageBindings::remove();
    destroyAdapters();
    s_installed = false;
}

std::vector<std::string> GroundHudBindings::getUnboundHooks()
{
    std::vector<std::string> result;
    {
        const SwgCuiHudServices::Services &s = SwgCuiHudServices::services();
        const char *const kLabel = "SwgCuiHudServices";
#define SWG_UNBOUND(rec, field) if (!rec.field) result.push_back(std::string(kLabel) + "::" #field)
        SWG_UNBOUND(s, getElapsedTime); SWG_UNBOUND(s, getPlayerId); SWG_UNBOUND(s, isSpace); SWG_UNBOUND(s, describeTarget); SWG_UNBOUND(s, attributeName);
        SWG_UNBOUND(s, attributeDescription); SWG_UNBOUND(s, postureTooltip); SWG_UNBOUND(s, stateText); SWG_UNBOUND(s, postureKey); SWG_UNBOUND(s, stateKey);
        SWG_UNBOUND(s, postureIconPath); SWG_UNBOUND(s, stateIconPath); SWG_UNBOUND(s, setIconStyle); SWG_UNBOUND(s, pickObject); SWG_UNBOUND(s, projectObjectBounds);
        SWG_UNBOUND(s, projectObjectCenter); SWG_UNBOUND(s, hasTerrain); SWG_UNBOUND(s, isShipMode); SWG_UNBOUND(s, getPlayerShip); SWG_UNBOUND(s, getMissionCriticalObjects);
        SWG_UNBOUND(s, isCockpitView); SWG_UNBOUND(s, getGroupMemberShips); SWG_UNBOUND(s, getLookAtTarget); SWG_UNBOUND(s, getFirstDefender); SWG_UNBOUND(s, setReticleCursor);
        SWG_UNBOUND(s, getMouseLocation); SWG_UNBOUND(s, getTargetingRange); SWG_UNBOUND(s, getMouseDragThreshold); SWG_UNBOUND(s, isReticleSuppressed); SWG_UNBOUND(s, getGameColor);
        SWG_UNBOUND(s, getSettingsPath); SWG_UNBOUND(s, setIntendedTarget); SWG_UNBOUND(s, getHudDisabled); SWG_UNBOUND(s, getTargetNothingUntargets); SWG_UNBOUND(s, getShowPlayerNames);
        SWG_UNBOUND(s, saveUserSettings);
    }
    {
        const SwgCuiToolbarHost::Services &t = SwgCuiToolbarHost::services();
        const char *const kLabel = "SwgCuiToolbarHost";
        SWG_UNBOUND(t, getInventoryVolume); SWG_UNBOUND(t, getInventoryOverloadMargin); SWG_UNBOUND(t, hasNewMail); SWG_UNBOUND(t, getQuestCount); SWG_UNBOUND(t, isHudSceneTypeSpace);
        SWG_UNBOUND(t, isSpaceScene); SWG_UNBOUND(t, showSystemStatusString); SWG_UNBOUND(t, getShowModifiersWindow); SWG_UNBOUND(t, setShowModifiersWindow);
        SWG_UNBOUND(t, getPreferencesCallback); SWG_UNBOUND(t, getKeybindingCallbackPreferences); SWG_UNBOUND(t, getKeybindingCallbackInputMap); SWG_UNBOUND(t, settingsSaveInteger);
        SWG_UNBOUND(t, settingsSaveData); SWG_UNBOUND(t, settingsLoadInteger); SWG_UNBOUND(t, settingsLoadData); SWG_UNBOUND(t, addAction); SWG_UNBOUND(t, removeAction);
        SWG_UNBOUND(t, performAction); SWG_UNBOUND(t, performDragInfo); SWG_UNBOUND(t, getInputMapCommandText); SWG_UNBOUND(t, getKeyBindingString); SWG_UNBOUND(t, hasGameInputMap);
        SWG_UNBOUND(t, playerHasCommand); SWG_UNBOUND(t, showCommandAcquiredMessage);
        SWG_UNBOUND(t, getShowNetStatus); SWG_UNBOUND(t, getShowExpMonitor); SWG_UNBOUND(t, getShowWaypointMonitor); SWG_UNBOUND(t, isDebugInfoPageEnabled); SWG_UNBOUND(t, getHudOpacity);
        SWG_UNBOUND(t, createHudMediator); SWG_UNBOUND(t, setStatusPlayer); SWG_UNBOUND(t, objectExists);
        SWG_UNBOUND(t, requestObject); SWG_UNBOUND(t, sendFakeSystemMessage);
        SWG_UNBOUND(t, getFrameNumber); SWG_UNBOUND(t, updateCombatQueueTarget); SWG_UNBOUND(t, isNestedInventory); SWG_UNBOUND(t, findSelectedInventory);
        SWG_UNBOUND(t, findInventoryByContainer); SWG_UNBOUND(t, findInventoriesByContainer); SWG_UNBOUND(t, createInventoryWindow); SWG_UNBOUND(t, setInventoryContainer);
        SWG_UNBOUND(t, setInventorySendClose); SWG_UNBOUND(t, connectWindowCallbacks); SWG_UNBOUND(t, toggleHudWindow); SWG_UNBOUND(t, routeAction);
        SWG_UNBOUND(t, focusChatInput); SWG_UNBOUND(t, startChatText);
    }
    {
        const SwgCuiGroundRadarHost::Services &r = SwgCuiGroundRadarHost::services();
        const char *const kLabel = "SwgCuiGroundRadarHost";
        SWG_UNBOUND(r, getTerrainAppearance); SWG_UNBOUND(r, getGroundRadarTerrainEnabled); SWG_UNBOUND(r, getShowRadarNPCs); SWG_UNBOUND(r, getShowGameObjectArrowsOnRadar);
        SWG_UNBOUND(r, settingsSaveInteger); SWG_UNBOUND(r, settingsLoadInteger); SWG_UNBOUND(r, settingsLoadBoolean); SWG_UNBOUND(r, addAction); SWG_UNBOUND(r, removeAction);
        SWG_UNBOUND(r, performAction); SWG_UNBOUND(r, getLastCurrentRegion);
    }
    {
        const SwgCuiCoreHost::Services &c = SwgCuiCoreHost::services();
        const char *const kLabel = "SwgCuiCoreHost";
        SWG_UNBOUND(c, setActionManagerSceneType); SWG_UNBOUND(c, setCuiSettingsPrefix); SWG_UNBOUND(c, loadCuiSettings); SWG_UNBOUND(c, loadCuiPreferences);
        SWG_UNBOUND(c, getGameInputMap); SWG_UNBOUND(c, getInputMapKeyBinding); SWG_UNBOUND(c, mfdStatusUpdate); SWG_UNBOUND(c, getSpecialLoadingTable);
    }
    {
        const SwgCuiHudGround::Hooks &h = SwgCuiHudGround::hooks();
        const char *const kLabel = "SwgCuiHudGround::hooks";
        SWG_UNBOUND(h, createWindowManager); SWG_UNBOUND(h, createActionHandler); SWG_UNBOUND(h, resendMouseMove);
    }
#undef SWG_UNBOUND
    return result;
}

std::vector<std::string> GroundHudBindings::describeHud()
{
    std::vector<std::string> lines;
    SwgCuiHud *const hud = dynamic_cast<SwgCuiHud *>(SwgCuiHudFactory::getHud());
    if (!hud)
    {
        lines.push_back("hud=none");
        return lines;
    }
    char text[160];
    lines.push_back(std::string("hud=") + (dynamic_cast<SwgCuiHudGround *>(hud) ? "HudGround" : "HudSpace"));
    lines.push_back(std::string("hudActive=") + (hud->isActive() ? "1" : "0"));
    {
        const CuiMediator *const loading = CuiMediatorFactory::get("LoadingGround", false);
        lines.push_back(std::string("loadingGroundShowing=") + (CuiLoadingStages::isLoadingGroundShowing() ? "1" : "0"));
        lines.push_back(std::string("fullscreenLoadingEnabled=") + (CuiLoadingManager::getFullscreenLoadingEnabled() ? "1" : "0"));
        lines.push_back(std::string("loadingGroundMediator=") + (loading ? (loading->isActive() ? "active" : "inactive") : "none"));
    }
    {
        std::vector<std::string> names;
        CuiMediatorFactory::getMediatorNames(names);
        std::string active;
        for (size_t i = 0; i < names.size(); ++i)
        {
            const CuiMediator *const mediator = CuiMediatorFactory::get(names[i].c_str(), false);
            if (mediator && mediator->isActive())
                active += (active.empty() ? "" : ",") + names[i];
        }
        lines.push_back("activeFactoryMediators=" + active);
    }
    lines.push_back(std::string("hudInteractive=") + (hud->isInteractive() ? "1" : "0"));
    lines.push_back(std::string("workspaceEnabled=") + (hud->getWorkspace() && hud->getWorkspace()->getEnabled() ? "1" : "0"));
    GroundWindowManagerHandle *const handle = dynamic_cast<GroundWindowManagerHandle *>(hud->getWindowManager());
    lines.push_back(std::string("windowManager=") + (handle ? "1" : "0"));
    lines.push_back(std::string("actionHandler=") + (hud->getActionHandler() ? "1" : "0"));
    if (handle)
    {
        SwgCuiHudWindowManagerGround &wm = handle->get();
        lines.push_back(std::string("windowManagerConnected=") + (wm.isConnected() ? "1" : "0"));
        struct Entry { const char *name; const CuiMediator *mediator; };
        const Entry windows[] = {
            { "radar", wm.getRadar() }, { "attributeModifiers", wm.getAttributeModifiers() }, { "status", wm.getStatus() }, { "targets", wm.getTargets() },
            { "toolbar", wm.getToolbar() }, { "buttonBar", wm.getButtonBar() }, { "combatQueue", wm.getCombatQueue() }, { "chatWindow", wm.getChatWindow() },
            { "inventory", wm.getInventory() } };
        for (size_t i = 0; i < sizeof(windows) / sizeof(windows[0]); ++i)
        {
            std::snprintf(text, sizeof(text), "window.%s=%d active=%d", windows[i].name, windows[i].mediator ? 1 : 0, windows[i].mediator && windows[i].mediator->isActive() ? 1 : 0);
            lines.push_back(text);
        }
    }
    // the inventory window opens on the player's inventory (SwgCuiInventory::performActivate needs the player from the
    // provider host, then sets CreatureObject::getInventory into its container mediator)
    {
        Object *const player = Game::getPlayer();
        ClientObject *const clientPlayer = player ? player->asClientObject() : nullptr;
        lines.push_back(std::string("providerClientPlayer=") + (clientPlayer && SwgCuiProviderHost::get().getClientPlayer() == clientPlayer ? "1" : "0"));
        CreatureObject *const creature = clientPlayer ? clientPlayer->asCreatureObject() : nullptr;
        ClientObject *const playerInventory = creature ? creature->getInventory() : nullptr;
        lines.push_back(std::string("playerInventory=") + (playerInventory ? playerInventory->getNetworkId().getValueString() : std::string()));
        // the inventory key / button: SwgCuiHudWindowManager::toggleInventory with no object
        SwgCuiInventory *inventory = nullptr;
        if (handle)
        {
            SwgCuiHudWindowManagerGround &wm = handle->get();
            wm.toggleInventory(NetworkId::cms_invalid);
            inventory = dynamic_cast<SwgCuiInventory *>(wm.getInventory());
        }
        if (inventory && inventory->isActive())
        {
            inventory->update(0.0f);   // the "container destroyed" check of the first frame
            const ClientObject *const shown = inventory->getContainerObject();
            lines.push_back(std::string("inventoryWindowContainer=") + (shown ? shown->getNetworkId().getValueString() : std::string()));
            lines.push_back(std::string("inventoryWindowShowsPlayerInventory=") + (shown && shown == playerInventory ? "1" : "0"));
            handle->get().toggleInventory(NetworkId::cms_invalid);
        }
        else
            lines.push_back("inventoryWindowContainer=none");
    }
    // the Game loop feeds the NetStatus window's bandwidth sample every frame
    std::snprintf(text, sizeof(text), "netStatsUpdates=%d", CombatHud::NetStats::getUpdateCount());
    lines.push_back(text);
    std::snprintf(text, sizeof(text), "actions.global=%d", CuiActionManager::getActionCount(-1));
    lines.push_back(text);
    std::snprintf(text, sizeof(text), "actions.scene%d=%d", CuiActionManager::getSceneType(), CuiActionManager::getActionCount(CuiActionManager::getSceneType()));
    lines.push_back(text);
    const std::vector<std::string> unbound = getUnboundHooks();
    for (size_t i = 0; i < unbound.size(); ++i)
        lines.push_back("unbound=" + unbound[i]);
    return lines;
}
