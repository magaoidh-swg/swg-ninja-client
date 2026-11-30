// LoginFlow.cpp -- see LoginFlow.h. Nothing in here logs credentials, tokens or character names.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>

#include "LoginFlow.h"

#include "ConfigFile.h"
#include "UdpMisc.h"

#include <algorithm>
#include <cctype>
#include <cstdio>

// ---------------------------------------------------------------------------------------------------------------------
LoginFlowConfig LoginFlowConfig::fromConfig(const ConfigFile &c)
{
    LoginFlowConfig cfg;
    // Original: ClientGame::loginServerAddress%i / loginServerPort%i (B formats the key with the index)
    // the plain keys are the single-server form (B, defaults 44453 and "localhost").
    const std::string plainAddr = c.getKeyString("ClientGame", "loginServerAddress", 0, "localhost");
    const int plainPort = c.getKeyInt("ClientGame", "loginServerPort", 0, 44453);
    if (c.getKeyCount("ClientGame", "loginServerAddress0") > 0)
    {
        cfg.loginServerAddress = c.getKeyString("ClientGame", "loginServerAddress0", 0, plainAddr);
        cfg.loginServerPort = static_cast<uint16_t>(c.getKeyInt("ClientGame", "loginServerPort0", 0, plainPort));
    }
    else
    {
        cfg.loginServerAddress = plainAddr;
        cfg.loginServerPort = static_cast<uint16_t>(plainPort);
    }
    cfg.loginId = c.getKeyString("ClientGame", "loginClientID", 0, "");
    cfg.loginPassword = c.getKeyString("ClientGame", "loginClientPassword", 0, "");
    cfg.autoConnectToLoginServer = c.getKeyBool("ClientGame", "autoConnectToLoginServer", 0, false);
    cfg.networkVersion = c.getKeyString("SharedNetworkMessages", "version", 0, kNetworkVersionId);
    cfg.gameBitsToClear = static_cast<uint32_t>(c.getKeyInt("ClientGame", "gameBitsToClear", 0, 0));
    cfg.lagRequestDelayMs = c.getKeyInt("ClientGame", "lagRequestDelay", 0, 600000);
    cfg.selectName = c.getKeyString("ClientGame", "launcherAvatarName", 0, "");
    return cfg;
}

// ---------------------------------------------------------------------------------------------------------------------
const char *LoginFlow::stateName(State s)
{
    static const char *const names[] = {"Idle",
                                        "LoginConnecting",
                                        "LoginIdSent",
                                        "TokenReceived",
                                        "ClusterListReceived",
                                        "ClusterStatusReceived",
                                        "CharacterListReceived",
                                        "ConnectionServerConnecting",
                                        "ClientIdSent",
                                        "PermissionsReceived",
                                        "CharacterSelected",
                                        "SceneStarted",
                                        "SceneReadySent",
                                        "Disconnected",
                                        "Failed"};
    return (s >= Idle && s <= Failed) ? names[s] : "?";
}

LoginFlow::LoginFlow(const LoginFlowConfig &config, UdpManager &manager) : m_cfg(config), m_manager(manager)
{
    m_history.push_back(Idle);
}

LoginFlow::~LoginFlow()
{
    shutdown();
    std::fill(m_cfg.loginPassword.begin(), m_cfg.loginPassword.end(), '\0');
}

void LoginFlow::log(const std::string &text)
{
    if (onLog)
        onLog(text);
}

void LoginFlow::setState(State s)
{
    if (s == m_state)
        return;
    m_state = s;
    m_history.push_back(s);
    m_stateEnteredMs = UdpMisc::Clock();
    if (onStateChanged)
        onStateChanged(s);
}

void LoginFlow::fail(const std::string &reason)
{
    if (m_state == Failed || m_state == Disconnected)
        return;
    m_failure = reason;
    log("flow failed: " + reason);
    setState(Failed);
    shutdown();
}

