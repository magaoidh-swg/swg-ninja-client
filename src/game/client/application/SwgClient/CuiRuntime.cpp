// CuiRuntime.cpp -- see CuiRuntime.h.
#include "UiScale.h"   // [ClientImprovements] uiScale (improvement)
#include "CuiRuntime.h"
#include "RuntimeProbe.h"
#include "Os.h"
#include "ExamineMessages.h"
#include "DraftSchematicInfo.h"

// winsock2.h has to come before anything that includes windows.h
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include "ApplicationVersion.h"
#include "AuctionManagerClient.h"
#include "AuctionManagerClientBinding.h"
#include "ClientGameHosts.h"
#include "Clock.h"
#include "ConfigFile.h"
#include "CuiAvatarViewerBindings.h"
#include "CuiBackdrop.h"
#include "CuiDialogsSetup.h"
#include "CuiFadeProbe.h"
#include "CuiRenderCheck.h"
#include "CreationFlowBindings.h"
#include "CuiCharacterHairManager.h"
#include "TangibleObject.h"
#include "CuiCachedAvatarManager.h"
#include "CuiModifierManager.h"
#include "ClientImageDesignerManager.h"
#include "ClientObject.h"
#include "ClientProceduralTerrainAppearance.h"
#include "Controller.h"
#include "ControllerPayloads.h"
#include "ControllerWirePayload.h"
#include "ClientTextManager.h"
#include "CommunityManager.h"
#include "CommunityManagerBinding.h"
#include "ClientScreenHosts.h"
#include "CraftResultManagerHost.h"
#include "CuiAuctionManager.h"
#include "CuiChatRoomBindings.h"
#include "CombatFlowBindings.h"
#include "ConfigClientGame.h"
#include "CuiCombatBindings.h"
#include "DatapadExternals.h"
#include "CraftingManagerHost.h"
#include "CreatureObject.h"
#include "CuiChatBindings.h"
#include "CuiCraftManager.h"
#include "CuiResourceManager.h"
#include "CuiSurveyManager.h"
#include "CuiInventoryManager.h"
#include "CuiIoWin.h"
#include "CuiLayer.h"
#include "CuiLoadingManager.h"
#include "CuiLoginManager.h"
#include "CuiLoginNetwork.h"
#include "CuiManager.h"
#include "CuiManagerManager.h"
#include "CuiMediatorFactory.h"
#include "CuiMediatorHost.h"
#include "CuiMessageBox.h"
#include "CuiSelfTestServer.h"
#include "CuiServiceBindings.h"
#include "CuiWidgets3dBindings.h"
#include "CuiWidget3dObjectListViewer.h"
#include "CuiWidgetGroundRadarSetup.h"
#include "CuiWidgetGroundRadarTerrainBinding.h"
#include "OverheadMapHost.h"
#include "DirectInput.h"
#include "ExitChain.h"
#include "GroundHudBindings.h"
#include "Game.h"
#include "MemoryManager.h"
#include "SwgCuiCommandParserDefault.h"
#include "CuiPreferences.h"
#include "CombatHudNetStats.h"
#include "GameCamera.h"
#include "GameMessages.h"
#include "GameMessageRouter.h"
#include "GameNetwork.h"
#include "GameNetworkBindings.h"
#include "GameNetworkExternals.h"
#include "GroundSceneReceiver.h"
#include "GraphicsApi.h"
#include "IoWinManager.h"
#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "SkeletalAppearance2.h"
#include "UIPage.h"
#include "UnicodeUtils.h"
#include "WalkSeams.h"
#include "PlayerControlExternals.h"
#include "PlayerMessageBindings.h"
#include "CameraExternals.h"
#include "UITextbox.h"
#include "UIImage.h"
#include "UIPie.h"
#include "UIText.h"
#include "GroundScene.h"
#include "ResourceTypeManager.h"
#include "LocalMachineOptionManager.h"
#include "Log.h"
#include "LoginConnection.h"
#include "LoginMessages.h"
#include "MatchMakingManager.h"
#include "MouseCursor.h"
#include "NetworkId.h"
#include "Object.h"
#include "ObjControllerMessages.h"
#include "ObjectTemplateList.h"
#include "Random.h"
#include "Receiver.h"
#include "Transceiver.h"
#include "SlottedContainer.h"
#include "StringId.h"
#include "CuiSystemMessageManager.h"
#include "SwgCuiAvatarCreationHelper.h"
#include "SwgCuiCreationHost.h"
#include "SwgCuiCustomizationHost.h"
#include "SwgCuiCoreBindings.h"
#include "SwgCuiCoreHost.h"
#include "ConfigClientUserInterface.h"
#include "SwgCuiLoadingGround.h"
#include "SwgCuiLoadingSpace.h"
#include "SwgCuiCredits.h"
#include "SwgCuiStatMigration.h"
#include "PlayerCreationManager.h"
#include "ProfileRoot.h"
#include "UIComposite.h"
#include "SwgCuiLoginConfig.h"
#include "SwgCuiLoginHost.h"
#include "SwgCuiLoginSetup.h"
#include "SwgCuiImageDesignerHost.h"
#include "SwgCuiManager.h"
#include "SwgCuiResourceHost.h"
#include "SwgCuiResourceSetup.h"
#include "SwgCuiStructureBindings.h"
#include "SwgCuiStructureHost.h"
#include "SwgCuiToolbarHost.h"
#include "TerrainObject.h"
#include "TreeFile.h"
#include "UIListbox.h"
#include "UIManager.h"
#include "CuiActionManager.h"
#include "SwgCuiHud.h"
#include "SwgCuiHudFactory.h"
#include "SwgCuiSpaceZoneMap.h"
#include "SwgCuiAllTargetsSpace.h"
#include "SwgCuiHudSpace.h"
#include "SwgCuiHudWindowManagerSpace.h"
#include "UIWidget.h"
#include <typeinfo>
#include "UIMenuSetup.h"
#include "UITable.h"
#include "UITableModelDefault.h"
#include "Vector.h"
#include "WorldReplay.h"
#include "clientGraphics/Graphics.h"


#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <memory>
#include <system_error>
#include <vector>

namespace
{
    void leaveIntro();                                   // Intro::leaveIntro (below)

    // ---------------------------------------------------------------------------------------------------------------------------------------------------
    // the ping socket of CuiLoginManager (a UDP datagram socket on an ephemeral port; non blocking)
    class PingSocket
    {
    public:
        PingSocket() : m_socket(INVALID_SOCKET)
        {
            WSADATA data;
            m_started = WSAStartup(MAKEWORD(2, 2), &data) == 0;
            if (!m_started)
                return;
            m_socket = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
            if (m_socket == INVALID_SOCKET)
                return;
            sockaddr_in local = {};
            local.sin_family = AF_INET;
            local.sin_addr.s_addr = htonl(INADDR_ANY);
            local.sin_port = 0;
            u_long nonBlocking = 1;
            ioctlsocket(m_socket, FIONBIO, &nonBlocking);
            if (::bind(m_socket, reinterpret_cast<sockaddr *>(&local), sizeof(local)) != 0)
            {
                closesocket(m_socket);
                m_socket = INVALID_SOCKET;
            }
        }
        ~PingSocket()
        {
            if (m_socket != INVALID_SOCKET)
                closesocket(m_socket);
            if (m_started)
                WSACleanup();
        }
        bool isValid() const { return m_socket != INVALID_SOCKET; }

        bool canRead() const
        {
            if (m_socket == INVALID_SOCKET)
                return false;
            fd_set readSet;
            FD_ZERO(&readSet);
            FD_SET(m_socket, &readSet);
            timeval none = { 0, 0 };
            return select(0, &readSet, nullptr, nullptr, &none) > 0;
        }

        // the byte count; 0 for nothing; -1 for "connection reset" (an ICMP port unreachable of an earlier ping)
        int receive(std::string &fromHost, unsigned short &fromPort, void *buffer, int size)
        {
            sockaddr_in from = {};
            int fromLength = sizeof(from);
            const int got = recvfrom(m_socket, static_cast<char *>(buffer), size, 0, reinterpret_cast<sockaddr *>(&from), &fromLength);
            if (got == SOCKET_ERROR)
                return WSAGetLastError() == WSAECONNRESET ? -1 : 0;
            char text[INET_ADDRSTRLEN] = {};
            InetNtopA(AF_INET, &from.sin_addr, text, sizeof(text));
            fromHost = text;
            // the clusters are keyed by the address the login server gave (a host name such as login.example.org): an answer from its resolved address is reported
            // under that name (the original's Address class resolves the name once and compares addresses)
            const std::map<std::string, std::string>::const_iterator name = m_namesByAddress.find(fromHost);
            if (name != m_namesByAddress.end())
                fromHost = name->second;
            fromPort = ntohs(from.sin_port);
            return got;
        }

        void send(const std::string &host, unsigned short port, const void *data, int size)
        {
            if (m_socket == INVALID_SOCKET)
                return;
            sockaddr_in to = {};
            to.sin_family = AF_INET;
            to.sin_port = htons(port);
            if (InetPtonA(AF_INET, host.c_str(), &to.sin_addr) != 1)
            {
                // a host name: resolved once (getaddrinfo, IPv4) and remembered both ways
                std::map<std::string, in_addr>::const_iterator known = m_resolved.find(host);
                if (known == m_resolved.end())
                {
                    addrinfo hints = {};
                    hints.ai_family = AF_INET;
                    hints.ai_socktype = SOCK_DGRAM;
                    addrinfo *result = nullptr;
                    in_addr address = {};
                    if (getaddrinfo(host.c_str(), nullptr, &hints, &result) == 0 && result)
                    {
                        address = reinterpret_cast<const sockaddr_in *>(result->ai_addr)->sin_addr;
                        freeaddrinfo(result);
                    }
                    known = m_resolved.insert(std::make_pair(host, address)).first;
                    char text[INET_ADDRSTRLEN] = {};
                    InetNtopA(AF_INET, &address, text, sizeof(text));
                    if (address.s_addr != 0)
                        m_namesByAddress[text] = host;
                }
                if (known->second.s_addr == 0)
                    return;
                to.sin_addr = known->second;
            }
            sendto(m_socket, static_cast<const char *>(data), size, 0, reinterpret_cast<sockaddr *>(&to), sizeof(to));
        }

    private:
        SOCKET m_socket;
        bool m_started;
        std::map<std::string, in_addr> m_resolved;               // host name -> address (an unresolvable name maps to 0 and is not pinged)
        std::map<std::string, std::string> m_namesByAddress;     // "a.b.c.d" -> the host name it was resolved from
    };

    // ---------------------------------------------------------------------------------------------------------------------------------------------------
    struct Runtime
    {
        Runtime() : files(nullptr), config(nullptr), scene(nullptr), singlePlayer(false), characterSelected(false), sceneReadySent(false) {}
        const TreeFile *files;
        const ConfigFile *config;
        std::unique_ptr<CuiLoginNetwork> network;
        std::unique_ptr<PingSocket> ping;
        GroundScene *scene;
        bool singlePlayer;
        bool characterSelected;
        bool sceneReadySent;
        std::string currentScreen;
        std::string versionText;
    };
    Runtime *s_runtime = nullptr;
    bool s_installed = false;
    CuiSelfTestServer *s_server = nullptr;               // --cui-selftest-server
    std::string s_selfTestScratch;                       // the self test's temp directory (a run without a profile root): removed by shutdown

    bool readUiFile(const TreeFile &files, const std::string &name, std::string &text)
    {
        std::vector<uint8_t> bytes;
        if (!files.open(name, bytes) && !files.open("ui/" + name, bytes))
            return false;
        text.assign(bytes.begin(), bytes.end());
        const size_t nul = text.find('\0');
        if (nul != std::string::npos)
            text.resize(nul);
        return true;
    }

    CuiMessageBox *box(void *handle) { return static_cast<CuiMessageBox *>(handle); }
    UIString ui(const Unicode::String &text) { return UIString(text.begin(), text.end()); }

