// GameNetwork.cpp -- see GameNetwork.h.
#include "SharedRemoteDebugServer.h"
#include "GameNetwork.h"

#include "ByteStream.h"
#include "ClientController.h"
#include "ClientGameNetworkConnection.h"
#include "ClientLoginMessages.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ConnectionServerConnection.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "GameMessageEnvelope.h"
#include "GameNetworkExternals.h"
#include "GameNetworkMessage.h"
#include "GameNetworkWireLog.h"   // test infrastructure: the outgoing message stream of an offline run
#include "InstallTimer.h"
#include "LoginConnection.h"
#include "LoginMessages.h"
#include "NetworkController.h"
#include "NetworkIdManager.h"
#include "NetworkHandler.h"
#include "NetworkSetupData.h"
#include "ObjControllerMessages.h"
#include "Receiver.h"
#include "Vector.h"
#include "X87ClientSequences.h"   // the x87 sequences of this file as ml64 routines on x64
#include "World.h"

#include <cstdio>
#include <cstring>

namespace
{
    GameNetwork *s_instance = 0;
    char s_clusterName[128];
    char s_userName[128];
    uint32_t s_droppedControllerPayloads = 0;   // reconstruction: controller messages whose payload has no queue form
    size_t s_lastSendSize = 0;               // the size of the shared send stream after the last send

    // the process wide Transceivers
    typedef MessageDispatch::Transceiver<const GameNetwork::Messages::LoginServerConnectionChanged::Payload &, GameNetwork::Messages::LoginServerConnectionChanged> LoginChangedTransceiver;
    typedef MessageDispatch::Transceiver<const GameNetwork::Messages::ConnectionServerConnectionChanged::Payload &, GameNetwork::Messages::ConnectionServerConnectionChanged>
        ConnectionServerChangedTransceiver;
    LoginChangedTransceiver &loginServerConnectionChanged() { static LoginChangedTransceiver *const t = new LoginChangedTransceiver; return *t; }
    ConnectionServerChangedTransceiver &connectionServerConnectionChanged() { static ConnectionServerChangedTransceiver *const t = new ConnectionServerChangedTransceiver; return *t; }

    void snprintfTerminated(char *buffer, size_t size, const char *format, ...)
    {
        va_list args;
        va_start(args, format);
        std::vsnprintf(buffer, size, format, args);
        va_end(args);
        buffer[size - 1] = '\0';
    }
}

// ======================================================================================================================================
// the Listener (constructor, receiveMessage)
// ======================================================================================================================================
class GameNetwork::Listener : public MessageDispatch::Receiver
{
public:
    Listener();
    virtual void receiveMessage(const MessageDispatch::Emitter &source, const MessageDispatch::MessageBase &message);
};

GameNetwork::Listener::Listener() : MessageDispatch::Receiver()
{
    connectToMessage("LoginConnectionOpened");
    connectToMessage("LoginConnectionClosed");
    connectToMessage("ConnectionServerConnectionOpened");
    connectToMessage("ConnectionServerConnectionClosed");
    connectToMessage("LoginClientToken");
    connectToMessage("GameConnectionClosed");
    connectToMessage("CmdStartScene");
    connectToMessage("ObjControllerMessage");
    connectToMessage("ErrorMessage");
    connectToMessage("ParametersMessage");
}

