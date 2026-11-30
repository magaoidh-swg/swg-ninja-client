// Connection.h -- one network connection (UDP session, or TCP when useTcp is set) with deferred sends, statistics and overflow control.
//
#ifndef SWG_NETWORK_CONNECTION_CONNECTION_H
#define SWG_NETWORK_CONNECTION_CONNECTION_H

#include "NetworkHandler.h"
#include "Watcher.h"

#include <string>
#include <vector>

namespace Archive
{
    class ByteStream;
}

class ConnectionHandler;
class DeferredSend;
class LogicalPacket;
class NetworkSetupData;
class Service;
class TcpClient;
class UdpConnectionMT;

class Connection : public NetworkHandler
{
public:
    Connection(const std::string &remoteAddress, const unsigned short remotePort, const NetworkSetupData &setup);
    Connection(UdpConnectionMT *newConnection, TcpClient *tcp);

    void disconnect();
    void describeConnection(const std::string &);
    const std::string &getConnectionDescription() const;
    const std::string &getRemoteAddress() const;
    unsigned short getRemotePort() const;
    const UdpConnectionMT *getUdpConnection() const;
    UdpConnectionMT *getUdpConnection();
    WatchedByList &getWatchedByList() const { return m_watchedByList; }
    uint16_t getServerSyncStampShort() const;
    uint32_t getServerSyncStampLong() const;
    Service *getService();
    int getPendingBytes() const;
    int getOldestUnacknowledgedAge() const;
    int getCongestionWindowSize() const;
    int getAckAveragePing() const;
    int getLastSend() const;
    int getLastReceive() const;
    TcpClient *getTcpClient();
    void setTcpClientPendingSendAllocatedSizeLimit(unsigned int limit);

    virtual void onConnectionClosed() = 0;
    virtual void onConnectionOpened() = 0;
    virtual void onConnectionOverflowing(const unsigned int bytesPending);
    virtual void onConnectionStalled(const unsigned long stallTimeMs);
    virtual void reportReceive(const Archive::ByteStream &bs);
    virtual void reportSend(const Archive::ByteStream &bs);
    virtual void onReceive(const Archive::ByteStream &bs) = 0;
    void receive(const Archive::ByteStream &message);
    virtual void send(const Archive::ByteStream &data, const bool reliable);
    void sendSharedPacket(const LogicalPacket *packet, const bool reliable);
    void setNoDataTimeout(const int timeout);
    void setOverflowLimit(const int newLimit);
    void setDisconnecting();
    void setDisconnectReason(char const *fmt, ...);
    std::string const &getDisconnectReason() const;

    static void install();                                                  // thunk -> TcpClient::install
    static void remove();
    static int getConnectionCountForTesting();

protected:
    friend class Service;
    friend class NetworkHandler;
    friend class TcpClient;
    virtual ~Connection();
    virtual void onConnectionClosed(Connection *);
    virtual void onConnectionOpened(UdpConnectionMT *);
    virtual int flushAndConfirmAllData();
    void setService(Service *owner);
    void receive(const unsigned char *const buffer, int length);
    static void update();

    virtual bool isNetLogConnection() const;

private:
    Connection &operator=(const Connection &rhs);
    Connection(const Connection &source);

    void checkOverflow(unsigned int bytesPending);
    void flush();
    void reportSend(const int sendSize);
    void reportDeferredMessages() const;

protected:
    UdpConnectionMT *udpConnection;                                         // +0x1C
    std::vector<std::pair<std::string, int> > m_pendingPackets;             // +0x20
    uint64_t m_currentFrame;                                                // +0x30

private:
    std::string m_remoteAddress;                                            // +0x38
    unsigned short m_remotePort;                                            // +0x44
    std::vector<DeferredSend *> m_deferredMessages;                         // +0x48
    int m_deferredDataSize;                                                 // +0x54
    mutable WatchedByList m_watchedByList;                                  // +0x58
    int m_overflowLimit;                                                    // +0x5C
    int m_bytesReceived;                                                    // +0x60
    int m_bytesSent;                                                        // +0x64
    int m_sendPeakBytesPerSecond;                                           // +0x68
    int m_sendAverageBytesPerSecond;                                        // +0x6C
    unsigned long m_connectionStartTime;                                    // +0x70
    int m_recvPeakBytesPerSecond;                                           // +0x74
    int m_recvAverageBytesPerSecond;                                        // +0x78
    unsigned long m_lastRecvTime;                                           // +0x7C
    unsigned long m_lastSendTime;                                           // +0x80
    unsigned long m_lastRecvReportTime;                                     // +0x84
    unsigned long m_lastSendReportTime;                                     // +0x88
    unsigned long m_recvBytesReportInterval;                                // +0x8C
    unsigned long m_sendBytesReportInterval;                                // +0x90
    Service *m_service;                                                     // +0x94
    std::string m_description;                                              // +0x98
    ConnectionHandler *m_connectionHandler;                                 // +0xA4
    TcpClient *m_tcpClient;                                                 // +0xA8
    Archive::ByteStream *m_tcpHeader;                                       // +0xAC
    Archive::ByteStream *m_tcpInput;                                        // +0xB0
    bool m_disconnecting;                                                   // +0xB4
    std::string m_disconnectReason;                                         // +0xB8
};

#endif