    // the collaborators of the CuiIoWin that the client application owns
    void bindIoWinServices()
    {
        CuiIoWin::Services &s = CuiIoWin::services();
        s.getElapsedTime = []() { return Game::getElapsedTime(); };
        s.isGameSceneActive = []() { return Game::hasScene(); };
        s.hasGroundScene = []() { return dynamic_cast<GroundScene *>(Game::getScene()) != nullptr; };
        s.getInvertMouseLook = []() { return GroundScene::getInvertMouse(); };
        s.drawGroundSceneOverlays = []() {                                                                    // the camera's screen effects, the overhead map
            if (const GroundScene *const scene = dynamic_cast<const GroundScene *>(Game::getScene()))
                scene->drawOverlays();
        };
        s.isHudSceneTypeSpace = []() { return Game::isSpace(); };
        // the ground scene's input map and the first person test of the camera for the mouse look and the key claims
        s.getGameInputMap = []() -> InputMap * { return Game::getGameInputMap(); };
        s.isFirstPerson = []() { return Game::isViewFirstPerson(); };
        s.isScreenCenterFixed = []() { return Game::isViewFirstPerson(); };                                   // CuiIoWin::getScreenCenter
        // the NetworkStatusManager listener of CuiManager answers the tutorial request "changeMouseMode" with a reliable NewbieTutorialResponse
        CuiManager::networkStatusHooks().sendNewbieTutorialResponse = [](const std::string &response) {
            if (GameNetwork::isInstalled())
                GameNetwork::send(NewbieTutorialResponse(response), true);                                    // ctor, GameNetwork::send
        };
        // the player's controller and the chase camera read the CUI state: the pointer is visible, the mouse look state
        PlayerControlExternals::hooks().gameCursorVisible = []() { return CuiManager::getPointerInputActive(); };
        CameraExternals::hooks().gameGetCursorMode = []() { return static_cast<int>(CuiIoWin::getMouseLookState()); };
        CameraExternals::hooks().preferencesIsTurnStrafe = []() { return CuiPreferences::isTurnStrafe(); };
        CameraExternals::hooks().preferencesGetUseModelessInterface = []() { return CuiPreferences::getUseModelessInterface(); };
        // FreeChaseCamera::setCameraMode tells the player which camera mode is on: ui:chase_camera_on / ui:chase_camera_off as a system
        // message, CuiSystemMessageManager::sendFakeSystemMessage(text, false)
        CameraExternals::hooks().announceCameraMode = [](int mode) { CuiSystemMessageManager::sendFakeSystemMessage(StringId("ui", mode ? "chase_camera_on" : "chase_camera_off").localize(), false); };
        // the mouse look of the scene: the smoothing and the flags
        GroundScene::MouseLookServices &look = GroundScene::mouseLookServices();
        look.getSmoothing = []() -> double {
            const double inertia = CuiManager::getCameraInertia();
            if (CuiManager::getPointerInputActive())
                return inertia + inertia;
            if (CuiIoWin::getDeadZoneSize() == 0)
                return 0.0;
            // the first person view selects the CuiPreferences value, else the camera inertia
            if (Game::isViewFirstPerson())
                return static_cast<double>(CuiPreferences::getFirstPersonCameraInertia());
            return inertia;
        };
        look.getYawLocked = []() { return CuiManager::getPointerMotionCapturedByUiX(); };
        look.getPitchLocked = []() { return CuiManager::getPointerMotionCapturedByUiY(); };
    }

    void bindMediatorHost()
    {
        CuiMediatorHost::Services &s = CuiMediatorHost::services();
        s.getElapsedTime = []() { return Game::getElapsedTime(); };
    }

    // CuiCachedAvatarManager::install connects two callbacks: to CreatureObject::Messages::PlayerSetup (a player character was set up: dirty) and to
    // ClientObject::Messages::AddedToContainer (dirty when the container, the pair's first object, is the local player: the equipment or the inventory changed); the manager's update
    // step then writes the cached avatar of the played character once per change
    // (profiles/<account>/<cluster>/<id>.ca + the character list), which the character select screen shows without logging in
    class CachedAvatarCallbacks
    {
    public:
        CachedAvatarCallbacks()
        {
            m_callback.connect(*this, &CachedAvatarCallbacks::addedToContainer, static_cast<ClientObject::Messages::AddedToContainer *>(nullptr));
            m_callback.connect(*this, &CachedAvatarCallbacks::playerSetup, static_cast<CreatureObject::Messages::PlayerSetup *>(nullptr));
        }
        ~CachedAvatarCallbacks()
        {
            m_callback.disconnect(*this, &CachedAvatarCallbacks::addedToContainer, static_cast<ClientObject::Messages::AddedToContainer *>(nullptr));
            m_callback.disconnect(*this, &CachedAvatarCallbacks::playerSetup, static_cast<CreatureObject::Messages::PlayerSetup *>(nullptr));
        }
        void playerSetup(const CreatureObject &) { CuiCachedAvatarManager::onPlayerSetup(); }
        void addedToContainer(const ClientObject::Messages::ContainerMsg &message) { CuiCachedAvatarManager::onAddedToContainer(static_cast<const Object *>(message.first) == Game::getPlayer()); }
    private:
        MessageDispatch::Callback m_callback;
    };
    CachedAvatarCallbacks *s_cachedAvatarCallbacks = nullptr;

    // GameNetwork + Game statics + CuiMessageBox + UITable / UIListbox + the ping socket + objects: the SwgCuiLoginHost::services() of the login / character-select screens
    void bindLoginHost()
    {
        SwgCuiLoginHost::Services &h = SwgCuiLoginHost::services();
        Runtime &r = *s_runtime;

        // ---- GameNetwork --------------------------------------------------------------------------------------------------------------------------------
        h.connectToLoginServer = [](const std::string &host, unsigned short port) { s_runtime->network->connectLoginServer(host, port); };
        h.disconnectLoginServer = []() { s_runtime->network->disconnectLoginServer(); };
        h.disconnectConnectionServer = []() { s_runtime->network->disconnectConnectionServer(); };
        h.hasLoginServerConnection = []() { return s_runtime->network->hasLoginServerConnection(); };
        h.isConnectedToConnectionServer = []() { return s_runtime->network->isConnectedToConnectionServer(); };
        h.connectToConnectionServer = [](const std::string &address, unsigned short port, const std::string &name) { s_runtime->network->connectConnectionServer(address, port, name); };
        h.setLoginUserName = [](const std::string &name) { s_runtime->network->setUserName(name); };
        h.setLoginPassword = [](const std::string &password) { s_runtime->network->setPassword(password); };
        h.getLoginUserName = []() { return s_runtime->network->getUserName(); };
        // CuiLoginManager::createCreature builds the preview CreatureObject (ObjectTemplateList + CreatureObject + the cached avatar / default loadout)
        // through the object hooks, and the avatar page's viewer hooks drive the CuiWidget3dObjectListViewer (CuiAvatarViewerBindings.cpp)
        CuiAvatarViewerBindings::setFiles(r.files);
        CuiAvatarViewerBindings::bindLoginHost();
        CreationFlowBindings::install(*r.config, r.files);
        h.setCharacterSelectedFlag = [](bool b) {
            s_runtime->characterSelected = b;
            GameNetwork::setAcceptSceneCommand(b);                                                             // GameNetwork +0x54 (accept the scene command)
        };
        h.send = [](const GameNetworkMessage &message, bool reliable) { s_runtime->network->send(message, reliable); };

        // ---- Game statics -------------------------------------------------------------------------------------------------------------------------------
        h.getSinglePlayer = []() { return s_runtime->singlePlayer; };
        h.setSinglePlayer = [](bool b) { s_runtime->singlePlayer = b; };
        h.getGameMode = []() { return Game::getInstallArgument(); };                                          // the install argument (1 disables the cancel button)
        h.hasScene = []() { return Game::hasScene(); };
        h.quitScene = []() { Game::cleanupScene(); };
        h.getTimeMs = []() { return Clock::timeMs(); };
        h.random = []() { return static_cast<int>(Random::random()); };
        h.getLanguage = []() { return UIManager::gUIManager().GetLocale(); };                                 // UIManager +0xf0
        h.getGameFeatureBits = []() { return Game::getGameFeatureBits(); };
        h.getVersionString = []() { return s_runtime->versionText; };
        h.getSceneId = []() { return Game::getSceneId(); };
        h.getPlayerCreature = []() -> void * { return static_cast<Object *>(Game::getPlayerCreature()); };
        if (!s_cachedAvatarCallbacks)
            s_cachedAvatarCallbacks = new CachedAvatarCallbacks;
        // the avatar page's "ClientMachine options save" (writes swgemu_machineoptions.iff: the cluster / avatar the next start offers), the local time zone
        // of the cluster list (Clock::getTimeZoneSeconds) and the ConnectionClosed of the LOGIN connection (dynamic_cast<LoginConnection *> of the
        // emitter), which sends the cluster page back to the avatar list
        h.saveMachineOptions = []() { if (LocalMachineOptionManager::isInstalled()) LocalMachineOptionManager::save(); };
        h.getLocalTimeZoneOffset = []() { return Clock::getTimeZoneSeconds(); };
        h.isLoginConnection = [](const MessageDispatch::Emitter &emitter) { return dynamic_cast<const LoginConnection *>(&emitter) != nullptr; };

        // transitions (CuiTransition: activate the target, then deactivate the source) -
        h.startTransition = [](const std::string &from, const std::string &to) {
            CreationFlowBindings::transition(from, to);
            s_runtime->currentScreen = to;
        };
        h.openNextIoWinAfterSplash = []() {                                                                   // SwgCuiSplash::finish: the login state follows
            leaveIntro();                                                                                     // the Intro IoWin is left at once
            s_runtime->currentScreen = SwgCuiLoginSetup::MediatorNames::LoginScreen;
        };

        // ---- CuiMessageBox ------------------------------------------------------------------------------------------------------------------------------
        h.createInfoBox = [](const Unicode::String &text) -> void * { return CuiMessageBox::createInfoBox(ui(text)); };
        h.createCancelBox = [](const Unicode::String &text) -> void * { return CuiMessageBox::createMessageBox(ui(text), CuiMessageBox::GBT_Cancel); };
        h.createPlainBox = [](const Unicode::String &text) -> void * { return CuiMessageBox::createMessageBox(ui(text)); };
        h.createWaitingBox = [](const Unicode::String &text) -> void * { return CuiMessageBox::createWaitingBox(ui(text)); };
        h.killBox = [](void *handle) { if (handle) box(handle)->closeMessageBox(); };
        h.setBoxText = [](void *handle, const Unicode::String &text) { if (handle) box(handle)->setText(ui(text), true); };
        h.setBoxRunner = [](void *handle, bool enabled) { if (handle) box(handle)->setRunner(enabled, true); };
        h.connectBoxMessages = [](void *handle, MessageDispatch::Receiver &receiver) { if (handle) box(handle)->connectToMessages(receiver); };
        h.boxOfMessage = [](const MessageDispatch::MessageBase &message) -> void * {
            const CuiMessageBox::BoxMessage *const boxMessage = dynamic_cast<const CuiMessageBox::BoxMessage *>(&message);
            return boxMessage ? const_cast<CuiMessageBox *>(boxMessage->getMessageBox()) : nullptr;
        };
        h.boxMessageKind = [](const MessageDispatch::MessageBase &message) -> SwgCuiLoginHost::BoxMessageKind {
            if (dynamic_cast<const CuiMessageBox::CompletedMessage *>(&message))
                return SwgCuiLoginHost::BMK_derived;
            if (dynamic_cast<const CuiMessageBox::BoxMessage *>(&message))
                return SwgCuiLoginHost::BMK_closed;
            return SwgCuiLoginHost::BMK_notABoxMessage;
        };
        h.boxResultIsOk = [](void *handle) { return handle && box(handle)->completedAffirmative(); };

        // ---- UITable / UIListbox -----------------------------------------------------------------------------------------------------------------------
        h.tableGetModel = [](UIWidget &w) -> UITableModelDefault * {
            UITable *const table = dynamic_cast<UITable *>(&w);
            return table ? dynamic_cast<UITableModelDefault *>(table->GetTableModel()) : nullptr;             // *(table + 0x120)
        };
        h.tableGetLastSelectedRow = [](UIWidget &w) { UITable *const t = dynamic_cast<UITable *>(&w); return t ? static_cast<int>(t->GetLastSelectedRow()) : -1; };
        h.tableSelectRow = [](UIWidget &w, int row) { if (UITable *const t = dynamic_cast<UITable *>(&w)) t->SelectRow(row); };
        h.tableSetIgnoreDataChanges = [](UIWidget &w, bool b) { if (UITable *const t = dynamic_cast<UITable *>(&w)) t->SetIgnoreDataChanges(b); };
        h.tableSetIgnoreSortingChanges = [](UIWidget &w, bool b) { if (UITable *const t = dynamic_cast<UITable *>(&w)) t->SetIgnoreSortingChanges(b); };
        h.tableLink = [](UIWidget &w) { w.Link(); };                                                          // UIBaseObject::Link slot 26
        h.listboxGetSelectedIndex = [](UIWidget &w) { UIListbox *const l = dynamic_cast<UIListbox *>(&w); return l ? static_cast<int>(l->GetSelectionIndex()) : -1; };
        h.listboxSelectIndex = [](UIWidget &w, int index) { if (UIListbox *const l = dynamic_cast<UIListbox *>(&w)) l->SetSelectionIndex(index); };

        // ---- the ping socket ---------------------------------------------------------------------------------------------------------------------------
        r.ping.reset(new PingSocket);
        if (r.ping->isValid())
        {
            h.pingSocketCanRead = []() { return s_runtime->ping->canRead(); };
            h.pingSocketReceive = [](std::string &host, unsigned short &port, void *buffer, int size) { return s_runtime->ping->receive(host, port, buffer, size); };
            h.pingSocketSend = [](const std::string &host, unsigned short port, const void *data, int size) { s_runtime->ping->send(host, port, data, size); };
        }

        // ---- objects ------------------------------------------------------------------------------------------------------------------------------------
        h.lookUpObjectTemplateName = [](uint32_t crc) -> std::string {
            const ObjectTemplateList::ConstCharCrcString name = ObjectTemplateList::lookUp(crc);
            return name.text;
        };
        h.isTerrainFileValid = [](const std::string &name) { return s_runtime->files->exists(name); };      // TreeFile::exists
        h.logWarning = [](const std::string &text) { Log::write("SwgCuiLogin: %s", text.c_str()); };
    }

