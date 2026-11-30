// NetworkHandler.h -- base class of Connection and Service plus the process-wide network pump (dispatch / update / statistics).
//
#ifndef SWG_NETWORK_CONNECTION_NETWORKHANDLER_H
#define SWG_NETWORK_CONNECTION_NETWORKHANDLER_H

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

class Connection;
class LogicalPacket;
class ManagerHandler;
class Service;
class UdpConnectionMT;
class UdpManagerMT;

class NetworkHandler
{
public:
    NetworkHandler();
    virtual ~NetworkHandler() = 0;

    static void install();
    static void remove();
    static void dispatch();
    static void flushAndConfirmAll();
    static int getBytesReceivedThisFrame();
    static int getBytesSentThisFrame();
    static int getPacketsReceivedThisFrame();
    static int getPacketsSentThisFrame();

    static int getRecvTotalCompressedByteCount();
    static int getRecvTotalUncompressedByteCount();
    static int getSendTotalCompressedByteCount();
    static int getSendTotalUncompressedByteCount();
    static double getTotalCompressionRatio();           // ManagerHandler

    static const std::string &getHostName();
    static const std::vector<std::pair<std::string, std::string> > &getInterfaceAddresses();
    static bool isAddressLocal(const std::string &address);
    static void update();
    static void clearBytesThisFrame();
    static void reportMessage(const std::string &message, int size);

    virtual void onConnectionOpened(UdpConnectionMT *) = 0;
    const std::string &getBindAddress() const { return m_bindAddress; }
    unsigned short getBindPort() const { return m_bindPort; }
    virtual void onConnectionClosed(Connection *) = 0;
    void setBindAddress(const std::string &address);
    void setBindPort(unsigned short port);
    static bool removing();
    LogicalPacket const *createPacket(unsigned char const *data, int size);
    void releasePacket(LogicalPacket const *p);
    static bool isPortReserved(unsigned short port);
    static void onTerminate(Connection *ended);

    // test seam: clears every process-wide static (services, queues, counters) back to its initial value
    static void resetForTesting();
    static int getInputQueueSizeForTesting();
    static int getDeferredDisconnectCountForTesting();
    static int getServiceCountForTesting();
    static int getUdpManagerCountForTesting();
    static std::vector<std::pair<std::string, std::pair<int, int> > > getMessageCountsForTesting();

protected:
    friend class ConnectionHandler;
    friend class ManagerHandler;
    friend class Connection;
    friend class Service;

    static void reportBytesSent(int bytes);
    static void reportBytesReceived(int bytes);
    static void onConnect(void *callback, UdpConnectionMT *connection);
    static void onReceive(Connection *, const unsigned char *, int);
    static void onReceive(void *, UdpConnectionMT *from, const unsigned char *bytes, int count);
    static void onTerminate(void *owner, UdpConnectionMT *ended);
    static uint64_t getCurrentFrame();

    void newManager(UdpManagerMT *);
    void newService(Service *);
    void removeService(Service *);
    virtual int flushAndConfirmAllData() = 0;
    static void disconnectConnection(Connection *);

private:
    NetworkHandler &operator=(const NetworkHandler &rhs);
    NetworkHandler(const NetworkHandler &source);

private:
    unsigned short m_bindPort;                          // +4
    std::string m_bindAddress;                          // +8
protected:
    UdpManagerMT *m_udpManager;                         // +0x14
    ManagerHandler *m_managerHandler;                   // +0x18
};

#endif
