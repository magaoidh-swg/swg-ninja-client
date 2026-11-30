// GameNetwork.h -- the clientGame network hub: owns the login server and connection server connections, the login token and the user / cluster state, listens to
// the connection messages and routes the scene start, the object controller messages and the server parameters; every other package sends through it.
//
#ifndef SWG_CLIENT_GAME_GAMENETWORK_GAMENETWORK_H
#define SWG_CLIENT_GAME_GAMENETWORK_GAMENETWORK_H

#include "NetworkId.h"
#include "Transceiver.h"

#include <cstdint>
#include <string>

class ClientIdMsg;
class CmdStartScene;
class ConnectionServerConnection;
class GameNetworkMessage;
class LoginClientToken;
class LoginConnection;
class Object;
class ObjControllerMessage;
class ParametersMessage;

class GameNetwork
{
public:
    // the Transceiver messages (payload: the connection state the receivers are told about)
    struct Messages
    {
        struct LoginServerConnectionChanged { typedef bool Payload; };
        struct ConnectionServerConnectionChanged { typedef bool Payload; };
    };

    static void install();
    static void remove();
    static bool isInstalled();

    static void addObject(Object *newObject);
    static void connectLoginServer(const std::string &address, unsigned short port);
    static void connectConnectionServer(const std::string &address, unsigned short port, const std::string &name);
    static void disconnectLoginServer();
    static void disconnectConnectionServer();
    static bool isConnectedToLoginServer();
    static bool isConnectedToConnectionServer();                                                       // getConnectionServerConnection() != NULL
    static Object *findObject(NetworkId id);
    static const unsigned char *getLoginToken();
    static uint16_t getLoginTokenLength();
    static const std::string &getUserName();
    static const std::string &getUserPassword();
    static const std::string &getCentralServerName();
    static const int &getStationId();
    static ConnectionServerConnection *getConnectionServerConnection();
    static LoginConnection *getLoginServerConnection();                                                // +0x0c
    static int getWeatherUpdateInterval();                                                             // +0x60
    static uint32_t getServerSyncStampLong();
    static unsigned int syncStampShortDeltaTime(short time1, short time2);
    static unsigned int syncStampLongDeltaTime(int time1, int time2);
    static float computeDeltaTimeInSeconds(uint32_t syncStampLong);
    static void update();
    static void send(const GameNetworkMessage &outboundMessage, bool reliable);
    static void sendToLoginServer(const GameNetworkMessage &outboundMessage, bool reliable);
    static void sendTaskCommand(const GameNetworkMessage &command);
    static void setSceneChannel();
    static void setUserName(const std::string &newUserName);
    static void setUserPassword(const std::string &newUserPassword);
    static void setAcceptSceneCommand(bool accept);
    static void startScene(const std::string &sceneName, const NetworkId &characterObjectId, const std::string &characterTemplateName, const class Vector &startPosition,
                           float timeInSeconds, bool disableWorldSnapshot);

    // the buffers the original registers as dynamic crash report text
    static const char *getClusterCrashText();
    static const char *getUserCrashText();

    // reconstruction: the ObjControllerMessages did not deliver because their payload has no MessageQueue::Data form yet (diagnostics)
    static uint32_t getDroppedControllerPayloadCount();

    // ---- test seams (no counterpart in the original) ------------------------------------------------------------------------------
    // the shared send stream bytes of the last GameNetwork::send
    static size_t getLastSendSizeForTesting();
    // the cluster name that the next ConnectionServerConnectionOpened makes the central server name (connectConnectionServer stores it, +0x44)
    static void setPendingCentralServerNameForTesting(const std::string &name);
    static const std::string &getPendingCentralServerNameForTesting();
    static bool getAcceptSceneCommandForTesting();
    // installs a connection object as the connection server connection without ownership questions (a recording subclass in the replay test)
    static void setConnectionServerConnectionForTesting(ConnectionServerConnection *connection);

private:
    GameNetwork();
    ~GameNetwork();

    void receiveConnectionServerConnectionOpened();
    void receiveLoginClientToken(const LoginClientToken &t);
    void receiveCmdStartScene(const CmdStartScene &s);
    void receiveObjControllerMessage(ObjControllerMessage &c);
    void receiveParametersMessage(const ParametersMessage &msg);
    void receiveConnectionServerConnectionClosed();
    void receiveLoginServerClosed();

    class Listener;
    friend class Listener;

    Listener *m_listener;                          // +0x00
    ConnectionServerConnection *m_connectionServer;   // +0x04
    LoginConnection *m_loginServer;                // +0x0c
    unsigned char *m_loginToken;                   // +0x10
    std::string m_userName;                        // +0x14
    std::string m_userPassword;                    // +0x20
    std::string m_userIpAddress;                   // +0x2c
    std::string m_centralServerName;               // +0x38
    std::string m_pendingCentralServerName;        // +0x44
    uint16_t m_loginTokenLength;                   // +0x50
    uint16_t m_userPort;                           // +0x52
    bool m_acceptSceneCommand;                     // +0x54
    int m_stationId;                               // +0x58
    void *m_taskConnection;                        // +0x5c
    int m_weatherUpdateInterval;                   // +0x60
};

#endif