    // What the image designer windows (SwgCuiImageDesignerDesigner / Recipient) read from Game and the paper doll factory.  The info box (CuiMessageBox
    // the system message (CuiSystemMessageManager), the money and skill (SkillManager) queries are the default host's.
    // The paper dolls, the combat test (both windows' update call on the player's creature and then on the other player's) and the doll's detail level are the
    // default host's too (the library links the creation screens, CuiCombatManager and the skeletal appearance).
    class ImageDesignerHost : public SwgCuiImageDesignerHost
    {
    public:
        virtual Object *getPlayer() { return Game::getPlayer(); }
        virtual CreatureObject *getPlayerCreature() { return Game::getPlayerCreature(); }
        virtual bool getSinglePlayer() { return Game::getSinglePlayer(); }
    };
    ImageDesignerHost s_imageDesignerHost;

    // The empty hopper request of CuiResourceManager::emptyHopper: a new MessageQueueResourceEmptyHopper is
    // appended to the player's controller (Object +0x2c) as message 0xED (CM_clientResourceHarvesterEmptyHopper), value 0, flags 0x83 (SEND | RELIABLE | DEST_SERVER)
    // through Controller::appendMessage; NetworkController::conclude sends it (ControllerWireBridge packs the wire value with the original's layout).
    class ResourceHost : public SwgCuiResourceHost
    {
    public:
        virtual bool sendEmptyHopper(const NetworkId &player, const NetworkId &harvester, const NetworkId &resource, int amount, bool discard, uint8_t sequence)
        {
            Object *const playerObject = Game::getPlayer();                                                   // the caller tested it
            Controller *const controller = playerObject ? playerObject->getController() : nullptr;
            if (!controller)
                return false;
            std::shared_ptr<ResourceEmptyHopperData> data(new ResourceEmptyHopperData);
            // 8 = the player's id (Object +0x20), +0x10 = the harvester
            data->player = player.getValue();                                                                  // +8
            data->harvester = harvester.getValue();                                                            // +0x10
            data->resource = resource.getValue();                                                              // +0x18
            data->quantity = static_cast<uint32_t>(amount);                                                    // +0x20
            data->discard = discard ? 1 : 0;                                                                   // +0x24
            data->sequence = sequence;                                                                         // +0x25
            controller->appendMessage(0xED, 0.0f, new MessageQueueWirePayload(0xED, data), 0x83);
            return true;
        }
    };
    ResourceHost s_resourceHost;

    // SwgCuiHudWindowManagerGround::update reads TerrainObject::getInstance and casts its appearance (dynamic_cast, RTTI)
    ClientProceduralTerrainAppearance *getProceduralTerrainAppearance()
    {
        TerrainObject *const terrain = TerrainObject::getInstance();
        return terrain ? dynamic_cast<ClientProceduralTerrainAppearance *>(terrain->getAppearance()) : nullptr;
    }

    // CuiLoadingManager's FullscreenLoadingEnabled / Disabled messages show and hide the "LoadingGround" page.  SwgCuiManager's listener does this in the original
    // this receiver is only the fallback when SwgCuiManager was not installed by CuiManager::install.
    class LoadingScreenReceiver : public MessageDispatch::Receiver
    {
    public:
        LoadingScreenReceiver() : MessageDispatch::Receiver()
        {
            connectToEmitter(CuiLoadingManager::getEmitter(), CuiLoadingManager::Messages::FullscreenLoadingEnabled);
            connectToEmitter(CuiLoadingManager::getEmitter(), CuiLoadingManager::Messages::FullscreenLoadingDisabled);
        }
        virtual void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
        {
            if (message.isType(CuiLoadingManager::Messages::FullscreenLoadingEnabled))
            {
                CuiMediatorFactory::activate(SwgCuiLoginSetup::MediatorNames::LoadingGround, nullptr, true);
                if (SwgCuiLoadingGround *const page = dynamic_cast<SwgCuiLoadingGround *>(CuiMediatorFactory::get(SwgCuiLoginSetup::MediatorNames::LoadingGround, false)))
                {
                    SwgCuiLoginHost::reportUnimplemented("CuiLoadingManager datatable picker: no loading row is chosen (the generic loading page is shown)");
                    page->setLoadingInfo(CuiLoadingManager::getPlanetName(), StringId(), StringId(), std::string());          // no datatable row: the generic page
                }
            }
            else
                CuiMediatorFactory::deactivate(SwgCuiLoginSetup::MediatorNames::LoadingGround, false);
        }
    };
    LoadingScreenReceiver *s_loadingReceiver = nullptr;

    void showError(const std::string &text)
    {
        CuiMessageBox::createInfoBox(UIString(text.begin(), text.end()));
    }

    // GameNetwork::startScene, first half (hooks.leaveGroundScene): when the current scene is a GroundScene it is left.  The original tears the IoWin down
    // and deletes the scene on the spot (GameNetworkBindings::leaveGroundScene).  Only telling the scene to quit (Game::cleanupScene) is not
    // enough: the IoWinManager would drop it in the next processEvents -- AFTER the new scene has been built, and the old scene's destructor would then destroy the new
    // scene's terrain, music and (since the world is the scene's) objects, so a planet change by shuttle would leave an empty world.  True when there was one:
    // GameNetwork then accepts the next scene command again.
    bool leaveGroundScene()
    {
        if (!GameNetworkBindings::leaveGroundScene())
            return false;
        if (s_runtime)
        {
            s_runtime->scene = nullptr;
            s_runtime->sceneReadySent = false;
        }
        return true;
    }

    // GameNetwork::startScene, second half (hooks.createGroundScene), reached from GameNetwork::receiveCmdStartScene on the CmdStartScene of the
    // character the user selected: new GroundScene(...) and Game::setScene
    bool createGroundScene(const std::string &sceneName, const NetworkId &characterId, const std::string &templateName, const Vector &startPosition, float timeInSeconds,
                           bool disableWorldSnapshot)
    {
        Runtime &r = *s_runtime;
        if (!Game::isInstalled())
        {
            Game::Data data;
            data.config = r.config;
            Game::install(data);
        }
        const std::string terrainFile = terrainFileNameForScene(sceneName);
        Log::write("CuiRuntime: building the ground scene for '%s' (terrain %s)", sceneName.c_str(), terrainFile.c_str());
        // diagnostics: the numbers before the build, the build profiled (SWG_PERF_PROFILE) and timed
        RuntimeProbe::checkpoint("before the scene build");
        RuntimeProbe::beginProfile("scene build (GroundScene constructor + Game::setScene)");
        const DWORD buildStart = GetTickCount();
        r.scene = new GroundScene(terrainFile.c_str(), characterId, templateName.c_str(), startPosition, *r.files, disableWorldSnapshot, timeInSeconds);
        Log::write("CuiRuntime: the ground scene was constructed in %lu ms (the loading page is up from the next frame)", static_cast<unsigned long>(GetTickCount() - buildStart));
        r.sceneReadySent = false;
        if (!r.scene->isValid())
        {
            RuntimeProbe::endProfile();
            delete r.scene;
            r.scene = nullptr;
            Log::write("CuiRuntime: the ground scene could not be built");
            showError("The world could not be loaded.");
            return false;
        }
        Game::setScene(r.scene);
        RuntimeProbe::endProfile();
        Log::write("CuiRuntime: the ground scene and Game::setScene took %lu ms", static_cast<unsigned long>(GetTickCount() - buildStart));
        RuntimeProbe::checkpoint("after the scene build");
        // the player walks: the chase camera (camera 2) follows him; the controller's DataTransform messages go through GameNetwork::send (GameNetworkBindings)
        CuiManager::raiseToTop();                                                                             // the UI stays on top of the new scene window
        CuiMediatorFactory::deactivate(SwgCuiLoginSetup::MediatorNames::AvatarSelection, true);
        CuiMediatorFactory::deactivate(SwgCuiLoginSetup::MediatorNames::ClusterSelection, true);
        CuiMediatorFactory::deactivate(SwgCuiLoginSetup::MediatorNames::LoginScreen, true);
        CuiMediatorFactory::deactivate("Backdrop", true);                  // the character select space station backdrop must not stay behind the world
        return true;
    }

    // Intro::leaveIntro, the way out of the Intro IoWin (class, "Intro") that SwgCuiSplash::finish opens.  The Intro IoWin itself
    // (the scene/intro.iff cinematic with its own camera, objects and sound) is not implemented: the client leaves it at once, which is what the original does with
    // [ClientGame] skipIntro (the constructor puts the IoWin straight into its last state 0xd).  What leaveIntro does in the original:
    //   Report "Intro::leaveIntro()"                 (a report line only)
    //   clears CreatureObject's intro flag (read by CreatureObject::alter); the Intro constructor set it, nothing here does
    //   fades the intro's sound out; there is none here
    //   sets the viewport to cover the render target again
    //   clears the scene of the CuiBackdrop mediator (dynamic_cast): the backdrop has no scene
    //   activates "Backdrop": the backdrop page comes up (black background + the 'station' picture of /Back) ...
    //   activates "LoginScreen": ... with the login screen over it
    //   CuiManager::restartMusic(false)
    // CuiManager::install hides every widget child of the root page, as the original does, so the /Back page is drawn only while its mediator is active.
    // Without the backdrop nothing covers the frame between the login screens: the login screen shows black and the character select page smears its old frames.
    void leaveIntro()
    {
        static bool s_reported = false;
        if (!s_reported)
        {
            s_reported = true;
            Log::write("UNIMPLEMENTED: Intro IoWin (the scene/intro.iff cinematic): the client leaves the intro at once (Intro::leaveIntro), as with [ClientGame] skipIntro");
        }
        Graphics::setViewport(0, 0, Graphics::getCurrentRenderTargetWidth(), Graphics::getCurrentRenderTargetHeight(), 0.0f, 1.0f);
        if (CuiBackdrop *const backdrop = dynamic_cast<CuiBackdrop *>(CuiMediatorFactory::get(CuiDialogsSetup::MediatorNames::Backdrop, true)))
            backdrop->setScene(nullptr, nullptr);
        CuiMediatorFactory::activate(CuiDialogsSetup::MediatorNames::Backdrop, nullptr, true);
        CuiMediatorFactory::activate(SwgCuiLoginSetup::MediatorNames::LoginScreen, nullptr, true);
        CuiManager::restartMusic(false);
    }
}

