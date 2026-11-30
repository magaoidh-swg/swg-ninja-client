// ClientGameNetworkConnection.h -- the client side GameNetworkConnection: a sharedNetwork Connection that turns every received application packet into a
// message on its MessageDispatch::Emitter, and throttles unreliable sends.
//
// NAME: the original RTTI name is GameNetworkConnection (clientGame).  The repository already has a class of that name in src/shared/network/networkMessages
// (a UdpConnection glue used by the early network tests), so this class carries the Client prefix; ConnectionServerConnection and LoginConnection derive
// from it exactly like in the original.
//
#ifndef SWG_CLIENT_GAME_GAMENETWORK_CLIENTGAMENETWORKCONNECTION_H
#define SWG_CLIENT_GAME_GAMENETWORK_CLIENTGAMENETWORKCONNECTION_H

#include "Connection.h"
#include "Emitter.h"
#include "Message.h"

#include <cstdint>
#include <string>

class GameNetworkMessage;

// the "ConnectionOverflowing" status message (MessageBase type "ConnectionOverflowing", the pending byte count at +8, vtable)
class ConnectionOverflowingMessage : public MessageDispatch::MessageBase
{
public:
    explicit ConnectionOverflowingMessage(unsigned int bytesPending) : MessageDispatch::MessageBase("ConnectionOverflowing"), m_bytesPending(bytesPending) {}
    unsigned int getBytesPending() const { return m_bytesPending; }

private:
    unsigned int m_bytesPending;
};

// The unreliable send throttle and receive window of GameNetworkConnection (members +0xd8 .. +0xe5), the logic, and the first half of
// as a plain struct so that it can be tested against the original code without a connection.  All times are the low 32 bits of Clock::timeMs.
struct UnreliableThrottle
{
    UnreliableThrottle() : lastUnreliableSend(0), lastReceive(0), interval(0x96), unreliableSent(false), received(false) {}

    // false while the interval after the last unreliable send has not passed and no unreliable message was sent since the last endFrame; otherwise the
    // send time is stamped, the flag set and true returned
    bool canSendUnreliable(uint32_t now)
    {
        if (!unreliableSent && now <= interval + lastUnreliableSend)
            return false;
        lastUnreliableSend = now;
        unreliableSent = true;
        return true;
    }
    // after an unreliable send the interval doubles (while below 10000 ms) when the last receive is older than (last receive + interval); the send flag and
    // the receive flag are cleared
    void endFrame(uint32_t now)
    {
        if (unreliableSent)
        {
            if (lastReceive + interval < now && interval < 10000)
                interval *= 2;
            unreliableSent = false;
        }
        received = false;
    }
    // first half: the first receive since the last endFrame; inside the (last receive + interval) window the interval halves (not below 150)
    void noteReceive(uint32_t now)
    {
        if (!received)
        {
            if (now < lastReceive + interval)
            {
                const uint32_t half = interval >> 1;
                interval = half < 0x96 ? 0x96 : half;
            }
            received = true;
            lastReceive = now;
        }
    }

    uint32_t lastUnreliableSend;   // +0xd8
    uint32_t lastReceive;          // +0xdc
    uint32_t interval;             // +0xe0
    bool unreliableSent;           // +0xe4
    bool received;                 // +0xe5
};

class ClientGameNetworkConnection : public Connection
{
public:
    ClientGameNetworkConnection(const std::string &remoteAddress, unsigned short remotePort, const NetworkSetupData &setup);
    virtual ~ClientGameNetworkConnection();

    static void install();
    static void remove();
    static bool isInstalled();

    virtual void onConnectionClosed();
    virtual void onConnectionOpened();
    virtual void onConnectionOverflowing(const unsigned int bytesPending);
    virtual void onReceive(const Archive::ByteStream &bs);
    virtual void send(const Archive::ByteStream &data, const bool reliable);
    void send(const GameNetworkMessage &message, bool reliable);
    using Connection::onConnectionOpened;
    using Connection::onConnectionClosed;

    bool canSendUnreliable();
    void endFrame();

    MessageDispatch::Emitter &getEmitter() { return m_emitter; }
    const MessageDispatch::Emitter &getEmitter() const { return m_emitter; }

    uint32_t getReceivedByteCount() const { return m_bytesReceived; }     // +0xd0
    uint32_t getSentByteCount() const { return m_bytesSent; }             // +0xd4
    uint32_t getUnreliableInterval() const { return m_throttle.interval; }   // +0xe0
    uint32_t getSendingMessageType() const { return m_sendingType; }      // +0xf0

    // ---- test seams (no counterpart in the original) ----------------------------------------------------------------------------
    // the millisecond clock (Clock::timeMs); NULL = Clock::timeMs
    typedef int64_t (*TimeSource)();
    static void setTimeSource(TimeSource source);

protected:
    // emits one of the status messages ("ConnectionOpened", ...) on the emitter
    void emitStatus(const char *name);
    uint32_t now() const;
    // diagnostics (not in the original): a connection class that acts on a received message itself, before the base onReceive emits it (ConnectionServerConnection
    // onReceive answers the lag messages), names itself here; the routing audit then counts the connection as a consumer of that message.  The mark is for the next
    // onReceive of the base class only.
    static void markConsumedByConnection(const char *description);

    MessageDispatch::Emitter m_emitter;   // +0xc8

private:
    ClientGameNetworkConnection(const ClientGameNetworkConnection &);
    ClientGameNetworkConnection &operator=(const ClientGameNetworkConnection &);

    uint32_t m_bytesReceived;       // +0xd0
    uint32_t m_bytesSent;           // +0xd4
    UnreliableThrottle m_throttle;  // +0xd8 .. +0xe5
    uint32_t m_createdAt;           // +0xe8
    uint32_t m_createdAt2;          // +0xec
    uint32_t m_sendingType;         // +0xf0
};

#endif
