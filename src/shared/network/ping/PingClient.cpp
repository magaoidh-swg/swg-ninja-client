// PingClient.cpp -- see PingClient.h.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>

#include "PingClient.h"

#include <cstdio>
#include <cstring>

#pragma comment(lib, "ws2_32.lib")

namespace SwgPing
{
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
    }

    // (QueryPerformanceCounter - base) / frequency * 1000, converted with __ftol (truncating)
    uint32_t defaultClockMs()
    {
        static LARGE_INTEGER base = {};
        static LARGE_INTEGER freq = {};
        if (freq.QuadPart == 0)
        {
            QueryPerformanceFrequency(&freq);
            QueryPerformanceCounter(&base);
        }
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        const double ms = (double)(now.QuadPart - base.QuadPart) / (double)freq.QuadPart * 1000.0;
        return (uint32_t)(int64_t)ms;
    }

    // ------------------------------------------------------------------------------------------------------- ClusterPing
    ClusterPing::ClusterPing(int window) : m_window(window)
    {
    }

    uint32_t ClusterPing::send(uint32_t now)
    {
        if (m_window == 0)
            return 0;
        if ((int)m_samples.size() == m_window)
            m_samples.erase(m_samples.begin()); // oldest sample (smallest send time) leaves the window
        // lower_bound + insert-if-absent, then the receive time is (re)set to 0 either way
        m_samples[now] = 0;
        m_dirty = true;
        return now;
    }

    void ClusterPing::receive(uint32_t token, uint32_t now, const WarningFn &warn)
    {
        std::map<uint32_t, uint32_t>::iterator it = m_samples.find(token);
        if (it == m_samples.end())
        {
            if (warn)
            {
                char text[96];
                std::snprintf(text, sizeof(text), "Got a stale ping %d response", (int)token); // token pushed as the argument
                warn(text);
            }
            return;
        }
        if (now < token)
        {
            if (warn)
                warn("Time fold."); // string
            return;
        }
        it->second = now;
        m_dirty = true;
    }

    void ClusterPing::recompute()
    {
        uint32_t responded = 0;
        bool lastResponded = false;
        // NOTE (faithful to the original): the sum of the round trip times is accumulated ON TOP of the previous average (the field
        // at +0x08 is not cleared before the loop), so the reported average carries the previous value forward
        for (std::map<uint32_t, uint32_t>::const_iterator it = m_samples.begin(); it != m_samples.end(); ++it)
        {
            lastResponded = it->second != 0;
            if (lastResponded)
            {
                ++responded;
                m_averageMs += it->second - it->first;
            }
        }
        if (responded != 0)
            m_averageMs /= responded;
        else
            m_averageMs = 0;
        const int size = (int)m_samples.size();
        if (size != 0)
        {
            if (!lastResponded)
                ++responded; // the newest (still outstanding) ping is not counted as lost
            m_dirty = false;
            // fild (int)((responded * 1000) / size); fmul dword 0.001f; fstp dword -- x87 at 53 bit precision
            m_responseRatio = (float)((double)((int)(responded * 1000u) / size) * (double)0.001f);
            return;
        }
        m_responseRatio = 0.0f;
        m_dirty = false;
    }

    uint32_t ClusterPing::averageMs()
    {
        if (m_dirty)
            recompute();
        return m_averageMs;
    }

    float ClusterPing::responseRatio()
    {
        if (m_dirty)
            recompute();
        return m_responseRatio;
    }

    // ------------------------------------------------------------------------------------------------------- PingClient
    PingClient::PingClient(const PingConfig &config, ClockFn clock, WarningFn warn)
        : m_config(config), m_clock(clock ? clock : ClockFn(&defaultClockMs)), m_warn(warn), m_socket(~(uintptr_t)0)
    {
    }

    PingClient::~PingClient()
    {
        close();
    }

    void PingClient::warn(const std::string &text) const
    {
        if (m_warn)
            m_warn(text);
    }

    bool PingClient::open()
    {
        if (isOpen())
            return true;
        if (!winsock().ok)
            return false;
        SOCKET s = socket(AF_INET, SOCK_DGRAM, 0);
        if (s == INVALID_SOCKET)
            return false;
        u_long nonBlocking = 1;
        ioctlsocket(s, FIONBIO, &nonBlocking);
        sockaddr_in any = {};
        any.sin_family = AF_INET;                                   // bind INADDR_ANY:0
        if (bind(s, reinterpret_cast<sockaddr *>(&any), sizeof(any)) != 0)
        {
            closesocket(s);
            return false;
        }
        m_socket = (uintptr_t)s;
        m_lastPingStamp = 0;
        return true;
    }

    void PingClient::close()
    {
        if (isOpen())
        {
            closesocket((SOCKET)m_socket);
            m_socket = ~(uintptr_t)0;
        }
        m_clusters.clear();
        m_addressToCluster.clear();
    }

    uint16_t PingClient::localPort() const
    {
        if (!isOpen())
            return 0;
        sockaddr_in local = {};
        int len = sizeof(local);
        getsockname((SOCKET)m_socket, reinterpret_cast<sockaddr *>(&local), &len);
        return ntohs(local.sin_port);
    }

    bool PingClient::resolve(const std::string &host, uint32_t *ipHostOrder) const
    {
        unsigned long ip = inet_addr(host.c_str());
        if (ip == INADDR_NONE)
        {
            hostent *h = gethostbyname(host.c_str());
            if (!h || !h->h_addr_list || !h->h_addr_list[0])
                return false;
            std::memcpy(&ip, h->h_addr_list[0], sizeof(ip));
        }
        *ipHostOrder = ntohl(ip);
        return true;
    }

    const ClusterRecord *PingClient::findCluster(uint32_t clusterId) const
    {
        std::map<uint32_t, ClusterRecord>::const_iterator it = m_clusters.find(clusterId);
        return it == m_clusters.end() ? nullptr : &it->second;
    }

    ClusterRecord *PingClient::findCluster(uint32_t clusterId)
    {
        std::map<uint32_t, ClusterRecord>::iterator it = m_clusters.find(clusterId);
        return it == m_clusters.end() ? nullptr : &it->second;
    }

    void PingClient::setClusterList(const std::vector<ClusterListEntry> &clusters)
    {
        m_clusters.clear();
        m_addressToCluster.clear();
        for (size_t i = 0; i < clusters.size(); ++i)
        {
            std::map<uint32_t, ClusterRecord>::iterator it = m_clusters.find(clusters[i].clusterId);
            if (it == m_clusters.end())
            {
                ClusterRecord record(m_config.window);
                record.clusterId = clusters[i].clusterId;
                it = m_clusters.insert(std::make_pair(clusters[i].clusterId, record)).first;
            }
            it->second.name = clusters[i].name;
        }
        m_pingingEnabled = true;
    }

    void PingClient::setClusterStatus(const std::vector<ClusterStatusEntry> &status)
    {
        if (status.empty())
            return;
        for (std::map<uint32_t, ClusterRecord>::iterator it = m_clusters.begin(); it != m_clusters.end(); ++it)
            it->second.online = false;
        m_addressToCluster.clear();

        for (size_t i = 0; i < status.size(); ++i)
        {
            const ClusterStatusEntry &e = status[i];
            if (e.status == 0)
                continue;
            ClusterRecord *r = findCluster(e.clusterId);
            if (!r)
            {
                char text[160];
                std::snprintf(text, sizeof(text), "Received cluster status for unknown cluster id=%u address=%s port=%u", e.clusterId,
                              e.connectionServerAddress.c_str(), (unsigned)e.connectionServerPort);
                warn(text);
                continue;
            }
            r->online = e.status != 0;
            r->loading = e.status == 1;
            r->full = e.status == 3;
            r->recommended = e.recommended;
            r->address = e.connectionServerAddress;
            r->connectionPort = e.connectionServerPort;
            r->pingPort = e.pingPort;
            uint32_t ip = 0;
            if (resolve(r->address, &ip))
            {
                Peer peer;
                peer.ip = ip;
                peer.port = r->pingPort;
                m_addressToCluster[peer] = e.clusterId;
            }
        }

        // clusters the message did not mention are reset
        for (std::map<uint32_t, ClusterRecord>::iterator it = m_clusters.begin(); it != m_clusters.end(); ++it)
        {
            bool listed = false;
            for (size_t i = 0; i < status.size(); ++i)
                if (status[i].clusterId == it->first)
                {
                    listed = true;
                    break;
                }
            if (listed)
                continue;
            ClusterRecord &r = it->second;
            r.online = r.loading = r.full = false;
            r.recommended = 0;
            r.address.clear();
            r.connectionPort = 0;
            r.pingPort = 0;
        }
    }

    void PingClient::setPingingEnabled(bool enabled)
    {
        m_pingingEnabled = enabled;
        for (std::map<uint32_t, ClusterRecord>::iterator it = m_clusters.begin(); it != m_clusters.end(); ++it)
            it->second.ping.setEnabled(enabled);
    }

    void PingClient::sendPing(ClusterRecord &cluster)
    {
        if (!cluster.ping.enabled() || !isOpen())
            return;
        uint32_t ip = 0;
        if (!resolve(cluster.address, &ip))
            return;
        const uint32_t token = cluster.ping.send(m_clock());
        sockaddr_in to = {};
        to.sin_family = AF_INET;
        to.sin_port = htons(cluster.pingPort);
        to.sin_addr.s_addr = htonl(ip);
        sendto((SOCKET)m_socket, reinterpret_cast<const char *>(&token), 4, 0, reinterpret_cast<sockaddr *>(&to), sizeof(to));
    }

    void PingClient::sendPings()
    {
        for (std::map<uint32_t, ClusterRecord>::iterator it = m_clusters.begin(); it != m_clusters.end(); ++it)
            if (it->second.online && it->second.pingPort != 0)
                sendPing(it->second);
    }

    void PingClient::update()
    {
        if (!isOpen())
            return;
        for (;;)
        {
            // select with a zero timeout
            fd_set readSet;
            FD_ZERO(&readSet);
            FD_SET((SOCKET)m_socket, &readSet);
            timeval zero = {0, 0};
            if (select(1, &readSet, nullptr, nullptr, &zero) <= 0)
                break;

            sockaddr_in from = {};
            int fromLen = sizeof(from);
            const int n = recvfrom((SOCKET)m_socket, reinterpret_cast<char *>(m_receiveBuffer), 4, 0, reinterpret_cast<sockaddr *>(&from), &fromLen);
            Peer peer;
            peer.ip = ntohl(from.sin_addr.s_addr);
            peer.port = ntohs(from.sin_port);
            std::map<Peer, uint32_t>::const_iterator addr = m_addressToCluster.find(peer);

            if (n < 1)
            {
                if (n == -1 && addr != m_addressToCluster.end())
                {
                    ClusterRecord *r = findCluster(addr->second);
                    if (r && r->online)
                        r->online = false;
                }
            }
            else
            {
                if (n != 4)
                {
                    char text[160];
                    char ipText[32];
                    std::snprintf(ipText, sizeof(ipText), "%u.%u.%u.%u", (peer.ip >> 24) & 0xFF, (peer.ip >> 16) & 0xFF, (peer.ip >> 8) & 0xFF, peer.ip & 0xFF);
                    std::snprintf(text, sizeof(text), "Received broken ping response of size [%d] from [%s:%d].", n, ipText, (int)peer.port);
                    warn(text);
                }
                if (addr != m_addressToCluster.end())
                {
                    ClusterRecord *r = findCluster(addr->second);
                    if (r)
                    {
                        r->online = true;
                        uint32_t token;
                        std::memcpy(&token, m_receiveBuffer, 4);
                        r->ping.receive(token, m_clock(), m_warn);
                    }
                }
            }
        }

        const uint32_t now = m_clock();
        if ((uint32_t)m_config.periodMs + m_lastPingStamp < now)
        {
            sendPings();
            m_lastPingStamp = now;
        }
    }
}