bool CuiRuntime::install(const Options &options)
{
    if (s_installed)
        return true;
    if (!options.files || !options.config)
        return false;
    s_runtime = new Runtime;
    Runtime &r = *s_runtime;
    GroundScene::setHostEscapeQuits(false);        // with the CUI Escape is the UI's (and the input map's), not the replay host's quit key
    r.files = options.files;
    r.config = options.config;
    // The production CuiManagersHost (ClientGameHosts.h): the managers and screens that reach Game, the command queue, CuiSettings, the info box
    // and the object lookups through it see the real player from here on (the library's logging default answers "no player" to all of them)
    ClientGameHosts::installManagersHost();
    SwgCuiLoginConfig::get().load(*options.config);      // the [ClientGame] / [ClientUserInterface] / [Station] keys of the login screens
    // GameNetwork (NetworkHandler, the connection classes, the MessageDispatch router of the object stream) is the transport; the CUI's network layer forwards to it
    GameNetworkBindings::install(*options.config);
    PlayerMessageBindings::install();                    // the receivers of PlayerCreatureController::handleMessage
    GameNetworkExternals::hooks().leaveGroundScene = &leaveGroundScene;
    GameNetworkExternals::hooks().createGroundScene = &createGroundScene;
    // GameNetwork::receiveConnectionServerConnectionOpened empties the resource type table (ResourceTypeManager::clear); ResourceIconManager's type parent
    // lookup reads it
    GameNetworkExternals::hooks().clearResourceTypes = &ResourceTypeManager::clear;
    ResourceTypeManager::install();
    // GroundScene::receiveMessage (ClientOpenContainerMessage): CuiInventoryManager::handleItemOpen(object, slot, 0, 0, true, 1)
    GroundSceneReceiver::services().openContainer = [](ClientObject &object, const std::string &slotName) { CuiInventoryManager::handleItemOpen(object, slotName, 0, 0, true, 1); };
    // SwgCuiToolbar (0x839): NewbieTutorialResponse through GameNetwork::send
    SwgCuiToolbarHost::services().sendNewbieTutorialResponse = [](const std::string &response) { GameNetwork::send(NewbieTutorialResponse(response), true); };
    r.network.reset(new CuiLoginNetwork(*options.config));
    if (options.selfTestServer)
    {
        s_server = new CuiSelfTestServer;
        if (!s_server->isValid())
        {
            Log::write("CuiRuntime: the self test servers could not bind");
            return false;
        }
        SwgCuiLoginConfig &login = SwgCuiLoginConfig::get();
        login.loginServers.clear();
        login.loginServerAddress = "127.0.0.1";
        login.loginServerPort = s_server->loginPort();
        login.sessionId.clear();
        login.autoConnectToLoginServer = false;
        // the preview creature's cached avatar file (profiles/<account>/<cluster>/<id>.ca) and the character list go to a directory of this run, not the client directory:
        // the profile root when the run has one (every relative path is its own then), else the temp directory under the process id.  ctest runs several
        // self tests at the same time: with one shared directory a run would delete the cached avatar another is about to read, or write it while it is read.
        std::string root = ProfileRoot::activeRoot();
        if (root.empty())
        {
            char tempDirectory[MAX_PATH];
            if (GetTempPathA(MAX_PATH, tempDirectory) > 0)
            {
                root = std::string(tempDirectory) + "swg_w10i04_selftest_" + std::to_string(static_cast<unsigned long>(GetCurrentProcessId()));
                s_selfTestScratch = root;
            }
        }
        if (!root.empty())
        {
            std::error_code directoryError;
            std::filesystem::create_directories(root, directoryError);      // the character list is written straight into it
            CuiCachedAvatarManager::setRootDirectory(root);
            // the cached avatar of an earlier run would replace the default loadout (CuiLoginManager::createCreature loads the file first): only that one
            // file is deleted, so every run builds the preview creature through CuiCharacterLoadoutManager::setupLoadout and saves it again
            const std::string cached = root + "/" + CuiCachedAvatarManager::buildFileName(NetworkId(CuiSelfTestServer::kAvatarNetworkId), CuiSelfTestServer::kUserName, "SelfTest");
            (void)DeleteFileA(cached.c_str());
        }
        Log::write("CuiRuntime: self test servers on 127.0.0.1 (login %d, connection server %d)", static_cast<int>(s_server->loginPort()), static_cast<int>(s_server->connectionServerPort()));
    }
    // the server's ErrorMessage box is CuiManager's NetworkStatusManager ("<name> : <description>", created by CuiManager::install); the
    // original has no second receiver that shows it, so the network layer only logs it here
    r.network->onErrorText = nullptr;
    r.versionText = ApplicationVersion::getPublicVersion();
    const TreeFile &files = *options.files;

    UIMenuSetup::install();                              // UILoaderSetup extensions of the menu / tab classes
    UIMenuSetup::installDependencyStandIns();            // UIDataLoaders::registerAll: Data*, List, Table, Scrollbar, Sliderbar
    // The CuiManager loader constructor adds the "CuiWidgetGroundRadar" token (UIStandardLoader) before ui_root is read, so the
    // HUD's RadarPage holds the radar widget; its terrain texture comes from the real ClientProceduralTerrainAppearance::generateRadarMap
    // The other four tokens (CuiWidget3dObjectViewer, CuiWidget3dPaperdoll, CuiWidget3dObjectListViewer, CuiGenericRenderer), registered with the
    // widget classes that implement the screens' viewer interfaces; also binds the icon / container provider / scene change seams of the 3D widgets
    CuiWidgets3dBindings::install();
    CuiWidgetGroundRadarSetup::install();
    CuiWidgetGroundRadarTerrainBinding::install();
    OverheadMapHost::install();                          // the draw of the ground scene overhead map (OverheadMap::setHost; before the first GroundScene is made)
    bindIoWinServices();
    bindMediatorHost();
    bindLoginHost();

    // CuiManagerManager::install / remove call the login managers at their places in the lists
    CuiManagerManager::setHandler(CuiManagerManager::Install, 0x898490, [](const CuiManagerManager::StepArgs &) { CuiLoginManager::install(); });
    CuiManagerManager::setHandler(CuiManagerManager::Install, 0x93f1c0, [](const CuiManagerManager::StepArgs &) { CuiCachedAvatarManager::install(); });
    CuiManagerManager::setHandler(CuiManagerManager::Remove, 0x93f220, [](const CuiManagerManager::StepArgs &) { CuiCachedAvatarManager::remove(); });
    CuiManagerManager::setHandler(CuiManagerManager::Remove, 0x8988e0, [](const CuiManagerManager::StepArgs &) { CuiLoginManager::remove(); });
    // CuiInstantMessageManager::install / remove at their places in the lists, and the command table functions instantMessageTell
    // Ttell / Retell / Reply.  The handler table of CommandCppFuncs is independent of its install (run later
    // by Game::install), so binding here is equivalent to binding after it; the default CuiChatSystemHost (CuiManagersHost, CuiChatManager, CuiSoundManager,
    // CommandCppFuncs::services().printToChat) is enough, so no host is installed.
    CuiChatBindings::bindManagerManagerSteps();
    CuiChatBindings::bindCommandFunctions();
    // CuiCSManagerListener::install / remove and CuiKnowledgeBaseManager::install / remove at their places in the
    // CuiManagerManager lists; the production CustomerServiceManager host answers its config keys from the client's config file
    CuiServiceBindings::setConfigFile(options.config);
    CuiServiceBindings::bindManagerManagerSteps();
    // CuiCraftManager::install / remove at their places in the CuiManagerManager lists, and the crafting pages (draft / assembly
    // experiment / customize / option / summary) call CuiCraftManager through their hosts
    CuiManagerManager::setHandler(CuiManagerManager::Install, 0x989320, [](const CuiManagerManager::StepArgs &) { CuiCraftManager::install(); });
    CuiManagerManager::setHandler(CuiManagerManager::Remove, 0x989da0, [](const CuiManagerManager::StepArgs &) { CuiCraftManager::remove(); });
    CraftingManagerHost::install();
    CraftResultManagerHost::install();
    // The image designer windows' host, and the controller messages they send (ImageDesignChange 0x238 / ImageDesignReject 0x239, flags 0x23 = reliable) go
    // through GameNetwork::send (Controller::appendMessage in the original).  Their mediators are registered by SwgCuiMediatorFactorySetup::install.
    SwgCuiImageDesignerHost::setHost(&s_imageDesignerHost);
    SwgCuiImageDesignerHost::setSendSink([](const ObjControllerMessage &message) { GameNetwork::send(message, true); });
    // CuiResourceManager::install / remove and CuiSurveyManager::install / remove at their places in the CuiManagerManager
    // lists; the harvester screens send the empty hopper request through the player's controller; the HUD window manager's survey map refresh reads the real terrain;
    // the HUD survey action.  The mediators, the survey HUD hooks and the "harvester" action are registered by SwgCuiMediatorFactorySetup::install.
    CuiManagerManager::setHandler(CuiManagerManager::Install, 0x99d0b0, [](const CuiManagerManager::StepArgs &) { CuiResourceManager::install(); });
    CuiManagerManager::setHandler(CuiManagerManager::Install, 0xa149b0, [](const CuiManagerManager::StepArgs &) { CuiSurveyManager::install(); });
    CuiManagerManager::setHandler(CuiManagerManager::Remove, 0xa14a40, [](const CuiManagerManager::StepArgs &) { CuiSurveyManager::remove(); });
    CuiManagerManager::setHandler(CuiManagerManager::Remove, 0x99d780, [](const CuiManagerManager::StepArgs &) { CuiResourceManager::remove(); });
    SwgCuiResourceHost::setHost(&s_resourceHost);
    SwgCuiResourceSetup::setTerrainSource(&getProceduralTerrainAppearance);
    SwgCuiToolbarHost::services().doSurvey = &CuiSurveyManager::doSurvey;
    // The chat rooms through the retail listener: CuiChatRoomManager::install / remove at their places in
    // the CuiManagerManager lists; the install gives the manager its game host (GameNetwork::send, the scene id, the system message line, the auto join option),
    // whose installListener connects CuiChatRoomManagerListener to the 19 message names with the manager as its RoomManager.  The alternative path
    // (CuiChatRoomBindings::registerNetworkHandlers through GroundSceneMessages) stays off: only one of the two may run.
    CuiChatRoomBindings::bindManagerManagerSteps();
    // The bazaar: AuctionManagerClient's host is AuctionManagerClientBinding (Game, GameNetwork::send, TextManager, CuiStringVariablesManager,
    // CuiAuctionManager); CuiAuctionManager::install / remove at their places in the CuiManagerManager lists; AuctionManagerClient::install
    // runs after Game::install (CuiRuntime::run)
    AuctionManagerClient::setHost(&AuctionManagerClientBinding::get());
    // the bazaar / vendor windows' host (SwgCuiAuctionHost) is installed by ClientScreenHosts::installAll below
    // The structure placement window's GroundScene / Game services (the placement camera, getCurrentCameraIndex
    // setCurrentCamera, the single player flag) and the game workspace; the portal property initialisation (single
    // player only) stays on the host's UNIMPLEMENTED default
    SwgCuiStructureBindings::install();
    // TreeFile::exists for the portal layout of the building template the placement window is given
    if (!SwgCuiStructureHost::services().treeFileExists)
        SwgCuiStructureHost::services().treeFileExists = [](const char *fileName) { return fileName && s_runtime && s_runtime->files && s_runtime->files->exists(fileName); };
    CuiManagerManager::setHandler(CuiManagerManager::Install, 0x929610, [](const CuiManagerManager::StepArgs &) { CuiAuctionManager::install(); });
    CuiManagerManager::setHandler(CuiManagerManager::Remove, 0x929970, [](const CuiManagerManager::StepArgs &) { CuiAuctionManager::remove(); });
    // The update step CuiCachedAvatarManager::update (saves the played character's cached avatar once after a change).  The other
    // update step, AuctionManagerClient::update (the time left of every listed auction counts down once a second), is bound by ScreenHostsInternal::installCommerceFlow
    // (CommerceFlowBindings.cpp, run by ClientScreenHosts::installAll below); setHandler replaces, so it is bound there only.
    CuiManagerManager::setHandler(CuiManagerManager::Update, 0x940ce0, [](const CuiManagerManager::StepArgs &) { CuiCachedAvatarManager::update(); });
    // The two collaborators of GroundScene that live above the game library: ~GroundScene starts with CuiCachedAvatarManager::saveCurrentPlayer, and the
    // branch that sends CmdSceneReady clears the buffs of the previous scene (CuiModifierManager::removeAllModifiers)
    GroundScene::hooks().saveCurrentPlayer = []() { return CuiCachedAvatarManager::saveCurrentPlayer(); };
    GroundScene::hooks().sceneReadySent = []() { CuiModifierManager::removeAllModifiers(); };

    // The production hosts of the game screens (inventory, chat window, world overlays, datapad, trade, crafting, missions, character sheet, dialogs, alarms ...) replace
    // the library defaults; after the crafting hosts above (they set CraftingHost / CraftResultHost), before the first scene and before CuiChatRoomBindings::installChatHostBinding
    ClientScreenHosts::installAll(options.config);
    // The SwgCuiCoreHost seams (Game, the managers the scene change resets / starts, Game::Hooks::disconnectFromCluster), then what the application's main
    // does before CuiManager::install: CuiManager::setImplementationInstallFunctions + setImplementationTestFunction
    // the CuiManager update step and the CuiManagerManager steps of CuiMessageQueueManager.  CuiManager::install then runs
    // SwgCuiManager::install (SwgCuiMediatorFactorySetup::install, the scene change / loading page listener, SwgCuiHudFactory::install).
    SwgCuiCoreBindings::install();
    // The live ground HUD -- CuiActionManager, ConfigClientUserInterface / CuiPreferences / CuiSettings steps, SwgCuiHudGround's window manager and action handler, the HUD / toolbar /
    // radar host records.  After the option managers (SetupSharedUtilityServices) and before CuiManager::install, which runs the CuiManagerManager steps this binds.
    GroundHudBindings::install(*options.config);
    {
        // the chat commands "memoryReport" (MemoryManager::report) and "garbageCollect" (Game's memory limit collection) of the
        // default command parser
        SwgCuiCommandParserDefault::Host &parserHost = SwgCuiCommandParserDefault::host();
        if (!parserHost.memoryReport)
            parserHost.memoryReport = &MemoryManager::report;
        if (!parserHost.garbageCollect)
            parserHost.garbageCollect = []() { Game::garbageCollect(true); };
    }
    SwgCuiCoreHost::services().getGameMessageQueue = []() { return Game::getGameMessageQueue(); };   // CuiMessageQueueManager::update reads the hot key commands
    // Game::getGameInputMap (the ground scene's input map, +0x4c; null without a GroundScene) for CuiMessageQueueManager and the
    // controls menu / command browser (the same accessor CuiIoWin::Services::getGameInputMap uses above)
    SwgCuiCoreHost::services().getGameInputMap = []() -> InputMap * { return Game::getGameInputMap(); };
    SwgCuiManager::bindToCuiManager();

    CuiManager::InstallData data;
    data.locale = "en";
    data.rootPageFile = "ui/ui_root.ui";
    data.width = Graphics::getCurrentRenderTargetWidth();
    data.height = Graphics::getCurrentRenderTargetHeight();
    data.reader = [&files](const std::string &name, std::string &text) { return readUiFile(files, name, text); };
    data.createIoWin = true;
    CuiLayer::CursorInterface::setAlwaysSetMouseCursorQuery(&ConfigClientUserInterface::getAlwaysSetMouseCursor);   // reads
    if (!CuiManager::install(data))
    {
        Log::write("CuiRuntime: CuiManager::install failed (ui/ui_root.ui)");
        return false;
    }
    SwgCuiLoginSetup::installMediators();                // idempotent: SwgCuiMediatorFactorySetup::install has registered the login subset already
    GroundHudBindings::installAfterManagers();           // the "/ui action" parser of the key bindings reaches the CuiActionManager
    if (!SwgCuiManager::isInstalled())
        s_loadingReceiver = new LoadingScreenReceiver;
    else
        Log::write("CuiRuntime: SwgCuiManager installed; hooks still unbound: %u", static_cast<unsigned>(SwgCuiCoreBindings::getUnboundHooks().size()));
    const char *const first = options.startWithSplash ? SwgCuiLoginSetup::MediatorNames::Splash : SwgCuiLoginSetup::MediatorNames::LoginScreen;
    if (options.startWithSplash)
    {
        // Game::install, right after CuiManager::install, activates "Splash", then "Backdrop" -- the backdrop is
        // up behind the splash pages (SwgCuiSplash::finish takes it down again and the intro's end brings it back with the login screen)
        CuiMediatorFactory::activate(first, nullptr, true);
        CuiMediatorFactory::activate(CuiDialogsSetup::MediatorNames::Backdrop, nullptr, true);
    }
    else
        leaveIntro();                                    // cui-no-splash / the self tests skip the splash and the intro: their end state
    r.currentScreen = first;
    s_installed = true;
    Log::write("CuiRuntime: CuiManager installed (%dx%d), first screen %s", data.width, data.height, first);
    return true;
}

