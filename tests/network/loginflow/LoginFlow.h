// LoginFlow.h -- client-side login / character-select / scene-start state machine.
//
// The original spreads this over several classes:
//   LoginConnection  vtable  (GameNetworkConnection subclass, sends LoginClientId when opened)
//   ConnectionServerConnection vtable  (sends ClientIdMsg when opened, lag probes)
//   GameNetworkConnection  vtable / NetworkHandler
//   GameNetwork::Listener  vtable  (receives LoginClientToken, CmdStartScene, ErrorMessage, ...)
//   CuiLoginManagerNamespace::Listener (LoginEnumCluster, LoginClusterStatus, EnumerateCharacterId
//                              ClientPermissionsMessage -> cluster / avatar lists)
//   SwgCuiClusterSelection / SwgCuiAvatarSelection (user picks cluster + avatar; SelectCharacter sent on pick)
// This class condenses their behaviour into one testable state machine that is driven by update() and by received
// messages. The ORDER of states and of the messages the client sends is the one of the original client; the UI
// (cluster/avatar screens, delays) is replaced by the selection options in LoginFlowConfig.
//
// Message flow (B/C):
//   login server (UDP, [ClientGame] loginServerAddress0 / loginServerPort0):
//     c->s LoginClientId(id, password, version)           when the connection opens                   B C
//     s->c LoginClientToken, LoginEnumCluster, LoginClusterStatus, EnumerateCharacterId                B C
//   connection server (address/port from the chosen cluster's LoginClusterStatus entry):
//     c->s ClientIdMsg(gameBits 0, token, version) + LagRequest when the connection opens             B C N
//     s->c ClientPermissionsMessage (+ ConnectionServerLagResponse, GameServerLagResponse)              C
//     c->s LagReport per lag response; one frame after the permissions: SelectCharacter(networkId)   C (deferred: H)
//     s->c ChatServerStatus, CmdStartScene, ParametersMessage, <world baselines ...>                   C
//     c->s CmdSceneReady once the scene finished loading (caller: sceneLoaded())                       C
#ifndef SWG_CLIENT_LOGINFLOW_H
#define SWG_CLIENT_LOGINFLOW_H

#include "ClientLoginMessages.h"
#include "GameNetworkConnection.h"
#include "LoginMessages.h"
#include "UdpManager.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

class ConfigFile;

struct LoginFlowConfig
{
    // [ClientGame] loginServerAddress0 / loginServerPort0 (fallback loginServerAddress "localhost" / loginServerPort
    // 44453 = 0xADA5, defaults B; indexed keys "loginServerAddress%i" B)
    std::string loginServerAddress = "localhost";
    uint16_t loginServerPort = 44453;
    // [ClientGame] loginClientID / loginClientPassword (default "", B), autoConnectToLoginServer
    std::string loginId;
    std::string loginPassword; // never logged; wiped from the flow after LoginClientId is sent
    bool autoConnectToLoginServer = false;
    // [SharedNetworkMessages] version (B); default is the literal "20050408-18:00"
    std::string networkVersion = kNetworkVersionId;
    // [ClientGame] gameBitsToClear (B string; default 0, capture 0)
    uint32_t gameBitsToClear = 0;
    // [ClientGame] lagRequestDelay (default 600000 ms, B): minimum time between lag probes
    int lagRequestDelayMs = 600000;
    // the SwgCui screens drive the flow (the user types the credentials, picks the cluster and the character): a denied login permission or a lost connection
    // server session is reported through the callbacks below instead of failing the flow
    bool interactive = false;

    // ---- selection (the original asks the user in SwgCuiAvatarSelection) ----
    int selectIndex = -1;           // index into the EnumerateCharacterId list, -1 = do not select
    int64_t selectNetworkId = 0;    // or select by network id (0 = unused)
    std::string selectName;         // or by name, case-insensitive (ASCII); [ClientGame] launcherAvatarName (N, string B)

    // ---- hooks / test options ----
    int stageTimeoutMs = 30000;     // 0 = none; a stage that makes no progress fails the flow
    // host -> dotted IPv4. nullptr = numeric addresses only (offline tests). LoginFlow::resolveHostIPv4 does DNS.
    std::function<bool(const std::string &host, std::string &ipv4)> resolver;
    std::string connectionServerAddressOverride; // when set, used instead of the LoginClusterStatus address
    uint16_t connectionServerPortOverride = 0;

