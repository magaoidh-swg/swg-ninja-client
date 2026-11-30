// UdpManager.cpp -- see UdpManager.h.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>

#include "UdpManager.h"

#include "UdpMisc.h"

#include <algorithm>
#include <cstring>

#pragma comment(lib, "ws2_32.lib")

#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)
#endif

namespace
{
    struct WinsockInit
    {
        bool ok;
        WinsockInit()
        {
            WSADATA d;
            ok = WSAStartup(MAKEWORD(2, 2), &d) == 0;
        }
        ~WinsockInit() { if (ok) WSACleanup(); }
    };
    WinsockInit &winsock()
    {
        static WinsockInit w;
        return w;
    }

    // CRT rand() % 100 < percent in the original; the reconstruction uses its own deterministic generator
    bool simulateLoss(int percent)
    {
        return percent > 0 && (int)(UdpMisc::Random() % 100u) < percent;
    }
}

UdpManager::UdpManager(const UdpManagerParams &params) : m_params(params), m_socket(~(uintptr_t)0)
{
    m_params.maxRawPacketSize = std::min<int>(m_params.maxRawPacketSize, cUdpHardMaxRawPacketSize);
    if (m_params.maxDataHoldSize == -1)
        m_params.maxDataHoldSize = m_params.maxRawPacketSize;
    m_params.maxDataHoldSize = std::min(m_params.maxDataHoldSize, m_params.maxRawPacketSize);
    UdpMisc::SeedRandom(m_params.randomSeed ? m_params.randomSeed : (uint32_t)UdpMisc::Clock() ^ 0x5EED1234u);
    m_receiveBuffer.assign((size_t)std::max(m_params.maxRawPacketSize, 16) + 64, 0);
    if (!winsock().ok)
    {
        m_errorCondition = cErrorCreateFailed;
        return;
    }
    if (m_params.portRange == 0)
        CreateAndBindSocket(m_params.port);
    else
    {
        const int range = m_params.portRange;
        const int start = (int)(UdpMisc::Random() % (uint32_t)range);
        for (int i = 0; i < range; ++i)
        {
            CreateAndBindSocket((short)(((i + start) % range) + m_params.port));
            if (m_errorCondition != cErrorBindFailed)
                break;
        }
    }
}

UdpManager::~UdpManager()
{
    for (auto &c : m_connections)
        if (c->IsAttached())
            c->InternalDisconnect(0, cDisconnectReasonManagerDeleted);
    CloseSocket();
}

void UdpManager::CreateAndBindSocket(int usePort)
{
    CloseSocket();
    m_errorCondition = cErrorNone;
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET)
    {
        m_errorCondition = cErrorCreateFailed;
        return;
    }
    u_long nonBlocking = 1;
    ioctlsocket(s, FIONBIO, &nonBlocking);
    int v = m_params.outgoingBufferSize;
    setsockopt(s, SOL_SOCKET, SO_SNDBUF, reinterpret_cast<const char *>(&v), sizeof(v));
    v = m_params.incomingBufferSize;
    setsockopt(s, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<const char *>(&v), sizeof(v));
    int ttl = 0, ttlLen = sizeof(ttl);
    if (getsockopt(s, IPPROTO_IP, IP_TTL, reinterpret_cast<char *>(&ttl), &ttlLen) == 0)
        m_defaultTtl = ttl;
    if (!m_params.processIcmpErrors)
    {
        // without ICMP processing Windows' WSAECONNRESET on UDP sockets is only noise
        BOOL off = FALSE;
        DWORD ret = 0;
        WSAIoctl(s, SIO_UDP_CONNRESET, &off, sizeof(off), nullptr, 0, &ret, nullptr, nullptr);
    }

    sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_port = htons((u_short)usePort);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (m_params.bindLoopbackOnly)
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    else if (!m_params.bindIpAddress.empty())
    {
        const unsigned long a = inet_addr(m_params.bindIpAddress.c_str());
        if (a != INADDR_NONE)
            addr.sin_addr.s_addr = a;
    }
    if (bind(s, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) != 0)
    {
        closesocket(s);
        m_errorCondition = cErrorBindFailed;
        return;
    }
    m_socket = (uintptr_t)s;
}

void UdpManager::CloseSocket()
{
    if (m_socket != ~(uintptr_t)0)
    {
        closesocket((SOCKET)m_socket);
        m_socket = ~(uintptr_t)0;
    }
}