bool CuiRuntime::isInstalled()
{
    return s_installed;
}

void CuiRuntime::update(float elapsedSeconds)
{
    if (!s_installed || !s_runtime)
        return;
    Runtime &r = *s_runtime;
    // CuiLoginManager::update (the cluster pings) is CuiManager::update's own step (SwgCuiCoreBindings::install binds it)
    ClientScreenHosts::update(elapsedSeconds);           // AlarmManager::alter (GroundScene::alter in the original)
    // the scene finished loading (the terrain under the camera exists): GroundScene::processEvent has sent CmdSceneReady (GameNetwork::setSceneChannel
    // the loading page goes away
    // (the scene is the Game's -- a --cui --world-replay run builds its GroundScene itself, not through createGroundScene)
    GroundScene *const scene = dynamic_cast<GroundScene *>(Game::getScene());
    if (scene && !r.sceneReadySent && !scene->isLoading())
    {
        r.sceneReadySent = true;
        CuiLoadingManager::setFullscreenLoadingEnabled(false);
    }
}

namespace
{
    void onUiUpdate(float elapsedSeconds)                // the Game loop's CuiManager::update step
    {
        CuiManager::update(elapsedSeconds, Game::getElapsedTime(), Graphics::getFrameNumber());
        CuiRuntime::update(elapsedSeconds);
    }

    // ---- --cui-selftest: the keyboard and the mouse reach the login page through IoWinManager -> CuiIoWin -> UIManager -> UIPage -> UITextbox -------------------------
    bool s_selfTest = false;
    bool s_selfTestFailed = false;
    int s_selfTestFrame = 0;

    UIBaseObject *findByName(UIBaseObject *object, const char *name)
    {
        if (!object)
            return nullptr;
        if (object->GetName() == name)
            return object;
        UIPage *const page = dynamic_cast<UIPage *>(object);
        if (!page)
            return nullptr;
        UIBaseObject::UIObjectList children;
        page->GetChildren(children);
        for (UIBaseObject::UIObjectList::iterator it = children.begin(); it != children.end(); ++it)
            if (UIBaseObject *const found = findByName(*it, name))
                return found;
        return nullptr;
    }

    UITextbox *loginTextbox(const char *name)
    {
        UIPage *const root = CuiManager::getRootPage();
        return dynamic_cast<UITextbox *>(findByName(root ? root->GetChild("Login") : nullptr, name));
    }

    std::string textOf(UITextbox *textbox)
    {
        UIString text;
        if (textbox)
            textbox->GetLocalText(text);
        std::string narrow;
        for (size_t i = 0; i < text.size(); ++i)
            narrow.push_back(text[i] < 0x80 ? static_cast<char>(text[i]) : '?');
        return narrow;
    }

    void typeKey(int dik, char character)                // a key press as DirectInput + the Windows character message deliver it
    {
        IoWinManager::queueKeyDown(0, dik);
        IoWinManager::queueCharacter(0, character);
        IoWinManager::queueKeyUp(0, dik);
    }

    void selfTestCheck(bool ok, const char *what)
    {
        Log::write("CuiRuntime selftest: %s: %s", ok ? "ok  " : "FAIL", what);
        if (!ok)
            s_selfTestFailed = true;
    }

    void clickCenter(UIWidget *widget)
    {
        if (!widget)
            return;
        const UIRect rect = widget->GetWorldRect();
        // [ClientImprovements] uiScale (UiScale.h): the widget's rectangle is in interface pixels, the system cursor in window pixels (100 %: the same point)
        IoWinManager::queueSetSystemMouseCursorPosition(UiScale::toPixels(static_cast<int>((rect.left + rect.right) / 2)), UiScale::toPixels(static_cast<int>((rect.top + rect.bottom) / 2)));
        IoWinManager::queueMouseTranslateX(0, 0.0f);          // the window's WM_MOUSEMOVE: position first, then the movement event the UI reacts to
    }


    // ---- --cui-selftest-server: login page -> loopback login server -> avatar page -> loopback connection server -> SelectCharacter -----------------------------------
    bool s_serverScript = false;
    bool s_serverScriptDone = false;
    int s_scriptPhase = 0;
    int s_scriptWait = 0;
    // The waits of the script are conditions with a wall clock limit, not frame counts.  A frame is a few milliseconds when the machine is idle and several hundred
    // when a full suite runs next to it, and the answers it waits for (the loopback servers, the loader's reads, the wearing of the items) do not scale with frames.
    ULONGLONG s_phaseStartTick = 0;                    // GetTickCount64 when the script entered its phase
    int s_pageFrames = 0;                              // frames since the login page exists
    int s_clickStep = 0;                               // frames since the avatar page was checked
    bool s_previewChecked = false;
    void enterPhase(int phase)
    {
        s_scriptPhase = phase;
        s_scriptWait = 0;
        s_phaseStartTick = GetTickCount64();
    }
    bool phaseTimedOut(unsigned seconds) { return GetTickCount64() - s_phaseStartTick > static_cast<ULONGLONG>(seconds) * 1000ull; }
    std::string s_previewShot;                         // SWG_SMOKE_SHOTS: the avatar page with the preview creature, written in onAfterDraw

    UIWidget *widgetNamed(const char *page, const char *name)
    {
        UIPage *const root = CuiManager::getRootPage();
        return dynamic_cast<UIWidget *>(findByName(root ? root->GetChild(page) : nullptr, name));
    }

    CuiWidget3dObjectListViewer *findViewer(UIBaseObject *object)
    {
        if (CuiWidget3dObjectListViewer *const viewer = dynamic_cast<CuiWidget3dObjectListViewer *>(object))
            return viewer;
        UIPage *const page = dynamic_cast<UIPage *>(object);
        if (!page)
            return nullptr;
        UIBaseObject::UIObjectList children;
        page->GetChildren(children);
        for (UIBaseObject::UIObjectList::iterator it = children.begin(); it != children.end(); ++it)
            if (CuiWidget3dObjectListViewer *const found = findViewer(*it))
                return found;
        return nullptr;
    }