void GameNetwork::Listener::receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
{
    if (!s_instance)
        return;
    const GameMessageEnvelope *const envelope = dynamic_cast<const GameMessageEnvelope *>(&message);
    try
    {
        if (message.isType("LoginConnectionOpened"))
        {
            const bool connected = true;
            loginServerConnectionChanged().emitMessage(connected);
        }
        else if (message.isType("LoginConnectionClosed"))
        {
            s_instance->receiveLoginServerClosed();
        }
        else if (message.isType("ConnectionServerConnectionOpened"))
        {
            s_instance->receiveConnectionServerConnectionOpened();
        }
        else if (message.isType("ConnectionServerConnectionClosed"))
        {
            s_instance->receiveConnectionServerConnectionClosed();
        }
        else if (message.isType("LoginClientToken"))
        {
            if (!envelope)
                return;
            Archive::ReadIterator ri = envelope->getReadIterator();
            const LoginClientToken t(ri);
            s_instance->receiveLoginClientToken(t);
        }
        else if (message.isType("CmdStartScene"))
        {
            if (!envelope)
                return;
            Archive::ReadIterator ri = envelope->getReadIterator();
            const CmdStartScene s(ri);
            s_instance->receiveCmdStartScene(s);
        }
        else if (message.isType("ObjControllerMessage"))
        {
            if (!envelope)
                return;
            Archive::ReadIterator ri = envelope->getReadIterator();
            ObjControllerMessage c(ri);
            s_instance->receiveObjControllerMessage(c);
        }
        else if (message.isType("ErrorMessage"))
        {
            if (!envelope)
                return;
            Archive::ReadIterator ri = envelope->getReadIterator();
            const ErrorMessage e(ri);
            if (e.getFatal())
                Fatal("Server Forced Fatal: %s : %s", e.getErrorName().c_str(), e.getDescription().c_str());
        }
        else if (message.isType("ParametersMessage"))
        {
            if (!envelope)
                return;
            Archive::ReadIterator ri = envelope->getReadIterator();
            const ParametersMessage msg(ri);
            s_instance->receiveParametersMessage(msg);
        }
        // "GameConnectionClosed" is connected to but not handled by the original
    }
    catch (const Archive::ReadException &)
    {
        // the original's message constructors throw out of the dispatch (an unhandled exception); a malformed message is dropped here
        Warning("GameNetwork::Listener: dropped a malformed message of type %08x", static_cast<unsigned>(message.getType()));
    }
}

// ======================================================================================================================================
// construction
// ======================================================================================================================================
GameNetwork::GameNetwork()
    : m_listener(new Listener),
      m_connectionServer(0),
      m_loginServer(0),
      m_loginToken(0),
      m_userName(GameNetworkExternals::hooks().config.loginClientId),
      m_userPassword(GameNetworkExternals::hooks().config.loginClientPassword),
      m_userIpAddress(),
      m_centralServerName(),
      m_pendingCentralServerName(),
      m_loginTokenLength(0),
      m_userPort(0),
      m_acceptSceneCommand(false),
      m_stationId(GameNetworkExternals::hooks().getConfiguredStationId()),     // ConfigFile::getKeyInt("Station", "stationId", 0)
      m_taskConnection(0),
      m_weatherUpdateInterval(0)
{
    GameNetworkExternals::Hooks &hooks = GameNetworkExternals::hooks();
    const uint16_t taskConnectionPort = hooks.config.taskConnectionPort;
    if (taskConnectionPort != 0)
    {
        const std::string &taskConnectionAddress = hooks.config.taskConnectionAddress;
        if (!taskConnectionAddress.empty())
            m_taskConnection = hooks.createTaskConnection(taskConnectionAddress, taskConnectionPort);
    }

    SharedRemoteDebugServer::install();                           // starts only with [SharedFoundation] useRemoteDebug; the retail default is off

    std::strcpy(s_clusterName, "Cluster: unknown\n");
    hooks.addCrashDynamicText(s_clusterName);
    snprintfTerminated(s_userName, sizeof(s_userName), "User: %d unknown\n", m_stationId);
    if (!hooks.config.anonymousCrashReports)
        hooks.addCrashDynamicText(s_userName);
    hooks.addCrashStaticText(hooks.config.allowCustomerContact ? "Contact: 1\n" : "Contact: 0\n");   // "Contact: %s\n" with "1" / "0"
}

GameNetwork::~GameNetwork()
{
    GameNetworkExternals::Hooks &hooks = GameNetworkExternals::hooks();
    hooks.removeCrashDynamicText(s_clusterName);
    if (!hooks.config.anonymousCrashReports)
        hooks.removeCrashDynamicText(s_userName);
    if (m_taskConnection)
        hooks.destroyTaskConnection(m_taskConnection);
    delete m_listener;
    m_listener = 0;
    delete[] m_loginToken;
    m_loginToken = 0;
    delete m_connectionServer;
    m_connectionServer = 0;
    if (m_loginServer)
    {
        m_loginServer->disconnect();
        m_loginServer = 0;
    }
    SharedRemoteDebugServer::remove();                            // before the member vectors are freed
}