uint16_t UdpManager::GetLocalPort() const
{
    if (!IsValid())
        return 0;
    sockaddr_in local = {};
    int len = sizeof(local);
    getsockname((SOCKET)m_socket, reinterpret_cast<sockaddr *>(&local), &len);
    return ntohs(local.sin_port);
}

int UdpManager::ActiveConnectionCount() const
{
    int n = 0;
    for (const auto &c : m_connections)
        if (c->IsAttached())
            ++n;
    return n;
}

UdpConnection *UdpManager::EstablishConnection(const char *address, uint16_t port, int timeout)
{
    if (!IsValid())
        return nullptr;
    unsigned long ip = inet_addr(address);
    if (ip == INADDR_NONE)
    {
        hostent *h = gethostbyname(address);
        if (!h || !h->h_addr_list || !h->h_addr_list[0])
            return nullptr;
        std::memcpy(&ip, h->h_addr_list[0], sizeof(ip));
    }
    // connect code = rand << 16 | rand
    const uint32_t connectCode = ((UdpMisc::Random() & 0x7FFFu) << 16) | (UdpMisc::Random() & 0x7FFFu);
    m_connections.emplace_back(new UdpConnection(this, ntohl(ip), port, connectCode, timeout));
    UdpConnection *c = m_connections.back().get();
    c->GiveTime(); // sends the first Connect packet immediately
    return c;
}

UdpConnection *UdpManager::AddressGetConnection(uint32_t ip, uint16_t port) const
{
    for (const auto &c : m_connections)
        if (c->IsAttached() && c->GetIp() == ip && c->GetPort() == port)
            return c.get();
    return nullptr;
}

UdpConnection *UdpManager::ConnectCodeGetConnection(uint32_t connectCode) const
{
    for (const auto &c : m_connections)
        if (c->IsAttached() && c->GetConnectCode() == connectCode)
            return c.get();
    return nullptr;
}

void UdpManager::RemoveConnection(UdpConnection *con)
{
    // the connection leaves the lookup tables and the priority queue; the object stays until reaped
    (void)con;
}

// ------------------------------------------------------------------------------------------------------- socket I/O
// outgoing loss simulation + sendto
void UdpManager::ActualSendHelper(const uint8_t *data, int dataLen, uint32_t ip, uint16_t port)
{
    if (!IsValid() || m_params.sendDisabled)
        return;
    sockaddr_in to = {};
    to.sin_family = AF_INET;
    to.sin_port = htons(port);
    to.sin_addr.s_addr = htonl(ip);
    sendto((SOCKET)m_socket, reinterpret_cast<const char *>(data), dataLen, 0, reinterpret_cast<sockaddr *>(&to), sizeof(to));
}

void UdpManager::ActualSend(UdpConnection *from, const uint8_t *data, int dataLen, uint32_t ip, uint16_t port)
{
    if (onRawSend)
        onRawSend(data, dataLen, ip, port);
    if (simulateLoss(m_params.simulateOutgoingLossPercent))
    {
        if (from) from->Stats().simulatedLossOut++;
        return;
    }
    ActualSendHelper(data, dataLen, ip, port);
}

void UdpManager::SendPortAlive(uint32_t ip, uint16_t port)
{
    if (!IsValid())
        return;
    const uint8_t pkt[2] = {0, cUdpPacketPortAlive};
    int ttl = 5;
    setsockopt((SOCKET)m_socket, IPPROTO_IP, IP_TTL, reinterpret_cast<const char *>(&ttl), sizeof(ttl));
    ActualSendHelper(pkt, 2, ip, port);
    ttl = m_defaultTtl;
    setsockopt((SOCKET)m_socket, IPPROTO_IP, IP_TTL, reinterpret_cast<const char *>(&ttl), sizeof(ttl));
}

int UdpManager::ActualReceive(uint8_t *buffer, int bufferLen, uint32_t *ip, uint16_t *port)
{
    sockaddr_in from = {};
    int fromLen = sizeof(from);
    const int n = recvfrom((SOCKET)m_socket, reinterpret_cast<char *>(buffer), bufferLen, 0, reinterpret_cast<sockaddr *>(&from), &fromLen);
    if (n < 0)
    {
        if (WSAGetLastError() != WSAECONNRESET)
            return -1; // WSAEWOULDBLOCK (socket empty), WSAEMSGSIZE (oversize datagram dropped) ...
        // ICMP port unreachable for something we sent: tell the matching connection, report a zero-length packet
        *ip = ntohl(from.sin_addr.s_addr);
        *port = ntohs(from.sin_port);
        UdpConnection *c = AddressGetConnection(*ip, *port);
        if (c)
            c->PortUnreachable();
        return 0;
    }
    *ip = ntohl(from.sin_addr.s_addr);
    *port = ntohs(from.sin_port);
    if (simulateLoss(m_params.simulateIncomingLossPercent))
    {
        UdpConnection *c = AddressGetConnection(*ip, *port);
        if (c) c->Stats().simulatedLossIn++;
        return -1; // the original returns "no packet", which ends this polling pass
    }
    return n;
}