    // the character list built a real preview CreatureObject (CuiLoginManager::createCreature) and the avatar page's viewer shows it
    void checkPreviewCreature()
    {
        UIPage *const root = CuiManager::getRootPage();
        CuiWidget3dObjectListViewer *const viewer = findViewer(root ? root->GetChild("AvSel") : nullptr);
        selfTestCheck(viewer != nullptr, "the avatar page has a CuiWidget3dObjectListViewer");
        Object *const shown = viewer ? viewer->getLastObject() : nullptr;
        CreatureObject *const creature = dynamic_cast<CreatureObject *>(shown);
        selfTestCheck(creature != nullptr, "the viewer shows a real CreatureObject (not the old placeholder handle)");
        if (!creature)
            return;
        selfTestCheck(std::string(creature->getObjectTemplateName()) == "object/creature/player/shared_human_male.iff", "the preview creature was created from the client template of the listed character");
        selfTestCheck(creature->getLocalizedName() == Unicode::narrowToWide("Self Test"), "the preview creature carries the listed character's name");
        selfTestCheck(creature->getAppearance() != nullptr && creature->getAppearance()->asSkeletalAppearance2() != nullptr, "the preview creature has a skeletal appearance");
        selfTestCheck(creature->getController() != nullptr, "the preview creature has its default controller");
        selfTestCheck(viewer->getNumberOfObjects() > 0, "the viewer's render list holds the creature");
        // the default loadout or the cached avatar's WEAR items went into the creature's equipment slots
        int worn = 0;
        if (SlottedContainer *const slotted = static_cast<SlottedContainer *>(creature->getSlottedContainerProperty()))
            for (ContainerIterator it = slotted->begin(); it != slotted->end(); ++it)
                if (Object *const item = (*it).getObject())
                {
                    ++worn;
                    Log::write("CuiRuntime: preview creature wears %s", item->getObjectTemplateName());
                }
        selfTestCheck(worn > 0, "the preview creature wears its default loadout / cached items");
        // the worn items are drawn on the body, i.e. every contained object with a skeletal appearance is in the creature's wearable list of its SkeletalAppearance2
        // (SkeletalAppearance2::wear after ClientObject::alter -> CreatureObject::addedToContainer), and it is the appearance of the creature's species / gender
        if (SkeletalAppearance2 *const skeletal = creature->getAppearance() ? static_cast<SkeletalAppearance2 *>(creature->getAppearance()->asSkeletalAppearance2()) : nullptr)
        {
            int skeletalItems = 0;
            int wornItems = 0;
            int wrongAppearance = 0;
            if (SlottedContainer *const slotted = static_cast<SlottedContainer *>(creature->getSlottedContainerProperty()))
                for (ContainerIterator it = slotted->begin(); it != slotted->end(); ++it)
                    if (Object *const item = (*it).getObject())
                    {
                        const std::string appearanceName = item->getAppearance() && item->getAppearance()->getAppearanceTemplate() ? item->getAppearance()->getAppearanceTemplate()->getName() : "(none)";
                        const bool isSkeletal = item->getAppearance() && item->getAppearance()->asSkeletalAppearance2();
                        bool isWorn = false;
                        for (int w = 0; w < skeletal->getWearableCount(); ++w)
                            if (skeletal->getWearableObject(w) == item)
                                isWorn = true;
                        Log::write("CuiRuntime: preview item %s appearance %s skeletal %d worn %d", item->getObjectTemplateName(), appearanceName.c_str(), isSkeletal ? 1 : 0, isWorn ? 1 : 0);
                        if (isSkeletal)
                            ++skeletalItems;
                        if (isWorn)
                            ++wornItems;
                        // CreatureObject::addedToContainer gave the item the appearance the table names for the wearer's species / gender
                        std::string wearerPath;
                        if (isSkeletal && creature->isAppearanceWearable(*item, &wearerPath) && appearanceName != wearerPath)
                        {
                            Log::write("CuiRuntime: preview item %s has appearance %s, the wearer's is %s", item->getObjectTemplateName(), appearanceName.c_str(), wearerPath.c_str());
                            ++wrongAppearance;
                        }
                    }
            selfTestCheck(skeletalItems > 0, "the preview creature's items have skeletal appearances");
            selfTestCheck(wornItems == skeletalItems, "every skeletal item of the preview creature is worn on its SkeletalAppearance2 (drawn on the body)");
            selfTestCheck(wrongAppearance == 0, "every worn item has the appearance of the wearer's species / gender");
        }
        const char *const shots = std::getenv("SWG_SMOKE_SHOTS");
        if (shots && *shots)
        {
            char name[1024];
            _snprintf(name, sizeof(name) - 1, "%s/cui_avatar_select", shots);
            name[sizeof(name) - 1] = 0;
            s_previewShot = name;
        }
    }

    // the preview creature stands in the viewer with its skeletal appearance and every contained skeletal item is on its wearable list (the state
    // checkPreviewCreature verifies; the items are worn by the creature's first alters, which a loaded machine reaches a few frames later)
    bool previewSettled()
    {
        UIPage *const root = CuiManager::getRootPage();
        CuiWidget3dObjectListViewer *const viewer = findViewer(root ? root->GetChild("AvSel") : nullptr);
        CreatureObject *const creature = viewer ? dynamic_cast<CreatureObject *>(viewer->getLastObject()) : nullptr;
        if (!creature || !creature->getAppearance() || !creature->getAppearance()->asSkeletalAppearance2())
            return false;
        SkeletalAppearance2 *const skeletal = static_cast<SkeletalAppearance2 *>(creature->getAppearance()->asSkeletalAppearance2());
        SlottedContainer *const slotted = static_cast<SlottedContainer *>(creature->getSlottedContainerProperty());
        if (!slotted)
            return false;
        int items = 0;
        for (ContainerIterator it = slotted->begin(); it != slotted->end(); ++it)
            if (Object *const item = (*it).getObject())
            {
                ++items;
                if (!item->getAppearance() || !item->getAppearance()->asSkeletalAppearance2())
                    continue;
                bool worn = false;
                for (int w = 0; w < skeletal->getWearableCount(); ++w)
                    if (skeletal->getWearableObject(w) == item)
                        worn = true;
                if (!worn)
                    return false;
            }
        return items > 0;
    }

    void serverScriptStep()
    {
        ++s_selfTestFrame;
        if (s_server)
            s_server->update();
        switch (s_scriptPhase)
        {
        case 0:                                            // type the dummy account into the login page
        {
            // the typing is counted from the frame the login page exists, not from the first frame of the run
            if (!loginTextbox("UsernameTextbox"))
            {
                if (phaseTimedOut(60))
                {
                    selfTestCheck(false, "the login page opened (timeout)");
                    s_serverScriptDone = true;
                }
                break;
            }
            // with SWG_SMOKE_SHOTS, the shot of the login page of the render check before anything is typed
            if (!CuiRenderCheck::loginStep())
                break;
            const int pageFrame = ++s_pageFrames;
            if (pageFrame == 6)
            {
                typeKey(0x2e, 'c');
                typeKey(0x16, 'u');
                typeKey(0x17, 'i');
                typeKey(0x14, 't');
                typeKey(0x12, 'e');
                typeKey(0x1f, 's');
                typeKey(0x14, 't');
            }
            else if (pageFrame == 8)
            {
                IoWinManager::queueKeyDown(0, 0x0f);
                IoWinManager::queueKeyUp(0, 0x0f);
            }
            else if (pageFrame == 10)
            {
                typeKey(0x19, 'p');
                typeKey(0x11, 'w');
                typeKey(0x02, '1');
                typeKey(0x03, '2');
                typeKey(0x04, '3');
            }
            else if (pageFrame == 12)
            {
                UIWidget *const finish = widgetNamed("Login", "buttonNext");           // the page's FinishButton code data entry
                if (finish)
                {
                    const UIRect rect = finish->GetWorldRect();
                    Log::write("CuiRuntime selftest: finish button rect %ld,%ld,%ld,%ld visible %d enabled %d; user [%s] password length %u", rect.left, rect.top, rect.right, rect.bottom, finish->IsVisible() ? 1 : 0, finish->IsEnabled() ? 1 : 0, textOf(loginTextbox("UsernameTextbox")).c_str(), static_cast<unsigned>(textOf(loginTextbox("PasswordTextbox")).size()));
                }
                clickCenter(finish);
            }
            else if (pageFrame == 13)
            {
                IoWinManager::queueMouseButtonDown(0, 0);
            }
            else if (pageFrame == 14)
            {
                IoWinManager::queueMouseButtonUp(0, 0);
                enterPhase(1);
            }
            break;
        }
        case 1:                                            // the login server answers: the avatar page opens
            if (CuiRuntime::currentScreen() == "AvatarSelection" && CuiLoginManager::getAvatarCount() > 0)
            {
                selfTestCheck(s_server->loginIdArrived() && s_server->loginIdMatched(), "the login server received LoginClientId with the typed account and the client's network version");
                selfTestCheck(CuiLoginManager::getClusterCount() == 1 && CuiLoginManager::getAvatarCount() == 1, "the cluster list and the character list reached CuiLoginManager (1 cluster, 1 character)");
                enterPhase(2);
                s_previewChecked = false;
                s_clickStep = 0;
            }
            else if (phaseTimedOut(60))
            {
                selfTestCheck(false, "the avatar page opened after the login (timeout)");
                s_serverScriptDone = true;
            }
            break;
        case 2:                                            // let the page settle, then press Next
            ++s_scriptWait;
            if (!s_previewChecked)
            {
                // the checks run at the first frame from the 18th on at which the preview creature is up with its items worn (they
                // still fail when it never gets there: after 30 seconds they run as they are)
                if (s_scriptWait >= 18 && (previewSettled() || phaseTimedOut(30)))
                {
                    checkPreviewCreature();
                    s_previewChecked = true;
                    s_clickStep = 0;
                }
                break;
            }
            // with SWG_SMOKE_SHOTS, the shots of the render check (the backdrop alone, the page without its viewer, the avatar page at three camera yaws) before
            // Next is pressed
            if (s_clickStep == 0)
            {
                // with SWG_FADE_PROBE, Next waits until the probe has the whole fade-in of the preview creature
                if (!CuiFadeProbe::finished())
                    break;
                UIPage *const root = CuiManager::getRootPage();
                if (!CuiRenderCheck::step(findViewer(root ? root->GetChild("AvSel") : nullptr)))
                    break;
            }
            if (++s_clickStep == 1)
                clickCenter(widgetNamed("AvSel", "buttonNext"));
            else if (s_clickStep == 2)
                IoWinManager::queueMouseButtonDown(0, 0);
            else if (s_clickStep == 3)
            {
                IoWinManager::queueMouseButtonUp(0, 0);
                enterPhase(3);
            }
            break;
        case 3:                                            // the connection server session opens, the permissions arrive, SelectCharacter goes out
            if (s_server->selectCharacterArrived())
            {
                selfTestCheck(s_server->clientIdArrived(), "the connection server received ClientIdMsg with the token the login server issued");
                selfTestCheck(s_server->selectedNetworkId() == CuiSelfTestServer::kAvatarNetworkId, "SelectCharacter carried the network id of the listed character");
                selfTestCheck(CuiRuntime::characterSelected(), "the avatar page reports the character selected");
                selfTestCheck(CuiLoadingManager::getFullscreenLoadingEnabled(), "the loading page is showing");
                // the game menu's Credits screen builds from the real /Credits page and lays out datatables/player/credits.iff (more children than the
                // two page-high spacers)
                {
                    SwgCuiCredits *const credits = dynamic_cast<SwgCuiCredits *>(CuiMediatorFactory::get(SwgCuiCredits::MediatorName, true));
                    selfTestCheck(credits != nullptr && credits->getComposite() != nullptr, "the Credits registration builds SwgCuiCredits from /Credits");
                    if (credits && credits->getComposite())
                    {
                        credits->activate();
                        const unsigned long children = credits->getComposite()->GetChildCount();
                        Log::write("CuiRuntime self-test: the credits composite has %lu children", children);
                        selfTestCheck(children > 2, "the Credits screen laid out the lines of credits.iff");
                        credits->deactivate();
                    }
                }
                // the stat migration window builds from the real /PDA.StatMigration page (nine stat pages with their slider and texts), the
                // species limits load for a player template, and the server's targets set the points left
                {
                    // a duplicate-only ("WS_") window opens in the HUD workspace, which the login screen does not have: the mediator is built over the page itself
                    UIPage *const statPage = UIManager::gUIManager().GetRootPage() ? dynamic_cast<UIPage *>(UIManager::gUIManager().GetRootPage()->GetObjectFromPath(SwgCuiStatMigration::PagePath, TUIPage)) : nullptr;
                    SwgCuiStatMigration *const stat = statPage ? dynamic_cast<SwgCuiStatMigration *>(CuiMediatorFactory::create(SwgCuiStatMigration::MediatorName, *statPage)) : nullptr;
                    selfTestCheck(stat != nullptr && stat->hasAllStatWidgets(), "the WS_StatMigration registration builds SwgCuiStatMigration from /PDA.StatMigration with its nine stat pages");
                    if (!PlayerCreationManager::isInstalled())
                        PlayerCreationManager::install(false);
                    std::vector<std::pair<int, int> > limits;
                    selfTestCheck(PlayerCreationManager::getRacialMinMaxes("object/creature/player/shared_human_male.iff", limits) && limits.size() == 9 && limits[0].first <= limits[0].second,
                                  "PlayerCreationManager has the nine attribute limits of the human male template");
                    if (stat)
                    {
                        stat->setTargets(std::vector<int>(9, 500), 30);
                        selfTestCheck(stat->getPointsLeft() == 30 && stat->getStats()[8].second == 500, "StatMigrationTargetsMessage values reach the stat migration window");
                    }
                }
                // the real /SpaceLoading page of the installed UI builds SwgCuiLoadingSpace (every code data name resolves).  The first loading page of the
                // session is /SpaceLoading while [ClientUserInterface] messageOfTheDayTable is set (the live config: "live_motd"; the original's special first loading
                // page), the planet's /Load2 otherwise
                {
                    CuiMediator *const space = CuiMediatorFactory::get(SwgCuiLoginSetup::MediatorNames::LoadingSpace, true);
                    SwgCuiLoadingSpace *const spacePage = dynamic_cast<SwgCuiLoadingSpace *>(space);
                    selfTestCheck(spacePage != nullptr, "the LoadingSpace registration builds SwgCuiLoadingSpace from /SpaceLoading");
                    if (spacePage)
                        selfTestCheck(spacePage->getBackButton() != nullptr && spacePage->getPie() != nullptr && spacePage->getScreenshot() != nullptr, "the LoadingSpace page found its back button, pie and picture");
                    const bool special = !ConfigClientUserInterface::getMessageOfTheDayTable().empty();
                    const char *const expected = special ? SwgCuiLoginSetup::MediatorNames::LoadingSpace : SwgCuiLoginSetup::MediatorNames::LoadingGround;
                    const char *const other = special ? SwgCuiLoginSetup::MediatorNames::LoadingGround : SwgCuiLoginSetup::MediatorNames::LoadingSpace;
                    CuiMediator *const shown = CuiMediatorFactory::get(expected, false);
                    CuiMediator *const hidden = CuiMediatorFactory::get(other, false);
                    Log::write("CuiRuntime self-test: messageOfTheDayTable='%s', first loading page %s", ConfigClientUserInterface::getMessageOfTheDayTable().c_str(), expected);
                    selfTestCheck(shown != nullptr && shown->isActive(), "the first loading page (the special /SpaceLoading page with a messageOfTheDayTable, else /Load2) covers the character select page");
                    selfTestCheck(hidden == nullptr || !hidden->isActive(), "only one loading page is up");
                }
                s_serverScriptDone = true;
            }
            else if (phaseTimedOut(60))
            {
                selfTestCheck(false, "SelectCharacter reached the connection server (timeout)");
                s_serverScriptDone = true;
            }
            break;
        default:
            break;
        }
    }

