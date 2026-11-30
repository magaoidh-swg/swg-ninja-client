// UdpConnectionMT.h -- the thread-safe, reference-counted facade the sharedNetwork layer uses instead of UdpConnection.
//
#ifndef SWG_NETWORK_CONNECTION_UDPCONNECTIONMT_H
#define SWG_NETWORK_CONNECTION_UDPCONNECTIONMT_H

#include "UdpConnection.h"
#include "UdpHandlerMT.h"
#include "UdpLibrary.h"

#include <cstdint>

class LogicalPacket;
class UdpConnectionHandlerInternal;
class UdpManagerMT;

// UdpIpAddress (UdpLibrary): a 32-bit IPv4 address; GetAddress writes the dotted-decimal text (inet_ntoa).
struct UdpIpAddress
{
    UdpIpAddress() : address(0) {}
    explicit UdpIpAddress(uint32_t networkOrderAddress) : address(networkOrderAddress) {}
    char *GetAddress(char *buffer) const;
    uint32_t address;   // network byte order (as stored in the original, *(udp+0x20))
};

// UdpChannelStatus is the library's 0x30-byte struct (UdpLibrary.h).  Connection::getOldestUnacknowledgedAge reads +0x14,
// getCongestionWindowSize reads +0x28 and getAckAveragePing reads +0x2C
// (channel argument 4 = cUdpChannelReliable1).

class UdpConnectionMT
{
public:
    typedef UdpConnection::Status Status;

    void AddRef();
    void Release();

    void processReceive(unsigned char const *data, int dataLen);
    void processTerminated();
    void processConnectComplete();

    bool Send(UdpChannel channel, unsigned char const *data, int dataLen);
    bool Send(UdpChannel channel, LogicalPacket const *packet);
    void Disconnect(int flushTimeout = 0);

    int GetDisconnectReason() const;
    void *GetPassThroughData() const;
    Status GetStatus() const;
    int TotalPendingBytes() const;
    unsigned short ServerSyncStampShort() const;
    unsigned long ServerSyncStampLong() const;
    UdpIpAddress GetDestinationIp() const;
    int GetDestinationPort() const;
    void GetChannelStatus(UdpChannel channel, UdpChannelStatus *channelStatus) const;
    int LastReceive() const;
    int LastSend() const;

    void SetHandler(UdpConnectionHandlerMT *handler);
    void SetPassThroughData(void *passThroughData);
    void SetNoDataTimeout(int noDataTimeout);

    // the wrapped library connection (needed by Events and by tests)
    UdpConnection *getUdpConnection() const { return m_udpConnection; }
    // transport-level send performed on the network thread (Events::EventSendRaw / EventSendLogicalPacket)
    bool sendNow(UdpChannel channel, unsigned char const *data, int dataLen);

    // Wraps a library connection (the constructor is private in the original too: only UdpManagerMT, the manager handler and
    // EventConnectRequest construct it).  The new wrapper holds one reference.
    static UdpConnectionMT *wrap(UdpConnection *udpConnection, UdpManagerMT *manager);

private:
    UdpConnectionMT(UdpConnectionMT const &);
    UdpConnectionMT &operator=(UdpConnectionMT const &);

private:
    friend class UdpManagerMT;
    friend class UdpManagerHandlerMT;
    friend class UdpManagerHandlerInternal;
    friend class UdpConnectionHandlerInternal;
    // `manager` is kept alive for as long as this wrapper exists: the repository's UdpManager owns its UdpConnection objects,
    // the original reference-counted them independently (see class comment).
    UdpConnectionMT(UdpConnection *udpConnection, UdpManagerMT *manager);
    ~UdpConnectionMT();

private:
    int m_refCount;
    UdpConnection *m_udpConnection;
    void *m_passThroughData;
    UdpConnectionHandlerInternal *m_connectionHandlerInternal;
    UdpManagerMT *m_manager;
};

#endif