int UdpManager::GiveTime(int maxPollingTime, bool giveConnectionsTime)
{
    int processed = 0;
    if (maxPollingTime != 0 && IsValid())
    {
        const int64_t start = UdpMisc::Clock();
        do
        {
            uint32_t ip = 0;
            uint16_t port = 0;
            const int len = ActualReceive(m_receiveBuffer.data(), (int)m_receiveBuffer.size() - 64, &ip, &port);
            if (len < 0)
            {
                m_lastEmptySocketBufferStamp = UdpMisc::Clock();
                break;
            }
            m_processingInducedLag = UdpMisc::ClockElapsed(m_lastEmptySocketBufferStamp, UdpMisc::Clock());
            ++processed;
            if (len > 0)
                ProcessRawPacket(ip, port, m_receiveBuffer.data(), len);
        } while (UdpMisc::ClockElapsed(start, UdpMisc::Clock()) < maxPollingTime);
    }

    if (giveConnectionsTime)
    {
        const int64_t now = UdpMisc::Clock();
        m_priorityQueueProcessingStamp = now + 1;
        for (;;)
        {
            UdpConnection *best = nullptr;
            for (size_t i = 0; i < m_connections.size(); ++i)
            {
                UdpConnection *c = m_connections[i].get();
                if (c->IsAttached() && c->NextGiveTime() <= now && (!best || c->NextGiveTime() < best->NextGiveTime()))
                    best = c;
            }
            if (!best)
                break;
            best->ResetNextGiveTime(m_priorityQueueProcessingStamp); // popped from the queue; GiveTime re-inserts it
            best->GiveTime();
        }
    }
    return processed;
}

void UdpManager::ProcessRawPacket(uint32_t ip, uint16_t port, const uint8_t *data, int dataLen)
{
    if (dataLen >= 2 && data[0] == 0 && data[1] == cUdpPacketPortAlive)
        return;

    UdpConnection *c = AddressGetConnection(ip, port);
    if (c)
    {
        c->ProcessRawPacket(data, dataLen);
        return;
    }

    if (dataLen == cUdpPacketConnectSize && data[0] == 0 && data[1] == cUdpPacketConnect)
    {
        // a Connect from an unknown address: accepted only in the (test-only) server role
        if (m_params.allowIncomingConnections && onConnectRequest && ActiveConnectionCount() < m_params.maxConnections &&
            UdpMisc::GetValue32(data + 2) == cUdpProtocolVersion)
        {
            m_connections.emplace_back(new UdpConnection(this, ip, port, data, dataLen));
            UdpConnection *nc = m_connections.back().get();
            onConnectRequest(nc);
        }
        return;
    }

    if (m_params.allowPortRemapping && dataLen >= 10 && data[0] == 0 && data[1] == cUdpPacketRequestRemap)
    {
        // 00 1E | connect code | encrypt code: the peer's address changed (NAT rebinding)
        UdpConnection *rc = ConnectCodeGetConnection(UdpMisc::GetValue32(data + 2));
        if (rc && (m_params.allowAddressRemapping || rc->GetIp() == ip) && rc->GetConfig().encryptCode == UdpMisc::GetValue32(data + 6))
        {
            rc->m_ip = ip;
            rc->m_port = port;
            return;
        }
    }

    if (!m_params.replyUnreachableConnection)
        return;
    if (dataLen >= 2 && data[0] == 0 && (data[1] == cUdpPacketUnreachableConnection || data[1] == cUdpPacketTerminate))
        return;
    const uint8_t reply[2] = {0, cUdpPacketUnreachableConnection};
    ActualSend(nullptr, reply, 2, ip, port);
}

void UdpManager::DestroyDisconnected()
{
    m_connections.erase(std::remove_if(m_connections.begin(), m_connections.end(),
                                       [](const std::unique_ptr<UdpConnection> &c) { return c->GetStatus() == UdpConnection::cStatusDisconnected; }),
                        m_connections.end());
}