    void onBeforeScene(float elapsedTime)                // before IoWinManager::processEvents: one scripted step per frame
    {
        // GroundScene's update calls CustomerServiceManager::alter with the frame time, so only while a ground scene runs
        if (dynamic_cast<GroundScene *>(Game::getScene()))
            CuiServiceBindings::alterCustomerServiceManager(elapsedTime);
        if (s_serverScript)
        {
            serverScriptStep();
            return;
        }
        if (!s_selfTest)
            return;
        switch (++s_selfTestFrame)
        {
        case 6:                                            // the user name field has the focus when the page opens
            typeKey(0x1e, 'a');
            typeKey(0x30, 'b');
            typeKey(0x2e, 'c');
            break;
        case 8:                                            // Tab: to the password field
            IoWinManager::queueKeyDown(0, 0x0f);
            IoWinManager::queueKeyUp(0, 0x0f);
            break;
        case 10:
            typeKey(0x2d, 'x');
            typeKey(0x15, 'y');
            typeKey(0x2c, 'z');
            break;
        case 12:
            selfTestCheck(textOf(loginTextbox("UsernameTextbox")) == "abc", "typed text reached the user name field");
            selfTestCheck(textOf(loginTextbox("PasswordTextbox")) == "xyz", "Tab moved the focus and the text reached the password field");
            clickCenter(loginTextbox("UsernameTextbox"));                                            // the pointer moves over the user name field
            break;
        case 14:
            IoWinManager::queueMouseButtonDown(0, 0);
            break;
        case 15:
            IoWinManager::queueMouseButtonUp(0, 0);
            break;
        case 17:
            typeKey(0x20, 'd');
            break;
        case 19:
            selfTestCheck(textOf(loginTextbox("UsernameTextbox")) == "abcd", "a mouse click gave the user name field the focus back");
            selfTestCheck(CuiMessageBox::getModalMessageBoxCount() == 0, "no message box is open");
            break;
        default:
            break;
        }
    }

    int s_smokeFrames = 0;
    int s_drawnFrames = 0;
    std::string s_shotDirectory;

    // SWG_SMOKE_SHOTS=<existing directory>: the back buffer of the 6th and of the last smoke frame is written before the present
    void onAfterDraw()
    {
        ++s_drawnFrames;
        CuiRenderCheck::afterDraw();
        if (CuiFadeProbe::enabled())                       // SWG_FADE_PROBE, the preview creature's fade-in frame by frame
        {
            UIPage *const root = CuiManager::getRootPage();
            CuiFadeProbe::afterDraw(CuiRuntime::currentScreen() == "AvatarSelection", findViewer(root ? root->GetChild("AvSel") : nullptr));
        }
        if (!s_previewShot.empty())
        {
            Graphics::setScreenShotFormat(GSSF_bmp);
            Log::write("CuiRuntime: screen shot %s (%s)", s_previewShot.c_str(), Graphics::screenShot(s_previewShot.c_str()) ? "written" : "failed");
            s_previewShot.clear();
        }
        if (s_shotDirectory.empty() || (s_drawnFrames != 6 && s_drawnFrames != s_smokeFrames))
            return;
        char name[1024];
        _snprintf(name, sizeof(name) - 1, "%s/cui_%03d", s_shotDirectory.c_str(), s_drawnFrames);
        name[sizeof(name) - 1] = 0;
        Graphics::setScreenShotFormat(GSSF_bmp);
        Log::write("CuiRuntime: screen shot %s (%s)", name, Graphics::screenShot(name) ? "written" : "failed");
    }
}

void CuiRuntime::installGameDependents()
{
    // DraftSchematicInfo's hooks (without them a draft schematic's info pane keeps "waiting for the slot data" until reselected: the arrival is never announced):
    // the frame counter of the slot data stamp (Game's loop count; one Os update per loop) and the DraftSchematicInfoChanged transceiver
    {
        DraftSchematicInfo::Hooks hooks;
        hooks.getLoopCount = []() { return Os::getNumberOfUpdates(); };
        hooks.emitChanged = [](const DraftSchematicInfo &info) { ExamineMessages::emitDraftSchematicInfoChanged(info); };
        DraftSchematicInfo::setHooks(hooks);
    }
    // Game::install calls AuctionManagerClient::install and registers its remove with the exit chain
    // (the host was set by CuiRuntime::install); the game core cannot link the binding, so the application does it right after Game::install
    static bool s_auctionManagerClientInstalled = false;
    if (!s_auctionManagerClientInstalled)
    {
        s_auctionManagerClientInstalled = true;
        AuctionManagerClient::install();
        ExitChain::add(&AuctionManagerClient::remove, "AuctionManagerClient::remove", 0, false);
    }
    // The client game setup calls ClientSecureTradeManager::install first (before MatchMakingManager at
    // its host (ClientGameHosts.h) answers the object lookups, appends MessageQueueSecureTrade 0x115 to the player's controller and sends through GameNetwork
    ClientGameHosts::installSecureTradeManager();
    CuiServiceBindings::installCustomerServiceManager();     // the client game setup calls CustomerServiceManager::install
    // The client game setup calls MatchMakingManager::install, ClientTextManager::install and
    // CommunityManager::install, in that order; their Hosts (CommunityManagerBinding: Game, ClientCommandQueue, GameNetwork, the player objects)
    // are installed first because the three managers abort without one.
    CommunityManagerBinding::installHosts();
    MatchMakingManager::install();
    if (!ClientTextManager::isInstalled())
        ClientTextManager::install();
    if (!CommunityManager::isInstalled())
        CommunityManager::install();
    if (!ClientImageDesignerManager::isInstalled())
        ClientImageDesignerManager::install();                 // the client game setup calls ClientImageDesignerManager::install
    // The production bindings of the combat feedback (CuiCombatManager services, the CuiStringGrammarManager / CuiStringVariablesManager hosts, SwgCuiReticle,
    // the CombatHud / SwgCuiGroundRadarHost seams, FadingTextAppearance's render hook), once the game is installed; nothing calls CombatHud::reset after this point.
    CuiCombatBindings::install();
    // The region enter / leave message.  ClientRegionManager::checkCurrentRegion translates a ProsePackage (the default of the
    // translateProse hook, DatapadExternals.cpp) and shows the text with CuiSystemMessageManager::sendFakeSystemMessage(text, false); is [ClientGame] showClientRegionChanges (default true)
    {
        DatapadExternals::Hooks &datapadHooks = DatapadExternals::hooks();
        datapadHooks.sendFakeSystemMessage = [](const Unicode::String &text) { CuiSystemMessageManager::sendFakeSystemMessage(text, false); };
        datapadHooks.getShowClientRegionChanges = []() -> bool { return ConfigClientGame::getShowClientRegionChanges(); };
    }
    // The remaining links of the combat flow (the combat playback's creature / controller hooks and [ClientGame] keys, the
    // command queue's system messages and cmd_err prose, CreatureObject's posture messages and the death sound detach)
    CombatFlowBindings::install(s_runtime ? s_runtime->config : nullptr);
    ClientScreenHosts::installAfterGame();                                           // the hosts that replace what the game install bound (the prose variable host)
    // the Game loop's once-a-second network sample (Game) that SwgCuiNetStatus shows as the bandwidth
    Game::setNetworkStatisticsUpdate(&CombatHud::NetStats::update);
}

void CuiRuntime::prepareWorldReplay()
{
    installGameDependents();
    // the login flow has the backdrop up when the world is entered (SwgCuiManager::onSceneChanged without a scene activates it); the scene change then deactivates it.  The replay has no
    // login, so the backdrop mediator is created here: its page ships visible and would otherwise stay behind the world
    CuiMediatorFactory::activate("Backdrop", nullptr, true);
    CuiLoadingManager::setFullscreenLoadingEnabled(true);
}

void CuiRuntime::uiUpdate(float elapsedSeconds) { onUiUpdate(elapsedSeconds); }

namespace
{
    // a UI string as plain text for a key=value report line (no ';', no line breaks, non-ASCII as '?')
    std::string reportText(const UIString &text)
    {
        std::string out;
        for (size_t i = 0; i < text.size(); ++i)
        {
            const unsigned int c = static_cast<unsigned int>(text[i]);
            out += (c == ';' || c == '\n' || c == '\r') ? ' ' : (c < 0x80 ? static_cast<char>(c) : '?');
        }
        return out;
    }
    std::string textOfWidget(const UIText *text) { return text ? reportText(text->GetText()) : std::string("<none>"); }
    std::string sourceOfImage(const UIImage *image)
    {
        if (!image)
            return "<none>";
        UIString source;
        return image->GetProperty(UIImage::PropertyName::SourceResource, source) ? reportText(source) : std::string();
    }
}

