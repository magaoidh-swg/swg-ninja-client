// PingClient.h -- the client's "connection server ping" session: while the cluster selection screen is up, the client pings the
// ping port of every online galaxy with a 4 byte UDP token and shows the measured latency / response ratio.
//
//   Config  [ClientUserInterface] connectionServerPingPeriodMs (default 1000)
//                                      and connectionServerPingWindow (default 0x14 = 20)
//   session init  creates the message connection for LoginEnumCluster / LoginClusterStatus / EnumerateCharacterId /
//                                      ClientPermissionsMessage / ConnectionServerConnectionClosed, creates and binds the UdpSock,
//                                      pingPeriod = connectionServerPingPeriodMs, "ping stamp" = 0
//   session shutdown  deletes the socket and clears the cluster tables
//   UdpSock  socket(AF_INET, SOCK_DGRAM, 0); sets it non-blocking (FIONBIO); binds INADDR_ANY:0 and
//                                      remembers getsockname; canRead = select(read set, timeout 0) > 0; send = sendto of exactly the
//                                      given bytes (a short/failed send is only logged with OutputDebugString); receive = recvfrom into the
//                                      caller's buffer, fills the sender address even on failure and returns -1 after logging WSAGetLastError text
//   cluster list  LoginEnumCluster: both cluster tables are cleared and one ClusterRecord per listed cluster id is created
//   cluster status  LoginClusterStatus: every record is first marked offline; an entry with status != 0 sets online (+0x24 = true),
//                                      loading (status == 1), full-ish flag (status == 3), the connection address, connection port, ping port (u16 at
//                                      entry+0x12) and registers (ip, pingPort) -> clusterId; an unknown cluster id logs a Warning; records missing from the
//                                      message are reset (offline, empty address, ports 0)
//   per tick  (1) while the socket is readable: receive up to 4 bytes from a sender; len <= 0: only -1 matters (a failed receive,
//                                      e.g. WSAECONNRESET after an ICMP port-unreachable, WSAEMSGSIZE for a datagram longer than 4 bytes) and marks the
//                                      cluster registered for that sender address offline; len > 0: if len != 4 a Warning "Received broken ping response of
//                                      size [%d] from [%s:%d]." is logged, then regardless the sender's cluster is marked online and the (static, possibly
//                                      partially overwritten) 4 byte buffer is handed to ClusterPing::receive. (2) if pingPeriod + lastPingStamp < now: send
//                                      a ping to every online cluster with a non-zero ping port (only when the cluster's ClusterPing
//                                      is enabled) and lastPingStamp = now.
//   enable/disable  sets every ClusterPing's enabled flag (the UI turns pinging off while the screen is hidden)
//   ClusterPing  constructor (enabled = true, window), send (token = now), receive, recompute,
//                          getters (average ms / response ratio, recompute when dirty)
//   clock  QueryPerformanceCounter based milliseconds since start (truncated to 32 bits for the token)
//   simulated clusters  debug-only generator of fake clusters when is set -- NOT reconstructed
#ifndef SWG_NETWORK_PINGCLIENT_H
#define SWG_NETWORK_PINGCLIENT_H

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace SwgPing
{
    // [ClientUserInterface] connectionServerPingPeriodMs / connectionServerPingWindow
    struct PingConfig
    {
        int periodMs = 1000;
        int window = 20;
    };

    typedef std::function<uint32_t()> ClockFn;                    // milliseconds, 32 bit
    typedef std::function<void(const std::string &)> WarningFn;   // the engine's Warning()

    // milliseconds since the first call (QueryPerformanceCounter)
    uint32_t defaultClockMs();

    // The per-cluster latency tracker (object at ClusterRecord+0x4C). The sample map is keyed by the send time of the ping (the 4 byte
    // token on the wire) and holds the receive time (0 = no answer yet); at most `window` samples are kept (oldest dropped first).
    class ClusterPing
    {
    public:
        explicit ClusterPing(int window);
        uint32_t send(uint32_t now);                               // records a new outstanding ping, returns the token to transmit
        // ignores unknown tokens with a "stale" warning, a token from the future ("time fold") with a warning, otherwise
        // stores the receive time and marks the statistics dirty
        void receive(uint32_t token, uint32_t now, const WarningFn &warn);
        void recompute();
        uint32_t averageMs();                                      // recomputes when dirty
        float responseRatio();                                     // recomputes when dirty
        void setEnabled(bool enabled) { m_enabled = enabled; }
        bool enabled() const { return m_enabled; }
        bool dirty() const { return m_dirty; }
        int window() const { return m_window; }
        size_t sampleCount() const { return m_samples.size(); }
        const std::map<uint32_t, uint32_t> &samples() const { return m_samples; }

    private:
        int m_window;                                              // +0x00
        std::map<uint32_t, uint32_t> m_samples;                    // +0x04
        uint32_t m_averageMs = 0;                                  // +0x08
        float m_responseRatio = 0.0f;                              // +0x0C
        bool m_dirty = false;                                      // +0x10
        bool m_enabled = true;                                     // +0x11
    };

    // One entry of LoginEnumCluster
    struct ClusterListEntry
    {
        uint32_t clusterId = 0;
        std::string name;
    };

    // One entry of LoginClusterStatus: ClusterData fields the ping session reads
    struct ClusterStatusEntry
    {
        uint32_t clusterId = 0;
        std::string connectionServerAddress;   // dotted decimal or host name
        uint16_t connectionServerPort = 0;
        uint16_t pingPort = 0;
        uint32_t status = 0;                   // 0 down, 1 loading, 2 up, 3 locked/full (CuiLoginManager flags)
        uint8_t recommended = 0;               // entry+0x28 (byte)
    };

    struct ClusterRecord                          // the part of the original record the ping code touches
    {
        uint32_t clusterId = 0;                    // +0x10
        std::string name;
        bool online = false;                       // +0x24
        bool loading = false;                      // +0x25
        bool full = false;                         // +0x26
        uint8_t recommended = 0;                   // +0x27
        std::string address;                       // +0x14 (ip / host name)
        uint16_t connectionPort = 0;               // +0x34/+0x36
        uint16_t pingPort = 0;                     // +0x4A
        ClusterPing ping;                          // +0x4C
        explicit ClusterRecord(int window) : ping(window) {}
    };

    class PingClient
    {
    public:
        explicit PingClient(const PingConfig &config = PingConfig(), ClockFn clock = ClockFn(), WarningFn warn = WarningFn());
        ~PingClient();
        PingClient(const PingClient &) = delete;
        PingClient &operator=(const PingClient &) = delete;

        bool open();                    // creates the UDP socket; false when the socket cannot be created
        void close();
        bool isOpen() const { return m_socket != ~(uintptr_t)0; }
        uint16_t localPort() const;

        void setClusterList(const std::vector<ClusterListEntry> &clusters);
        void setClusterStatus(const std::vector<ClusterStatusEntry> &status);
        void setPingingEnabled(bool enabled);
        void update();                                                              // receive, then (period elapsed) send
        void sendPings();

        const ClusterRecord *findCluster(uint32_t clusterId) const;
        ClusterRecord *findCluster(uint32_t clusterId);
        const std::map<uint32_t, ClusterRecord> &clusters() const { return m_clusters; }
        const PingConfig &config() const { return m_config; }
        uint32_t lastPingStamp() const { return m_lastPingStamp; }

    private:
        struct Peer
        {
            uint32_t ip;
            uint16_t port;
            bool operator<(const Peer &o) const
            {
                return ip != o.ip ? ip < o.ip : port < o.port;
            }
        };
        bool resolve(const std::string &host, uint32_t *ipHostOrder) const;
        void sendPing(ClusterRecord &cluster);
        void warn(const std::string &text) const;

        PingConfig m_config;
        ClockFn m_clock;
        WarningFn m_warn;
        uintptr_t m_socket;
        std::map<uint32_t, ClusterRecord> m_clusters;
        std::map<Peer, uint32_t> m_addressToCluster;
        uint8_t m_receiveBuffer[4] = {0, 0, 0, 0};
        uint32_t m_lastPingStamp = 0;
        bool m_pingingEnabled = true;
    };
}

#endif