void GameNetwork::install()
{
    InstallTimer const installTimer("GameNetwork::install");
    s_instance = new GameNetwork;
    ExitChain::add(&GameNetwork::remove, "GameNetwork::remove", 0, false);
}

// the destructor and the deallocation; the original leaves dangling, here the pointer is cleared
void GameNetwork::remove()
{
    delete s_instance;
    s_instance = 0;
}

bool GameNetwork::isInstalled() { return s_instance != 0; }

// ======================================================================================================================================
// connections
// ======================================================================================================================================
void GameNetwork::addObject(Object *newObject)
{
    World::queueObject(newObject);
}

void GameNetwork::connectLoginServer(const std::string &address, unsigned short port)
{
    disconnectLoginServer();
    NetworkSetupData setup;
    setup.useTcp = false;     // a configured [SharedNetwork] useTcp is overridden
    s_instance->m_loginServer = new LoginConnection(address, port, setup);
}

void GameNetwork::connectConnectionServer(const std::string &address, unsigned short port, const std::string &name)
{
    disconnectConnectionServer();
    NetworkSetupData setup;
    setup.useTcp = false;     // a configured [SharedNetwork] useTcp is overridden
    s_instance->m_connectionServer = new ConnectionServerConnection(address, port, setup);
    s_instance->m_pendingCentralServerName = name;
}

void GameNetwork::disconnectLoginServer()
{
    if (s_instance->m_loginServer)
    {
        s_instance->m_loginServer->disconnect();
        s_instance->m_loginServer = 0;
    }
}

// Connection::disconnect, the pointer is cleared and the ConnectionServerConnectionChanged transceiver runs with TRUE (the retail code stores 1 for
// both the opened and the closed notification of the connection server; only the login server closed notification passes false)
void GameNetwork::disconnectConnectionServer()
{
    if (s_instance->m_connectionServer)
    {
        s_instance->m_connectionServer->disconnect();
        s_instance->m_connectionServer = 0;
        const bool value = true;
        connectionServerConnectionChanged().emitMessage(value);
    }
}

bool GameNetwork::isConnectedToLoginServer() { return s_instance->m_loginServer != 0; }
bool GameNetwork::isConnectedToConnectionServer() { return s_instance->m_connectionServer != 0; }

Object *GameNetwork::findObject(NetworkId id) { return NetworkIdManager::getObjectById(id); }

const unsigned char *GameNetwork::getLoginToken() { return s_instance->m_loginToken; }
uint16_t GameNetwork::getLoginTokenLength() { return s_instance->m_loginTokenLength; }
const std::string &GameNetwork::getUserName() { return s_instance->m_userName; }
const std::string &GameNetwork::getUserPassword() { return s_instance->m_userPassword; }
const std::string &GameNetwork::getCentralServerName() { return s_instance->m_centralServerName; }
const int &GameNetwork::getStationId() { return s_instance->m_stationId; }
ConnectionServerConnection *GameNetwork::getConnectionServerConnection() { return s_instance->m_connectionServer; }
LoginConnection *GameNetwork::getLoginServerConnection() { return s_instance->m_loginServer; }
int GameNetwork::getWeatherUpdateInterval() { return s_instance->m_weatherUpdateInterval; }
const char *GameNetwork::getClusterCrashText() { return s_clusterName; }
const char *GameNetwork::getUserCrashText() { return s_userName; }
size_t GameNetwork::getLastSendSizeForTesting() { return s_lastSendSize; }
uint32_t GameNetwork::getDroppedControllerPayloadCount() { return s_droppedControllerPayloads; }
void GameNetwork::setPendingCentralServerNameForTesting(const std::string &name) { s_instance->m_pendingCentralServerName = name; }
const std::string &GameNetwork::getPendingCentralServerNameForTesting() { return s_instance->m_pendingCentralServerName; }
bool GameNetwork::getAcceptSceneCommandForTesting() { return s_instance->m_acceptSceneCommand; }
void GameNetwork::setConnectionServerConnectionForTesting(ConnectionServerConnection *connection) { s_instance->m_connectionServer = connection; }