bool LoginFlow::resolve(const std::string &host, std::string &ipv4)
{
    in_addr a = {};
    if (inet_pton(AF_INET, host.c_str(), &a) == 1)
    {
        ipv4 = host;
        return true;
    }
    if (!m_cfg.resolver)
        return false;
    return m_cfg.resolver(host, ipv4);
}

bool LoginFlow::resolveHostIPv4(const std::string &host, std::string &ipv4)
{
    WSADATA d;
    WSAStartup(MAKEWORD(2, 2), &d);
    addrinfo hints = {};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    addrinfo *res = nullptr;
    bool ok = false;
    if (getaddrinfo(host.c_str(), nullptr, &hints, &res) == 0 && res)
    {
        char buf[INET_ADDRSTRLEN] = {};
        const sockaddr_in *sin = reinterpret_cast<const sockaddr_in *>(res->ai_addr);
        if (inet_ntop(AF_INET, &sin->sin_addr, buf, sizeof(buf)))
        {
            ipv4 = buf;
            ok = true;
        }
    }
    if (res)
        freeaddrinfo(res);
    WSACleanup();
    return ok;
}

bool LoginFlow::sendOn(GameNetworkConnection *connection, const GameNetworkMessage &message)
{
    if (!connection || !connection->isConnected())
        return false;
    if (onSend)
        onSend(message, message.pack(), true);
    return connection->send(message, true);
}

// ---------------------------------------------------------------------------------------------------------------------
bool LoginFlow::start()
{
    if (m_state != Idle)
        return false;
    std::string ip;
    if (!resolve(m_cfg.loginServerAddress, ip))
    {
        fail("cannot resolve the login server address");
        return false;
    }
    m_loginUdp = m_manager.EstablishConnection(ip.c_str(), m_cfg.loginServerPort);
    if (!m_loginUdp)
    {
        fail("cannot create the login server session");
        return false;
    }
    m_login.reset(new GameNetworkConnection(m_loginUdp));
    m_login->onOpened = [this]() { onLoginOpened(); };
    m_login->onClosed = [this](int reason) { onSessionClosed(true, reason); };
    registerLoginHandlers();
    setState(LoginConnecting);
    log("connecting to the login server");
    return true;
}

void LoginFlow::notifyConnectComplete(UdpConnection *connection)
{
    if (connection && connection->GetHandler())
        connection->GetHandler()->OnConnectComplete(connection);
}

void LoginFlow::onLoginOpened()
{
    if (m_state != LoginConnecting)
        return;
    log("login server session established");
    LoginClientId id(m_cfg.loginId, m_cfg.loginPassword, m_cfg.networkVersion);
    sendOn(m_login.get(), id);
    // the password is not needed any more
    std::fill(m_cfg.loginPassword.begin(), m_cfg.loginPassword.end(), '\0');
    m_cfg.loginPassword.clear();
    setState(LoginIdSent);
}

LoginFlow::ClusterInfo *LoginFlow::findCluster(uint32_t id)
{
    for (ClusterInfo &c : m_clusters)
        if (c.id == id)
            return &c;
    return nullptr;
}

