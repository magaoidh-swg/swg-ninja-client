// ClientGameNetworkConnection.cpp -- see ClientGameNetworkConnection.h.
#include "ClientGameNetworkConnection.h"
#include "GameMessageAudit.h"

#include "Clock.h"
#include "DebugFlags.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "GameMessageEnvelope.h"
#include "GameNetworkMessage.h"
#include "GameNetworkWireLog.h"   // test infrastructure: the outgoing message stream of an offline run
#include "InstallTimer.h"
#include "LoginConnection.h"
#include "Message.h"

namespace
{
    // test infrastructure: the destination of a recorded message -- the login server connection or the connection server connection
    GameNetworkWireLog::Destination wireDestination(const ClientGameNetworkConnection *connection)
    {
        return dynamic_cast<const LoginConnection *>(connection) ? GameNetworkWireLog::D_loginServer : GameNetworkWireLog::D_connectionServer;
    }

    bool s_installed = false;
    bool s_logNetworkTraffic = false;
    bool s_logMessageRouting = false;  // not in the original: ClientGame/logMessageRouting writes the per message type routing table when the layer is removed
    const char *s_connectionConsumer = 0;   // not in the original: see markConsumedByConnection
    ClientGameNetworkConnection::TimeSource s_timeSource = 0;

    void removeStub() { ClientGameNetworkConnection::remove(); }
}

void ClientGameNetworkConnection::install()
{
    InstallTimer const installTimer("GameNetworkConnection::install");   // the string
    DebugFlags::registerFlag(s_logNetworkTraffic, "ClientGame", "logNetworkTraffic");
    DebugFlags::registerFlag(s_logMessageRouting, "ClientGame", "logMessageRouting");
    ExitChain::add(&removeStub, "ParticleManager::remove", 0, false);   // the original's label (a copy and paste slip in the 2005 source)
    s_installed = true;
}

// DebugFlags::unregisterFlag, the installed flag is cleared
void ClientGameNetworkConnection::remove()
{
    if (s_logMessageRouting)
        GameMessageAudit::writeSummary();
    DebugFlags::unregisterFlag(s_logMessageRouting);
    DebugFlags::unregisterFlag(s_logNetworkTraffic);
    s_installed = false;
}

bool ClientGameNetworkConnection::isInstalled() { return s_installed; }

void ClientGameNetworkConnection::setTimeSource(TimeSource source) { s_timeSource = source; }

uint32_t ClientGameNetworkConnection::now() const
{
    // Clock::timeMs (the low 32 bits are what the connection keeps)
    return static_cast<uint32_t>(s_timeSource ? s_timeSource() : Clock::timeMs());
}

ClientGameNetworkConnection::ClientGameNetworkConnection(const std::string &remoteAddress, unsigned short remotePort, const NetworkSetupData &setup)
    : Connection(remoteAddress, remotePort, setup),
      m_emitter(),
      m_bytesReceived(0),
      m_bytesSent(0),
      m_throttle(),
      m_createdAt(0),
      m_createdAt2(0),
      m_sendingType(0)
{
    m_createdAt = now();
    m_createdAt2 = now();
}

// the destructor only runs Connection::~Connection
ClientGameNetworkConnection::~ClientGameNetworkConnection() {}

void ClientGameNetworkConnection::emitStatus(const char *name)
{
    // the original keeps one guarded static MessageBase per status name
    MessageDispatch::MessageBase message(name);
    m_emitter.emitMessage(message);
}

void ClientGameNetworkConnection::onConnectionClosed()
{
    emitStatus("ConnectionClosed");
}

void ClientGameNetworkConnection::onConnectionOpened()
{
    emitStatus("ConnectionOpened");
    setNoDataTimeout(600000);
}

void ClientGameNetworkConnection::onConnectionOverflowing(const unsigned int bytesPending)
{
    ConnectionOverflowingMessage message(bytesPending);
    m_emitter.emitMessage(message);
}

void ClientGameNetworkConnection::onReceive(const Archive::ByteStream &bs)
{
    m_throttle.noteReceive(now());

    uint16_t memberCount = 0;
    uint32_t type = 0;
    if (GameNetworkMessage::peekHeader(bs.getBuffer(), bs.getSize(), memberCount, type))
    {
        // GameNetworkMessage(ReadIterator) + Emitter::emitMessage
        GameMessageEnvelope envelope(static_cast<unsigned long>(type), bs);
        // diagnostics (not in the original): the routing audit asks every path that can consume the message (the emitter, the MessageManager's receivers and
        // callbacks, the router's listener, the connection class itself) and logs the first message of a type nobody consumes
        const char *const consumedByConnection = s_connectionConsumer;
        s_connectionConsumer = 0;
        GameMessageAudit::noteReceived(m_emitter, type, consumedByConnection);
        m_emitter.emitMessage(envelope);
    }
    else
    {
        // the original's message constructor throws a ReadException that nothing catches; the packet is dropped here
        Warning("ClientGameNetworkConnection::onReceive: dropped a packet of %u byte(s) without a message header", static_cast<unsigned>(bs.getSize()));
    }
    m_bytesReceived += static_cast<uint32_t>(bs.getSize());
}

// not in the original: see the header
void ClientGameNetworkConnection::markConsumedByConnection(const char *description)
{
    s_connectionConsumer = description;
}

bool ClientGameNetworkConnection::canSendUnreliable()
{
    return m_throttle.canSendUnreliable(now());
}

void ClientGameNetworkConnection::endFrame()
{
    m_throttle.endFrame(now());
}

void ClientGameNetworkConnection::send(const GameNetworkMessage &message, bool reliable)
{
    if (!reliable && !canSendUnreliable())
        return;
    m_sendingType = message.getType();
    const Archive::ByteStream packed = message.pack();
    if (GameNetworkWireLog::enabled())    // test infrastructure, not in the original (offline runs only)
        GameNetworkWireLog::record(wireDestination(this), packed, reliable);
    Connection::send(packed, reliable);   // the original calls Connection::send directly
}

void ClientGameNetworkConnection::send(const Archive::ByteStream &data, const bool reliable)
{
    if (!reliable && !canSendUnreliable())
        return;
    m_bytesSent += static_cast<uint32_t>(data.getSize());
    if (GameNetworkWireLog::enabled())    // test infrastructure, not in the original (offline runs only)
        GameNetworkWireLog::record(wireDestination(this), data, reliable);
    Connection::send(data, reliable);
    m_sendingType = 0;
}
