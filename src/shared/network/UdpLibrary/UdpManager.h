// UdpManager.h -- owns the non-blocking Winsock2 UDP socket and the connections on it.
//
// Function-by-function reconstruction of the original manager code
//   Params::Params  defaults (see UdpLibrary.h)
//   UdpManager::UdpManager  copies Params (0x59 dwords), clamps maxRawPacketSize to 0x4000, maxDataHoldSize/-1 -> maxRawPacketSize
//                                      (and min'ed with it), builds the connection hash tables and the priority queue, WSAStartup, then
//                                      CreateAndBindSocket: portRange == 0 -> bind(port); else try port + ((i + rand() % range) % range) until one binds
//   CreateAndBindSocket  socket(AF_INET, SOCK_DGRAM), FIONBIO, SO_SNDBUF = outgoingBufferSize, SO_RCVBUF = incomingBufferSize
//                                      remembers the default IP_TTL (getsockopt 0/7 -> manager+0x1B4), binds bindIpAddress (inet_addr) or INADDR_ANY;
//                                      error condition 1 = socket() failed, 2 = bind failed
//   ~UdpManager  disconnects every connection with reason ManagerDeleted (4), closes the socket, WSACleanup
//   EstablishConnection  numeric address (inet_addr) or gethostbyname; refuses when the connection table is full or the address
//                                      is already connected (the reconstruction allows duplicates: the offline replay tools open several rx
//                                      connections to one dummy address)
//   GiveTime  poll the socket (ActualReceive) until it is empty or maxPollingTime elapsed; the stamp of the first empty
//                                      read is "last empty socket buffer"; processingInducedLag = time since it at each packet; then every
//                                      connection whose scheduled time has come gets GiveTime (priority queue in the original, a per-connection
//                                      next-time here: identical observable scheduling) and disconnected connections are reaped
//   ActualReceive  recvfrom; WSAECONNRESET (ICMP port unreachable) -> UdpConnection::PortUnreachable of the matching connection
//                                      and a zero-length "packet"; incoming-loss simulation
//   ProcessRawPacket  00 1C PortAlive ignored; known sender -> UdpConnection::ProcessRawPacket; unknown sender: a 14-byte 00 01
//                                      Connect (protocol 2) is accepted when the handler is set and a slot is free (server role), 00 1E RequestRemap
//                                      with matching connect code + encrypt code (+ same address unless allowAddressRemapping) re-binds the
//                                      connection to the new address/port, otherwise replyUnreachableConnection answers with 00 1D (never to 00 1D
//                                      or 00 05)
//   ActualSend  statistics, outgoing-loss simulation, sendto
//   SendPortAlive  temporarily sets IP_TTL = 5 on the socket, sends 00 1C, restores the default TTL
//   RemoveConnection  unregisters from the address/connect-code tables and the priority queue
// Not reproduced: the byte-rate simulators (simulateIncomingByteRate/simulateOutgoingByteRate), packet history, pooled/wrapped logical
// packet pools (allocation strategy only) and the UdpManagerMT thread wrapper (the client runs without it).
// Server-accept mode and loss simulation are TEST-ONLY additions (never used against a live host).
#ifndef SWG_NETWORK_UDPMANAGER_H
#define SWG_NETWORK_UDPMANAGER_H

#include "UdpConnection.h"
#include "UdpLibrary.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

// The handler object of the original UdpManager::Params (Params+0, UdpManagerHandlerInternal in the client) as far as the encrypt passes use it: the four
// OnUserSupplied* callbacks the encrypt methods 1 and 2 call with the connection.  The sharedNetwork layer (UdpManagerMT) sets them to its handler, so that
// ManagerHandler::OnUserSuppliedEncrypt / Decrypt compress the packets and count the bytes; an empty callback leaves the pass to the codec.
struct UdpUserSuppliedHandler
{
    typedef std::function<int(UdpConnection *connection, uint8_t *dest, const uint8_t *src, int len)> Callback;
    Callback encrypt;      // OnUserSuppliedEncrypt   (method 1)
    Callback decrypt;      // OnUserSuppliedDecrypt
    Callback encrypt2;     // OnUserSuppliedEncrypt2  (method 2)
    Callback decrypt2;     // OnUserSuppliedDecrypt2
    bool any() const { return encrypt || decrypt || encrypt2 || decrypt2; }
};

class UdpManager
{
public:
    enum ErrorCondition { cErrorNone = 0, cErrorCreateFailed = 1, cErrorBindFailed = 2 };

    explicit UdpManager(const UdpManagerParams &params);
    ~UdpManager();

    bool IsValid() const { return m_socket != ~(uintptr_t)0; }
    ErrorCondition GetErrorCondition() const { return m_errorCondition; }
    uint16_t GetLocalPort() const;
    const UdpManagerParams &GetParams() const { return m_params; }

    UdpConnection *EstablishConnection(const char *address, uint16_t port, int timeout = -1);

    // server role (test-only): called for every accepted connection
    std::function<void(UdpConnection *)> onConnectRequest;
    // observer (tests/tools): called with every datagram the library hands to the socket, before the send-disabled/loss filters
    std::function<void(const uint8_t *data, int len, uint32_t ip, uint16_t port)> onRawSend;
    // the user supplied encrypt passes (see UdpUserSuppliedHandler); set by UdpManagerMT, empty = the built-in passes
    UdpUserSuppliedHandler userSupplied;

    // pumps the socket and gives time to every connection that is due; returns the number of datagrams processed
    int GiveTime(int maxPollingTime = 1000, bool giveConnectionsTime = true);

    // ---- called by UdpConnection ----
    void ActualSend(UdpConnection *from, const uint8_t *data, int dataLen, uint32_t ip, uint16_t port);
    void SendPortAlive(uint32_t ip, uint16_t port);
    void RemoveConnection(UdpConnection *con);
    int64_t PriorityQueueProcessingStamp() const { return m_priorityQueueProcessingStamp; }
    int ProcessingInducedLag() const { return m_processingInducedLag; }
    void CountApplicationPacketSent() { ++m_applicationPacketsSent; }

    // public so the offline tools/tests can inject datagrams
    void ProcessRawPacket(uint32_t ip, uint16_t port, const uint8_t *data, int dataLen);

    UdpConnection *AddressGetConnection(uint32_t ip, uint16_t port) const;
    UdpConnection *ConnectCodeGetConnection(uint32_t connectCode) const;

    const std::vector<std::unique_ptr<UdpConnection>> &Connections() const { return m_connections; }
    void DestroyDisconnected();
    int ActiveConnectionCount() const;

private:
    void CreateAndBindSocket(int usePort);
    void CloseSocket();
    int ActualReceive(uint8_t *buffer, int bufferLen, uint32_t *ip, uint16_t *port); // >0 length, 0 ICMP/zero length, -1 nothing
    void ActualSendHelper(const uint8_t *data, int dataLen, uint32_t ip, uint16_t port);

    UdpManagerParams m_params;
    uintptr_t m_socket;
    ErrorCondition m_errorCondition = cErrorNone;
    int m_defaultTtl = 32;                                  // +0x1B4
    std::vector<std::unique_ptr<UdpConnection>> m_connections;
    int64_t m_lastEmptySocketBufferStamp = 0;               // +0x1A8
    int m_processingInducedLag = 0;                         // +0x1B0
    int64_t m_priorityQueueProcessingStamp = 0;             // +0x188
    uint64_t m_applicationPacketsSent = 0;
    std::vector<uint8_t> m_receiveBuffer;
};

#endif