void LoginFlow::registerLoginHandlers()
{
    GameNetworkMessageDispatcher &d = m_login->dispatcher();
    d.registerHandler("LoginClientToken", [this](Archive::ReadIterator &it) {
        if (onLoginPhaseMessage)
            onLoginPhaseMessage("LoginClientToken", it.getBuffer(), it.getSize());
        LoginClientToken t(it);
        m_token = t.getToken();
        m_stationId = t.getStationId();
        log("received login token");
        setState(TokenReceived);
    });
    d.registerHandler("LoginEnumCluster", [this](Archive::ReadIterator &it) {
        if (onLoginPhaseMessage)
            onLoginPhaseMessage("LoginEnumCluster", it.getBuffer(), it.getSize());
        LoginEnumCluster lec(it);
        for (const LoginEnumCluster::ClusterData &cd : lec.getData())
        {
            ClusterInfo *ci = findCluster(cd.clusterId);
            if (!ci)
            {
                m_clusters.push_back(ClusterInfo());
                ci = &m_clusters.back();
                ci->id = cd.clusterId;
            }
            ci->name = cd.clusterName;
            ci->timeZone = cd.timeZone;
        }
        m_maxCharacters = lec.getMaxCharactersPerAccount();
        setState(ClusterListReceived);
    });
    d.registerHandler("LoginClusterStatus", [this](Archive::ReadIterator &it) {
        if (onLoginPhaseMessage)
            onLoginPhaseMessage("LoginClusterStatus", it.getBuffer(), it.getSize());
        LoginClusterStatus lcs(it);
        for (const LoginClusterStatus::ClusterData &cd : lcs.getData())
        {
            ClusterInfo *ci = findCluster(cd.clusterId);
            if (!ci)
            {
                m_clusters.push_back(ClusterInfo());
                ci = &m_clusters.back();
                ci->id = cd.clusterId;
            }
            ci->address = cd.connectionServerAddress;
            ci->port = cd.connectionServerPort;
            ci->pingPort = cd.connectionServerPingPort;
            ci->status = cd.status;
            ci->statusKnown = true;
        }
        setState(ClusterStatusReceived);
    });
    d.registerHandler("EnumerateCharacterId", [this](Archive::ReadIterator &it) {
        if (onLoginPhaseMessage)
            onLoginPhaseMessage("EnumerateCharacterId", it.getBuffer(), it.getSize());
        EnumerateCharacterId eci(it);
        m_avatars = eci.getData();
        setState(CharacterListReceived);
        if (resolveSelection())
            m_connectPending = true;
    });
    d.registerHandler("ErrorMessage", [this](Archive::ReadIterator &it) {
        ErrorMessage e(it);
        if (onErrorMessage)
            onErrorMessage(e.getErrorName(), e.getDescription());
        fail("login server sent ErrorMessage \"" + e.getErrorName() + "\"");
    });
}

bool LoginFlow::resolveSelection()
{
    if (m_cfg.selectNetworkId != 0)
    {
        for (size_t i = 0; i < m_avatars.size(); ++i)
            if (m_avatars[i].networkId == m_cfg.selectNetworkId)
            {
                m_selected = static_cast<int>(i);
                return true;
            }
        return false;
    }
    if (!m_cfg.selectName.empty())
    {
        auto lower = [](std::string s) {
            for (char &ch : s)
                ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            return s;
        };
        const std::string want = lower(m_cfg.selectName);
        for (size_t i = 0; i < m_avatars.size(); ++i)
        {
            std::string narrow;
            for (char16_t ch : m_avatars[i].name)
                narrow.push_back(ch < 0x80 ? static_cast<char>(ch) : '?');
            if (lower(narrow) == want)
            {
                m_selected = static_cast<int>(i);
                return true;
            }
        }
        return false;
    }
    if (m_cfg.selectIndex >= 0 && static_cast<size_t>(m_cfg.selectIndex) < m_avatars.size())
    {
        m_selected = m_cfg.selectIndex;
        return true;
    }
    return false;
}

bool LoginFlow::selectAvatar(size_t index)
{
    if (m_state != CharacterListReceived || index >= m_avatars.size())
        return false;
    m_selected = static_cast<int>(index);
    m_connectPending = true;
    return true;
}