std::string CuiRuntime::describeLoadingPage()
{
    SwgCuiLoadingGround *const ground = dynamic_cast<SwgCuiLoadingGround *>(CuiMediatorFactory::get(SwgCuiLoginSetup::MediatorNames::LoadingGround, false));
    SwgCuiLoadingSpace *const space = dynamic_cast<SwgCuiLoadingSpace *>(CuiMediatorFactory::get(SwgCuiLoginSetup::MediatorNames::LoadingSpace, false));
    const bool groundUp = ground && ground->isActive();
    const bool spaceUp = space && space->isActive();
    if (!groundUp && !spaceUp)
        return std::string();
    std::string out = std::string("page=") + (groundUp && spaceUp ? "LoadingGround+LoadingSpace" : (groundUp ? "LoadingGround" : "LoadingSpace"));
    out += ";special=" + std::string(SwgCuiManager::isLoadingSpaceShowing() ? "1" : "0");
    out += ";planet_name=" + CuiLoadingManager::getPlanetName();
    out += ";motd_table=" + ConfigClientUserInterface::getMessageOfTheDayTable();
    if (groundUp)
    {
        out += ";planet=" + textOfWidget(ground->getTextPlanet());
        out += ";flag=" + sourceOfImage(ground->getFlagImage());
        out += ";planet_image=" + sourceOfImage(ground->getPlanetImage());
        out += ";generic_right=" + std::string(ground->getGenericRight() && ground->getGenericRight()->IsVisible() ? sourceOfImage(ground->getGenericRight()) : std::string());
        out += ";screenshot=" + sourceOfImage(ground->getScreenshot());
        out += ";desc=" + textOfWidget(ground->getTextDesc());
        out += ";caption=" + textOfWidget(ground->getScreenshotName());
    }
    if (spaceUp)
    {
        out += ";title=" + textOfWidget(space->getTextScreenshotName());
        out += ";text=" + textOfWidget(space->getText());
        out += ";picture=" + sourceOfImage(space->getScreenshot());
        char pie[32];
        std::snprintf(pie, sizeof(pie), "%.2f", space->getPie() ? static_cast<double>(space->getPie()->GetValue()) : -1.0);
        out += ";pie=" + std::string(pie);
    }
    return out;
}

std::string CuiRuntime::describeSpaceUi(const std::string &what)
{
    char text[256];
    if (what == "keys")
    {
        CuiIoWin *const ioWin = CuiManager::getIoWin();
        UIWidget *const focused = UIManager::gUIManager().GetFocusedLeafWidget();
        std::snprintf(text, sizeof(text), "iowin=%d;keyboardInputActive=%d;pointerInputActive=%d;inputToggleActive=%d;modalChat=%d;spaceInterface=%d", ioWin ? 1 : 0,
                      ioWin && ioWin->getKeyboardInputActive() ? 1 : 0, ioWin && ioWin->getPointerInputActive() ? 1 : 0, ioWin && ioWin->getInputToggleActive() ? 1 : 0,
                      CuiPreferences::getModalChat() ? 1 : 0, Game::isSpaceInterface() ? 1 : 0);
        std::string out = text;
        out += ";focused=" + std::string(focused ? focused->GetTypeName() : "none") + ":" + std::string(focused ? focused->GetName().c_str() : "");
        out += ";top=" + std::string(IoWinManager::top ? typeid(*IoWinManager::top).name() : "none");
        return out;
    }
    if (what == "hud")
    {
        SwgCuiHud *const hud = dynamic_cast<SwgCuiHud *>(SwgCuiHudFactory::getHud());
        if (!hud)
            return "hud=none";
        std::string out = std::string("hud=") + typeid(*hud).name() + ";active=" + (hud->isActive() ? "1" : "0") + ";boxes=";
        bool first = true;
        for (int i = 0; i < SwgCuiHud::kNumSelectionBoxes; ++i)
        {
            const UIWidget *const box = hud->getSelectionBox(i);
            if (!box || !box->IsEnabled())
                continue;
            const UIColor color = box->GetColor();
            std::snprintf(text, sizeof(text), "%s%d:%02x%02x%02x", first ? "" : ",", i, color.r, color.g, color.b);
            out += text;
            first = false;
        }
        return out;
    }
    if (what == "alltargets")
    {
        // the target screen of the space HUD -- the gun convergence distance, the screen centre it set, the reticle flag, the lead indicator
        SwgCuiHudSpace *const hud = dynamic_cast<SwgCuiHudSpace *>(SwgCuiHudFactory::getHud());
        SwgCuiHudWindowManagerSpace *const windows = hud ? hud->getSpaceWindowManager() : nullptr;
        SwgCuiAllTargetsSpace *const targets = windows ? dynamic_cast<SwgCuiAllTargetsSpace *>(windows->getAllTargets()) : nullptr;
        if (!targets)
            return "alltargets=none";
        UIPoint center(0, 0);
        UIPoint defaultCenter(0, 0);
        if (CuiIoWin *const ioWin = CuiManager::getIoWin())
        {
            ioWin->getScreenCenter(center);
            ioWin->getScreenCenterDefault(defaultCenter);
        }
        const UIWidget *const lead = targets->getTargetLeadIndicator();
        const UIPoint leadCenter = lead ? UIPoint(lead->GetLocation().x + lead->GetSize().x / 2, lead->GetLocation().y + lead->GetSize().y / 2) : UIPoint(0, 0);
        int joystickVisible = 0;
        for (size_t i = 0; i < targets->getVirtualJoystickImages().size(); ++i)
            if (targets->getVirtualJoystickImages()[i] && targets->getVirtualJoystickImages()[i]->IsVisible())
                ++joystickVisible;
        std::snprintf(text, sizeof(text), "alltargets=1;active=%d;convergence=%.3f;center=%d,%d;defaultCenter=%d,%d;showReticle=%d;lead=%d;leadAt=%d,%d;joystick=%d;waypoints=%d;turrets=%d",
                      targets->isActive() ? 1 : 0, static_cast<double>(SwgCuiAllTargetsSpace::getConvergenceDistance()), center.x, center.y, defaultCenter.x, defaultCenter.y,
                      SwgCuiHudSpace::getShowReticle() ? 1 : 0, lead && lead->IsVisible() ? 1 : 0, leadCenter.x, leadCenter.y, joystickVisible,
                      static_cast<int>(targets->getWaypointIndicators().size()), static_cast<int>(targets->getTurretTargetArrows().size()));
        return text;
    }
    if (what == "zonemap")
    {
        SwgCuiSpaceZoneMap *const zoneMap = dynamic_cast<SwgCuiSpaceZoneMap *>(CuiMediatorFactory::get("WS_SpaceZoneMap", false));
        if (!zoneMap)
            return "zonemap=none";
        return std::string("zonemap=1;active=") + (zoneMap->isActive() ? "1" : "0") + ";scene=" + zoneMap->getSceneId();
    }
    return what + "=unknown";
}

bool CuiRuntime::performUiAction(const std::string &id, const std::string &params)
{
    return CuiActionManager::performAction(id, Unicode::narrowToWide(params));
}

int CuiRuntime::run(const RunOptions &options)
{
    char directory[1024];
    if (options.smoke && GetEnvironmentVariableA("SWG_SMOKE_SHOTS", directory, sizeof(directory)) > 0)
        s_shotDirectory = directory;
    s_smokeFrames = options.smokeFrames;
    s_drawnFrames = 0;
    s_selfTest = options.selfTest || options.selfTestServer;
    s_serverScript = options.selfTestServer;
    enterPhase(0);
    s_pageFrames = 0;
    s_clickStep = 0;
    s_previewChecked = false;
    s_serverScriptDone = false;
    s_selfTestFrame = 0;
    s_selfTestFailed = false;
    CuiRenderCheck::reset();
    CuiFadeProbe::reset();
    Game::Data gameData;
    gameData.config = options.config;
    Game::install(gameData);
    installGameDependents();
    Game::Hooks hooks = Game::hooks();
    hooks.inputUpdate = options.noInput ? nullptr : &DirectInput::update;
    hooks.uiUpdate = &onUiUpdate;
    hooks.beforeScene = &onBeforeScene;
    hooks.afterDraw = &onAfterDraw;
    Game::setHooks(hooks);
    Log::write("CuiRuntime: main loop start%s", options.smoke ? " (smoke)" : "");
    RuntimeProbe::checkpoint("main loop start");
    int frames = 0;
    const ULONGLONG runStartTick = GetTickCount64();
    while (!Game::isDone())
    {
        Game::runGameLoopOnce(false, nullptr, 0, 0);
        ++frames;
        if (!IoWinManager::haveWindow())
        {
            Log::write("CuiRuntime: the last window closed (the user left the login)");
            break;
        }
        // The frame budget of a server script run is a floor, not a limit: the script ends by itself (its phases have wall clock limits), and a budget of frames
        // that an idle machine presents in a second must not cut it off while a loaded one is still waiting for the loopback servers.  A run that does not end at all
        // stops after five minutes.
        const bool scriptRunning = s_serverScript && !s_serverScriptDone && GetTickCount64() - runStartTick < 300000ull;
        if (options.smoke && frames >= options.smokeFrames && !scriptRunning)
            break;
        if (s_serverScript && s_serverScriptDone)
            break;
    }
    Log::write("CuiRuntime: main loop end after %d frames", frames);
    if (s_serverScript && !s_serverScriptDone)
    {
        Log::write("CuiRuntime selftest: FAIL: the run ended before the script (needs a larger --smoke frame budget)");
        return 7;
    }
    if (s_selfTest && !s_serverScript && s_selfTestFrame < 19)
    {
        Log::write("CuiRuntime selftest: FAIL: the run ended before the script (needs --smoke 20 or more frames)");
        return 7;
    }
    return s_selfTestFailed ? 7 : 0;
}

void CuiRuntime::shutdown()
{
    if (!s_installed)
        return;
    // the scene goes first, while the render world (dpvs) and the object system are still installed: Game::cleanupScene only quits it and the
    // IoWinManager deletes it on its next pass.  Without that pass the exit chain's IoWinManager::remove would delete it after dpvs is gone (an access
    // violation in dpvs.dll from ~Light at every quit from the game)
    Game::cleanupScene();
    if (s_runtime)
        s_runtime->scene = nullptr;
    if (IoWinManager::installed)
        IoWinManager::processEvents(0.0f);               // the quit scene answers the pass with kill and is deleted
    if (s_runtime && s_runtime->network)
        s_runtime->network->shutdown();                  // both connections are disconnected (the Terminate packets go out with the next network updates)
    if (GameNetwork::isInstalled())
    {
        GameNetwork::update();
        GameNetwork::update();
    }
    GameMessageRouter::remove();                         // the object stream store of the session goes before the object system does
    delete s_loadingReceiver;
    s_loadingReceiver = nullptr;
    delete s_server;
    s_server = nullptr;
    CuiManager::remove();
    CuiCombatBindings::removeTextHosts();                // the prose package host (no system message is dispatched after the connections are gone)
    CombatFlowBindings::remove();                        // the combat flow hooks pointed at CuiSystemMessageManager / CuiStringVariablesManager, removed with the CuiManager
    GroundHudBindings::shutdown();                      // the action adapters (after CuiManager::remove destroyed the HUD and the CuiActionManager)
    CreationFlowBindings::remove();                     // creation mediators/pool are gone before their service owners
    SwgCuiLoginHost::reset();
    SwgCuiCreationHost::reset();
    SwgCuiCustomizationHost::reset();
    CuiMediatorHost::reset();
    ClientGameHosts::removeManagersHost();
    delete s_runtime;
    s_runtime = nullptr;
    if (!s_selfTestScratch.empty())                      // after CuiManager::remove, whose cached avatar manager saves what is still dirty
    {
        ProfileRoot::removeTreeNoFollow(s_selfTestScratch);
        s_selfTestScratch.clear();
    }
    s_installed = false;
}

const std::string &CuiRuntime::currentScreen()
{
    static const std::string empty;
    return s_runtime ? s_runtime->currentScreen : empty;
}

bool CuiRuntime::characterSelected()
{
    return s_runtime && s_runtime->characterSelected;
}