uint32_t GameNetwork::getServerSyncStampLong()
{
    // A host that never installed GameNetwork (the world replay; the original's Game::install always does) reads 0 like an unconnected client
    // NebulaManagerClient::update (GroundScene) asks every frame
    if (s_instance && s_instance->m_connectionServer)
        return s_instance->m_connectionServer->getServerSyncStampLong();
    return 0;
}

unsigned int GameNetwork::syncStampShortDeltaTime(short time1, short time2)
{
    const unsigned short delta = static_cast<unsigned short>(time2 - time1);
    if (delta > 0x7fff)
        return 0xffffu - delta;
    return delta;
}

unsigned int GameNetwork::syncStampLongDeltaTime(int time1, int time2)
{
    const unsigned int delta = static_cast<unsigned int>(time2) - static_cast<unsigned int>(time1);
    if (delta > 0x7fffffffu)
        return 0xffffffffu - delta;
    return delta;
}

// the signed delta in milliseconds times 0.001f (the float constant), kept in the x87 register until the caller stores it
float GameNetwork::computeDeltaTimeInSeconds(uint32_t syncStampLong)
{
    const int delta = static_cast<int>(syncStampLongDeltaTime(static_cast<int>(getServerSyncStampLong()), static_cast<int>(syncStampLong)));
    return X87Client::fildMulToFloat(delta, 0.001f);   // the same instructions as an ml64 routine
}

void GameNetwork::update()
{
    if (!s_instance)
        return;
    NetworkHandler::update();
    NetworkHandler::dispatch();
    if (s_instance->m_connectionServer)
    {
        s_instance->m_connectionServer->endFrame();
        s_instance->m_connectionServer->probeLag();
    }
    NetworkHandler::clearBytesThisFrame();
}

void GameNetwork::send(const GameNetworkMessage &outboundMessage, bool reliable)
{
    if (s_instance->m_connectionServer)
    {
        const Archive::ByteStream packed = outboundMessage.pack();   // the shared stream is reset (size 0) and packed
        s_lastSendSize = packed.getSize();
        s_instance->m_connectionServer->send(packed, reliable);
        return;
    }
    if (GameNetworkWireLog::enabled())   // test infrastructure (offline runs only): what the game would have sent -- the original drops it
        GameNetworkWireLog::record(GameNetworkWireLog::D_none, outboundMessage.pack(), reliable);
    if (!ClientObjectExternals::hooks().getSinglePlayer())
        Warning("GameNetwork::send attempt to send message [%s] with no connection server connection.", outboundMessage.getCmdName().c_str());
}

void GameNetwork::sendToLoginServer(const GameNetworkMessage &outboundMessage, bool reliable)
{
    if (s_instance->m_loginServer)
    {
        const Archive::ByteStream packed = outboundMessage.pack();
        s_instance->m_loginServer->send(packed, reliable);
    }
    else if (GameNetworkWireLog::enabled())   // test infrastructure (offline runs only): what the game would have sent -- the original sends nothing
        GameNetworkWireLog::record(GameNetworkWireLog::D_none, outboundMessage.pack(), reliable);
}

void GameNetwork::sendTaskCommand(const GameNetworkMessage &command)
{
    if (s_instance->m_taskConnection)
        GameNetworkExternals::hooks().sendTaskCommand(s_instance->m_taskConnection, command);
}

// the CmdSceneReady message goes to the connection server (reliably) when there is one
void GameNetwork::setSceneChannel()
{
    if (s_instance->m_connectionServer)
    {
        const CmdSceneReady ready;
        send(ready, true);
    }
}

void GameNetwork::setUserName(const std::string &newUserName)
{
    s_instance->m_userName = newUserName;
}

void GameNetwork::setUserPassword(const std::string &newUserPassword)
{
    s_instance->m_userPassword = newUserPassword;
}

void GameNetwork::setAcceptSceneCommand(bool accept)
{
    s_instance->m_acceptSceneCommand = accept;
}

void GameNetwork::startScene(const std::string &sceneName, const NetworkId &characterObjectId, const std::string &characterTemplateName, const Vector &startPosition,
                             float timeInSeconds, bool disableWorldSnapshot)
{
    GameNetworkExternals::Hooks &hooks = GameNetworkExternals::hooks();
    if (hooks.leaveGroundScene())   // dynamic_cast<GroundScene *>(Game::getScene): IoWin teardown + the deleting destructor
        setAcceptSceneCommand(true);

    if (!hooks.createGroundScene(sceneName, characterObjectId, characterTemplateName, startPosition, timeInSeconds, disableWorldSnapshot))   // Game::setScene
        Warning("Could not load scene %s", sceneName.c_str());
}