// ---------------------------------------------------------------------------------------------------------------------
void LoginFlow::connectToCluster()
{
    m_connectPending = false;
    if (m_selected < 0 || static_cast<size_t>(m_selected) >= m_avatars.size())
        return;
    ClusterInfo *ci = findCluster(m_avatars[static_cast<size_t>(m_selected)].clusterId);
    if (!ci || !ci->statusKnown)
    {
        fail("the selected character's cluster has no LoginClusterStatus entry");
        return;
    }
    if (ci->status == LoginClusterStatus_ClusterData::S_down)
    {
        fail("the selected character's cluster is down");
        return;
    }
    const std::string host = m_cfg.connectionServerAddressOverride.empty() ? ci->address : m_cfg.connectionServerAddressOverride;
    const uint16_t port = m_cfg.connectionServerPortOverride ? m_cfg.connectionServerPortOverride : ci->port;
    std::string ip;
    if (!resolve(host, ip))
    {
        fail("cannot resolve the connection server address");
        return;
    }
    m_csUdp = m_manager.EstablishConnection(ip.c_str(), port);
    if (!m_csUdp)
    {
        fail("cannot create the connection server session");
        return;
    }
    m_cs.reset(new GameNetworkConnection(m_csUdp));
    m_cs->onOpened = [this]() { onConnectionServerOpened(); };
    m_cs->onClosed = [this](int reason) { onSessionClosed(false, reason); };
    registerConnectionServerHandlers();
    setState(ConnectionServerConnecting);
    log("connecting to the connection server of cluster \"" + ci->name + "\"");
}

void LoginFlow::onConnectionServerOpened()
{
    if (m_state != ConnectionServerConnecting)
        return;
    log("connection server session established");
    ClientIdMsg id(m_cfg.gameBitsToClear, m_token, m_cfg.networkVersion);
    sendOn(m_cs.get(), id);
    setState(ClientIdSent);
    // ConnectionServerConnection::onConnectionOpened -> updateLagStats() sends the first LagRequest at once (N, C)
    GameNetworkMessage lag("LagRequest");
    m_lagRequestMs = m_lastLagRequestSentMs = UdpMisc::Clock();
    sendOn(m_cs.get(), lag);
}

void LoginFlow::sendLagReport()
{
    GenericValueTypeMessage<std::pair<int32_t, int32_t>> report("LagReport", std::make_pair(m_connectionServerLag, m_gameServerLag));
    sendOn(m_cs.get(), report);
}

void LoginFlow::registerConnectionServerHandlers()
{
    GameNetworkMessageDispatcher &d = m_cs->dispatcher();
    d.registerHandler("ClientPermissionsMessage", [this](Archive::ReadIterator &it) {
        if (onLoginPhaseMessage)
            onLoginPhaseMessage("ClientPermissionsMessage", it.getBuffer(), it.getSize());
        ClientPermissionsMessage cpm(it);
        m_canLogin = cpm.getCanLogin();
        setState(PermissionsReceived);
        if (!m_canLogin && m_cfg.interactive)
            return;                                          // the screens tell the user (CuiLoginManager::receiveClientPermissions)
        if (!m_canLogin)
        {
            fail("the connection server denied the login (canLogin = false)");
            return;
        }
        m_selectPending = true; // SelectCharacter goes out on the next update() (C: same send group as the lag reports)
    });
    d.registerHandler("ConnectionServerLagResponse", [this](Archive::ReadIterator &) {
        m_connectionServerLag = static_cast<int>(UdpMisc::Clock() - m_lagRequestMs);
        sendLagReport();
    });
    d.registerHandler("GameServerLagResponse", [this](Archive::ReadIterator &) {
        m_gameServerLag = static_cast<int>(UdpMisc::Clock() - m_lagRequestMs);
        sendLagReport();
    });
    d.registerHandler("CmdStartScene", [this](Archive::ReadIterator &it) {
        if (onGameMessage)
            onGameMessage(it.getBuffer(), it.getSize());
        CmdStartScene s(it);
        m_haveScene = true;
        m_sceneName = s.getSceneName();
        m_sceneTemplate = s.getTemplateName();
        m_sceneDisableWorldSnapshot = s.getDisableWorldSnapshot();
        m_sceneTimeSeconds = s.getTimeSeconds();
        setState(SceneStarted);
        m_disconnectLoginPending = true; // H: the login session is no longer needed
        log("received CmdStartScene for scene \"" + m_sceneName + "\"");
    });
    d.registerHandler("ErrorMessage", [this](Archive::ReadIterator &it) {
        ErrorMessage e(it);
        if (onErrorMessage)
            onErrorMessage(e.getErrorName(), e.getDescription());
        fail("connection server sent ErrorMessage \"" + e.getErrorName() + "\"");
    });
    // ChatServerStatus, ParametersMessage, ServerTimeMessage, baselines, ... : not part of the login flow -> the game layer
    d.setUnhandled([this](uint32_t, const uint8_t *data, size_t size) {
        if (onGameMessage)
            onGameMessage(data, size);
    });
}