    // Fill from a loaded swgemu.cfg (see the keys above).
    static LoginFlowConfig fromConfig(const ConfigFile &config);
};

class LoginFlow
{
public:
    // Order matters: this is the state sequence the original client goes through.
    enum State
    {
        Idle,
        LoginConnecting,           // UdpConnection to the login server negotiating
        LoginIdSent,               // LoginClientId sent
        TokenReceived,             // LoginClientToken
        ClusterListReceived,       // LoginEnumCluster
        ClusterStatusReceived,     // LoginClusterStatus
        CharacterListReceived,     // EnumerateCharacterId
        ConnectionServerConnecting,
        ClientIdSent,              // ClientIdMsg (+ LagRequest) sent
        PermissionsReceived,       // ClientPermissionsMessage
        CharacterSelected,         // SelectCharacter sent
        SceneStarted,              // CmdStartScene
        SceneReadySent,            // CmdSceneReady sent
        Disconnected,              // shutdown() completed
        Failed
    };
    static const char *stateName(State s);

    struct ClusterInfo
    {
        uint32_t id = 0;
        std::string name;
        std::string address;   // from LoginClusterStatus (empty until received)
        uint16_t port = 0;
        uint16_t pingPort = 0;
        int32_t status = 0;    // LoginClusterStatus_ClusterData::Status
        bool statusKnown = false;
        int32_t timeZone = 0;
    };
    typedef EnumerateCharacterId_Chardata AvatarInfo;

    typedef std::function<void(const GameNetworkMessage &message, const Archive::ByteStream &packed, bool reliable)> SendObserver;

    // `manager` must outlive the flow (declare the manager first in the owner).
    LoginFlow(const LoginFlowConfig &config, UdpManager &manager);
    ~LoginFlow();

    bool start();                 // begin connecting to the login server
    void update();                // pump the UdpManager, then run deferred actions (connect, SelectCharacter, timeouts)
    bool selectAvatar(size_t index); // connect to its cluster's connection server and select it (needs CharacterListReceived)
    bool sceneLoaded();           // send CmdSceneReady (needs SceneStarted)
    // forwarding to the SwgCui login screens (CuiLoginManager::getListener->receiveMessage) and their commands
    // the packed message (u16 count, u32 type, ...) of LoginClientToken, LoginEnumCluster, LoginClusterStatus, EnumerateCharacterId (login server) and
    // ClientPermissionsMessage (connection server), called before the flow handles it
    std::function<void(const char *name, const uint8_t *data, size_t size)> onLoginPhaseMessage;
    // an ErrorMessage of either server (error name, description), before the flow fails
    std::function<void(const std::string &errorName, const std::string &description)> onErrorMessage;
    // a session ended (login session true / false), before the flow reacts (interactive flows keep going when it is the connection server's)
    std::function<void(bool loginSession, int reason)> onSessionEnded;
    // opens the connection server session of a cluster (GameNetwork::connectConnectionServer); the login session must have delivered the token
    bool connectToConnectionServer(const std::string &address, uint16_t port, const std::string &clusterName);
    void disconnectConnectionServer();                       // GameNetwork: the session ends, the flow goes back to the character list
    void disconnectLoginServer();                            // GameNetwork
    bool sendLogin(const GameNetworkMessage &message, bool reliable = true);             // the login session (DeleteCharacterMessage ...)
    bool sendConnectionServer(const GameNetworkMessage &message, bool reliable = true);  // the connection server session (SelectCharacter moves the state on)
    bool hasLoginSession() const;                            // the login session exists and is connected
    bool hasConnectionServerSession() const;
    // In-world (game layer) plumbing, used by GameSession: every message that arrives on the connection server session after
    // the login-phase handlers (plus a copy of CmdStartScene) is handed to `onGameMessage` as the raw packed
    // message (u16 count, u32 type, ...). sendGame() sends any message on the connection server session once it is open;
    // `reliable` false = bare application packet (the original sends ObjControllerMessage data transforms that way).
    bool sendGame(const GameNetworkMessage &message, bool reliable = true);
    std::function<void(const uint8_t *data, size_t size)> onGameMessage;
    void shutdown();              // terminate both sessions cleanly