// ======================================================================================================================================
// the receive handlers
// ======================================================================================================================================
// the pending cluster name becomes the central server name, the status line is rewritten, the resource type and object attribute caches are cleared and
// the connection server transceiver runs with true
void GameNetwork::receiveConnectionServerConnectionOpened()
{
    m_centralServerName = m_pendingCentralServerName;
    snprintfTerminated(s_clusterName, sizeof(s_clusterName), "Cluster: %s\n", m_centralServerName.c_str());
    m_pendingCentralServerName.clear();
    GameNetworkExternals::hooks().clearResourceTypes();
    GameNetworkExternals::hooks().clearObjectAttributes();
    const bool value = true;
    connectionServerConnectionChanged().emitMessage(value);
}

void GameNetwork::receiveLoginClientToken(const LoginClientToken &t)
{
    delete[] m_loginToken;
    // the length is the byte sized difference of the two token pointers (an 8 bit subtraction): the token
    // size modulo 256, stored zero extended in the 16 bit length
    const Archive::ByteStream &token = t.getToken();
    m_loginTokenLength = static_cast<uint16_t>(static_cast<uint8_t>(token.getSize() & 0xff));
    m_loginToken = new unsigned char[m_loginTokenLength];
    if (m_loginTokenLength)
        std::memcpy(m_loginToken, token.getBuffer(), m_loginTokenLength);
    m_stationId = static_cast<int>(t.getStationId());
    setUserName(t.getUsername());
    snprintfTerminated(s_userName, sizeof(s_userName), "User: %d %s\n", m_stationId, m_userName.c_str());
}

void GameNetwork::receiveCmdStartScene(const CmdStartScene &s)
{
    if (m_acceptSceneCommand)
    {
        const NetworkId characterObjectId(s.getObjectId());
        const NetworkVector &p = s.getStartPosition();
        const Vector startPosition(p.x, p.y, p.z);
        startScene(s.getSceneName(), characterObjectId, s.getTemplateName(), startPosition, static_cast<float>(s.getTimeSeconds()), s.getDisableWorldSnapshot());
        return;
    }
    Warning("Discarding CmdStartScene message because we don't want to enter a scene right now.");
}

void GameNetwork::receiveObjControllerMessage(ObjControllerMessage &c)
{
    Object *const object = NetworkIdManager::getObjectById(NetworkId(c.getActorId()));
    if (object)
    {
        ClientObject *const clientObject = object->asClientObject();
        if (clientObject && object->getController() == 0)
        {
            clientObject->createDefaultController();
            object->scheduleForAlter();
        }

        NetworkController *const controller = dynamic_cast<NetworkController *>(object->getController());
        if (controller && dynamic_cast<ClientController *>(controller))
        {
            MessageQueue::Data *const data = GameNetworkExternals::hooks().makeControllerData(c);   // the payload of the message
            if (!data && c.getData())
            {
                // reconstruction: the payload is on the wire but has no MessageQueue::Data class in this build (not every controller message body has one).  The
                // original always has the object; a controller handler reads it without a test, so the message is not appended without it.
                ++s_droppedControllerPayloads;
                return;
            }
            controller->appendMessage(c.getMessageId(), c.getValue(), data, (c.getFlags() & 0xfffffffeu) | 4u);
            return;
        }
    }
    // no controller to hand the payload to: the original deletes the payload here; in this build none was created
}

void GameNetwork::receiveParametersMessage(const ParametersMessage &msg)
{
    m_weatherUpdateInterval = msg.getValue();
}

void GameNetwork::receiveConnectionServerConnectionClosed()
{
    m_centralServerName.clear();
    m_connectionServer = 0;
    const bool value = true;       // the retail code stores 1 (see disconnectConnectionServer)
    connectionServerConnectionChanged().emitMessage(value);
}

void GameNetwork::receiveLoginServerClosed()
{
    m_loginServer = 0;
    const bool value = false;
    loginServerConnectionChanged().emitMessage(value);
}