void LoginFlow::onSessionClosed(bool loginSession, int reason)
{
    if (m_shuttingDown || finished())
        return;
    if (onSessionEnded)
        onSessionEnded(loginSession, reason);
    if (!loginSession && m_cfg.interactive && m_state < SceneStarted)
    {
        // the cluster page / avatar page show the failure; the login session and the character list stay
        m_cs.reset();
        m_csUdp = nullptr;
        if (m_state >= ConnectionServerConnecting)
            setState(CharacterListReceived);
        return;
    }
    const char *what = UdpDisconnectReasonName(reason);
    if (loginSession)
    {
        if (m_cfg.interactive && m_state >= CharacterListReceived)
            return;                                          // the avatar page notices (hasLoginSession) and asks the user to reconnect
        if (m_state >= LoginConnecting && m_state < ConnectionServerConnecting)
            fail(std::string("login server session closed (") + what + ")");
        // after that the login session is not needed any more
    }
    else if (m_state < SceneReadySent || reason != cDisconnectReasonApplication)
    {
        fail(std::string("connection server session closed (") + what + ")");
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// the commands of the SwgCui screens
bool LoginFlow::connectToConnectionServer(const std::string &address, uint16_t port, const std::string &clusterName)
{
    if (finished() || m_state < ClusterListReceived)
        return false;
    disconnectConnectionServer();
    std::string ip;
    if (!resolve(address, ip))
    {
        log("cannot resolve the connection server address");
        return false;
    }
    m_csUdp = m_manager.EstablishConnection(ip.c_str(), port);
    if (!m_csUdp)
    {
        log("cannot create the connection server session");
        return false;
    }
    m_cs.reset(new GameNetworkConnection(m_csUdp));
    m_cs->onOpened = [this]() { onConnectionServerOpened(); };
    m_cs->onClosed = [this](int reason) { onSessionClosed(false, reason); };
    registerConnectionServerHandlers();
    m_selectPending = false;
    m_canLogin = false;
    setState(ConnectionServerConnecting);
    log("connecting to the connection server of cluster \"" + clusterName + "\"");
    return true;
}

void LoginFlow::disconnectConnectionServer()
{
    if (m_csUdp && m_csUdp->GetStatus() == UdpConnection::cStatusConnected)
    {
        m_shuttingDown = true;                    // a deliberate disconnect is not a failure
        m_csUdp->Disconnect(cDisconnectReasonApplication);
        m_shuttingDown = false;
    }
    m_cs.reset();
    m_csUdp = nullptr;
    m_selectPending = false;
    if (m_state >= ConnectionServerConnecting && m_state <= CharacterSelected)
        setState(CharacterListReceived);
}

void LoginFlow::disconnectLoginServer()
{
    if (m_loginUdp && m_loginUdp->GetStatus() == UdpConnection::cStatusConnected)
    {
        m_shuttingDown = true;
        m_loginUdp->Disconnect(cDisconnectReasonApplication);
        m_shuttingDown = false;
    }
    m_login.reset();
    m_loginUdp = nullptr;
}

bool LoginFlow::sendLogin(const GameNetworkMessage &message, bool reliable)
{
    if (!hasLoginSession())
        return false;
    if (onSend)
        onSend(message, message.pack(), reliable);
    return m_login->send(message, reliable);
}

bool LoginFlow::sendConnectionServer(const GameNetworkMessage &message, bool reliable)
{
    if (!hasConnectionServerSession())
        return false;
    if (onSend)
        onSend(message, message.pack(), reliable);
    const bool sent = m_cs->send(message, reliable);
    if (sent && message.getCmdName() == "SelectCharacter" && m_state < CharacterSelected)
        setState(CharacterSelected);
    return sent;
}

bool LoginFlow::hasLoginSession() const
{
    return m_login && m_login->isConnected();
}

bool LoginFlow::hasConnectionServerSession() const
{
    return m_cs && m_cs->isConnected();
}

// ---------------------------------------------------------------------------------------------------------------------
void LoginFlow::update()
{
    m_manager.GiveTime();
    if (finished())
        return;

    if (m_connectPending)
        connectToCluster();

    if (m_selectPending && m_cs && m_cs->isConnected())
    {
        m_selectPending = false;
        if (m_selected >= 0 && static_cast<size_t>(m_selected) < m_avatars.size())
        {
            SelectCharacter sel(m_avatars[static_cast<size_t>(m_selected)].networkId);
            sendOn(m_cs.get(), sel);
            setState(CharacterSelected);
            log("selected character " + std::to_string(m_selected) + " (cluster " + std::to_string(m_avatars[static_cast<size_t>(m_selected)].clusterId) + ")");
        }
    }

    if (m_disconnectLoginPending)
    {
        m_disconnectLoginPending = false;
        if (m_loginUdp && m_loginUdp->GetStatus() == UdpConnection::cStatusConnected)
        {
            m_shuttingDown = true; // suppress the closed callback for this deliberate disconnect
            m_loginUdp->Disconnect(cDisconnectReasonApplication);
            m_shuttingDown = false;
        }
    }

    const int64_t now = UdpMisc::Clock();
    // periodic lag probes (ConnectionServerConnection::updateLagStats, N)
    if (m_cs && m_cs->isConnected() && m_state >= ClientIdSent && m_cfg.lagRequestDelayMs > 0 &&
        now - m_lastLagRequestSentMs > m_cfg.lagRequestDelayMs)
    {
        GameNetworkMessage lag("LagRequest");
        m_lagRequestMs = m_lastLagRequestSentMs = now;
        sendOn(m_cs.get(), lag);
    }

    // a stage that makes no progress fails the flow (stages that wait for the user/caller are exempt)
    if (m_cfg.stageTimeoutMs > 0)
    {
        const bool waitingOnServer = (m_state >= LoginConnecting && m_state <= ClusterStatusReceived) ||
                                     (m_state >= ConnectionServerConnecting && m_state <= ClientIdSent) || m_state == CharacterSelected;
        if (waitingOnServer && now - m_stateEnteredMs > m_cfg.stageTimeoutMs)
            fail(std::string("timeout waiting in state ") + stateName(m_state));
    }
}

bool LoginFlow::sendGame(const GameNetworkMessage &message, bool reliable)
{
    if (!m_cs || !m_cs->isConnected() || m_state < SceneStarted)
        return false;
    if (onSend)
        onSend(message, message.pack(), reliable);
    return m_cs->send(message, reliable);
}

bool LoginFlow::sceneLoaded()
{
    if (m_state != SceneStarted || !m_cs)
        return false;
    CmdSceneReady ready;
    if (!sendOn(m_cs.get(), ready))
        return false;
    setState(SceneReadySent);
    return true;
}

void LoginFlow::shutdown()
{
    if (m_shuttingDown)
        return;
    m_shuttingDown = true;
    if (m_csUdp && m_csUdp->GetStatus() == UdpConnection::cStatusConnected)
        m_csUdp->Disconnect(cDisconnectReasonApplication);
    if (m_loginUdp && m_loginUdp->GetStatus() == UdpConnection::cStatusConnected)
        m_loginUdp->Disconnect(cDisconnectReasonApplication);
    m_shuttingDown = false;
    if (m_state != Failed && m_state != Disconnected && m_state != Idle)
        setState(Disconnected);
}