    State state() const { return m_state; }
    const std::vector<State> &history() const { return m_history; }
    bool finished() const { return m_state == Failed || m_state == Disconnected; }
    const std::string &failureReason() const { return m_failure; }      // sanitized: never contains credentials
    const std::vector<ClusterInfo> &clusters() const { return m_clusters; }
    const std::vector<AvatarInfo> &avatars() const { return m_avatars; }
    int32_t maxCharactersPerAccount() const { return m_maxCharacters; }
    bool canLogin() const { return m_canLogin; }
    bool hasStartScene() const { return m_haveScene; }
    const std::string &startSceneName() const { return m_sceneName; }
    const std::string &startTemplateName() const { return m_sceneTemplate; }
    bool startDisableWorldSnapshot() const { return m_sceneDisableWorldSnapshot; }   // CmdStartScene +0x38
    long long startTimeSeconds() const { return m_sceneTimeSeconds; }                // CmdStartScene timeSeconds (the server time that GroundScene turns into the time of day)
    int connectionServerLagMs() const { return m_connectionServerLag; }
    int gameServerLagMs() const { return m_gameServerLag; }

    // Observers (a test can record every message the flow sends; the log receives sanitized state changes).
    SendObserver onSend;
    std::function<void(State)> onStateChanged;
    std::function<void(const std::string &)> onLog; // sanitized text only

    // For tests: the underlying sessions (valid while the flow has created them).
    UdpConnection *loginUdpConnection() const { return m_loginUdp; }
    UdpConnection *connectionServerUdpConnection() const { return m_csUdp; }
    // Test hook: act as if the handshake completed on the given session (call UdpConnection::ForceConnected first).
    void notifyConnectComplete(UdpConnection *connection);

    // DNS (getaddrinfo, IPv4). Only used when a resolver is configured with it: this is the only call that contacts a
    // name server, and it is never made by the offline tests.
    static bool resolveHostIPv4(const std::string &host, std::string &ipv4);

private:
    void setState(State s);
    void fail(const std::string &reason);
    void log(const std::string &text);
    bool resolve(const std::string &host, std::string &ipv4);
    bool sendOn(GameNetworkConnection *connection, const GameNetworkMessage &message);
    void registerLoginHandlers();
    void registerConnectionServerHandlers();
    void onLoginOpened();
    void onConnectionServerOpened();
    void onSessionClosed(bool loginSession, int reason);
    void connectToCluster();
    void sendLagReport();
    bool resolveSelection();
    ClusterInfo *findCluster(uint32_t id);

    LoginFlowConfig m_cfg;
    UdpManager &m_manager;
    State m_state = Idle;
    std::vector<State> m_history;
    std::string m_failure;
    int64_t m_stateEnteredMs = 0;

    std::unique_ptr<GameNetworkConnection> m_login;
    std::unique_ptr<GameNetworkConnection> m_cs;
    UdpConnection *m_loginUdp = nullptr;
    UdpConnection *m_csUdp = nullptr;

    Archive::ByteStream m_token;
    uint32_t m_stationId = 0;
    std::vector<ClusterInfo> m_clusters;
    std::vector<AvatarInfo> m_avatars;
    int32_t m_maxCharacters = 0;
    int m_selected = -1;              // avatar index to select
    bool m_connectPending = false;    // deferred: open the connection server session
    bool m_selectPending = false;     // deferred: SelectCharacter (one update() after the permissions)
    bool m_disconnectLoginPending = false;
    bool m_canLogin = false;
    bool m_haveScene = false;
    std::string m_sceneName, m_sceneTemplate;
    bool m_sceneDisableWorldSnapshot = false;
    long long m_sceneTimeSeconds = 0;
    int64_t m_lagRequestMs = 0;
    int64_t m_lastLagRequestSentMs = 0;
    int m_connectionServerLag = 0, m_gameServerLag = 0;
    bool m_shuttingDown = false;
};

#endif
