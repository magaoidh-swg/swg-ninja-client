// udp_ping_test.cpp -- the post-login ping session (SwgPing::PingClient) against an in-process UDP responder on 127.0.0.1.
//
// This test drives the real
// socket path of CuiLoginManager: token echo, window handling, broken (short) responses
// oversized responses (the 4 byte receive fails like in the original), stale and "time folded" tokens, ICMP port-unreachable
// handling, cluster status bookkeeping and the send period.
#include "PingClient.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#pragma comment(lib, "ws2_32.lib")

static int g_failures = 0;
#define CHECK(cond)                                                                                  \
    do                                                                                               \
    {                                                                                                \
        if (!(cond))                                                                                 \
        {                                                                                            \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                             \
            ++g_failures;                                                                            \
        }                                                                                            \
    } while (0)

namespace
{
    // fake time so the test is deterministic
    uint32_t g_now = 100000;
    uint32_t fakeClock() { return g_now; }

    // a tiny non-blocking UDP responder on 127.0.0.1
    class Responder
    {
    public:
        enum Mode { Echo, Truncate3, Oversize8, Silent, WrongToken, Future };
        Mode mode = Echo;
        int received = 0;
        std::vector<uint32_t> tokens;

        Responder()
        {
            m_socket = socket(AF_INET, SOCK_DGRAM, 0);
            sockaddr_in a = {};
            a.sin_family = AF_INET;
            a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            bind(m_socket, reinterpret_cast<sockaddr *>(&a), sizeof(a));
            int len = sizeof(a);
            getsockname(m_socket, reinterpret_cast<sockaddr *>(&a), &len);
            m_port = ntohs(a.sin_port);
            u_long nb = 1;
            ioctlsocket(m_socket, FIONBIO, &nb);
        }
        ~Responder() { closesocket(m_socket); }
        uint16_t port() const { return m_port; }
        void pump()
        {
            for (;;)
            {
                uint8_t buf[64];
                sockaddr_in from = {};
                int fl = sizeof(from);
                int n = recvfrom(m_socket, reinterpret_cast<char *>(buf), sizeof(buf), 0, reinterpret_cast<sockaddr *>(&from), &fl);
                if (n < 0)
                    return;
                ++received;
                uint32_t token = 0;
                if (n >= 4) std::memcpy(&token, buf, 4);
                tokens.push_back(token);
                uint8_t out[16] = {};
                int outLen = 0;
                switch (mode)
                {
                case Echo: std::memcpy(out, buf, 4); outLen = 4; break;
                case Truncate3: std::memcpy(out, buf, 3); outLen = 3; break;
                case Oversize8: std::memcpy(out, buf, 4); outLen = 8; break;
                case WrongToken: token ^= 0x5A5A5A5Au; std::memcpy(out, &token, 4); outLen = 4; break;
                case Future: token += 100000; std::memcpy(out, &token, 4); outLen = 4; break;
                case Silent: outLen = 0; break;
                }
                if (outLen)
                    sendto(m_socket, reinterpret_cast<const char *>(out), outLen, 0, reinterpret_cast<sockaddr *>(&from), fl);
            }
        }

    private:
        SOCKET m_socket;
        uint16_t m_port;
    };

    struct Rig
    {
        std::vector<std::string> warnings;
        SwgPing::PingClient client;
        Responder responder;
        Rig(int periodMs = 1000, int window = 20)
            : client(makeConfig(periodMs, window), &fakeClock, [this](const std::string &w) { warnings.push_back(w); })
        {
        }
        static SwgPing::PingConfig makeConfig(int periodMs, int window)
        {
            SwgPing::PingConfig c;
            c.periodMs = periodMs;
            c.window = window;
            return c;
        }
        void setup(uint32_t clusterId = 7)
        {
            CHECK(client.open());
            std::vector<SwgPing::ClusterListEntry> list(1);
            list[0].clusterId = clusterId;
            list[0].name = "Test Galaxy";
            client.setClusterList(list);
            std::vector<SwgPing::ClusterStatusEntry> status(1);
            status[0].clusterId = clusterId;
            status[0].connectionServerAddress = "127.0.0.1";
            status[0].connectionServerPort = 44463;
            status[0].pingPort = responder.port();
            status[0].status = 2;
            client.setClusterStatus(status);
        }
        // one network round: the client sends (period elapsed), the responder answers, the client receives
        void round(uint32_t advance)
        {
            g_now += advance;
            client.update();
            Sleep(5);
            responder.pump();
            Sleep(5);
            g_now += 7;          // the answer is read 7 ms (fake time) after the send
            client.update();
        }
    };
}

static void testNormalSession()
{
    Rig r;
    r.setup();
    SwgPing::ClusterRecord *c = r.client.findCluster(7);
    CHECK(c != nullptr);
    CHECK(c->online && c->pingPort == r.responder.port());
    for (int i = 0; i < 5; ++i)
        r.round(1001);
    CHECK(r.responder.received == 5);
    CHECK(c->ping.sampleCount() == 5);
    CHECK(c->ping.responseRatio() == 1.0f);
    CHECK(c->ping.averageMs() == 7);
    for (auto it = c->ping.samples().begin(); it != c->ping.samples().end(); ++it)
        CHECK(it->second == it->first + 7);
    // the token on the wire is the send time
    CHECK(r.responder.tokens.size() == 5);
    CHECK(r.responder.tokens[0] == c->ping.samples().begin()->first);
    CHECK(r.warnings.empty());
}

static void testWindow()
{
    Rig r(1000, 3);
    r.setup();
    SwgPing::ClusterRecord *c = r.client.findCluster(7);
    for (int i = 0; i < 8; ++i)
        r.round(1001);
    CHECK(c->ping.sampleCount() == 3);              // oldest samples dropped
    CHECK(c->ping.window() == 3);
    CHECK(c->ping.samples().rbegin()->first == g_now - 7);   // the newest ping was sent 7 ms (fake) before the answer was read
}

static void testPeriod()
{
    Rig r(1000, 20);
    r.setup();
    g_now = 500000;
    r.client.update();                              // first tick: lastPingStamp(0) + period < now -> send
    Sleep(5);
    r.responder.pump();
    CHECK(r.responder.received == 1);
    g_now += 500;
    r.client.update();                              // within the period: no send
    Sleep(5);
    r.responder.pump();
    CHECK(r.responder.received == 1);
    g_now += 501;                                   // period + last < now -> send
    r.client.update();
    Sleep(5);
    r.responder.pump();
    CHECK(r.responder.received == 2);
    g_now += 1000;                                  // exactly period: strict less-than -> no send
    r.client.update();
    Sleep(5);
    r.responder.pump();
    CHECK(r.responder.received == 2);
}

static void testBrokenAndOversized()
{
    {
        Rig r;
        r.setup();
        r.responder.mode = Responder::Truncate3;
        r.round(1001);
        bool found = false;
        for (const std::string &w : r.warnings)
            if (w.find("Received broken ping response of size [3] from [127.0.0.1:") == 0)
                found = true;
        CHECK(found);                                // short answers are still treated as a response from that cluster
        CHECK(r.client.findCluster(7)->online);
    }
    {
        Rig r;
        r.setup();
        r.responder.mode = Responder::Oversize8;
        r.round(1001);
        // the original receives into 4 bytes: the longer datagram makes recvfrom fail (-1) which marks the cluster offline
        CHECK(!r.client.findCluster(7)->online);
        CHECK(r.warnings.empty());
    }
}

static void testStaleAndFold()
{
    {
        Rig r;
        r.setup();
        r.responder.mode = Responder::WrongToken;
        r.round(1001);
        bool found = false;
        for (const std::string &w : r.warnings)
            if (w.find("Got a stale ping") == 0)
                found = true;
        CHECK(found);
        CHECK(r.client.findCluster(7)->ping.responseRatio() == 0.0f || r.client.findCluster(7)->ping.sampleCount() == 1);
    }
    {
        // a token that exists in the map but lies in the future ("time fold"): injected through ClusterPing directly
        SwgPing::ClusterPing p(5);
        std::vector<std::string> w;
        SwgPing::WarningFn warn = [&w](const std::string &s) { w.push_back(s); };
        uint32_t t = p.send(1000);
        p.receive(t, 900, warn);
        CHECK(w.size() == 1 && w[0] == "Time fold.");
        p.receive(t, 1042, warn);
        CHECK(p.averageMs() == 42);
        p.receive(999, 1050, warn);
        CHECK(w.size() == 2 && w[1].find("Got a stale ping 999") == 0);
    }
}

static void testIcmp()
{
    // answers from a closed port: ICMP port unreachable -> WSAECONNRESET on the next receive -> the cluster is marked offline
    Rig r;
    uint16_t closedPort = 0;
    {
        Responder tmp;
        closedPort = tmp.port();
    } // closed again
    CHECK(r.client.open());
    std::vector<SwgPing::ClusterListEntry> list(1);
    list[0].clusterId = 3;
    r.client.setClusterList(list);
    std::vector<SwgPing::ClusterStatusEntry> status(1);
    status[0].clusterId = 3;
    status[0].connectionServerAddress = "127.0.0.1";
    status[0].pingPort = closedPort;
    status[0].status = 2;
    r.client.setClusterStatus(status);
    g_now += 5000;
    r.client.update();   // sends the ping
    bool offline = false;
    for (int i = 0; i < 40 && !offline; ++i)
    {
        Sleep(10);
        r.client.update();
        offline = !r.client.findCluster(3)->online;
    }
    std::printf("  ICMP port unreachable -> cluster offline: %s\n", offline ? "yes" : "no");
    CHECK(offline);
}

static void testStatusBookkeeping()
{
    Rig r;
    CHECK(r.client.open());
    std::vector<SwgPing::ClusterListEntry> list(3);
    for (uint32_t i = 0; i < 3; ++i) { list[i].clusterId = 10 + i; list[i].name = "g"; }
    r.client.setClusterList(list);
    std::vector<SwgPing::ClusterStatusEntry> st(3);
    st[0].clusterId = 10; st[0].connectionServerAddress = "127.0.0.1"; st[0].pingPort = 4000; st[0].status = 2;
    st[1].clusterId = 11; st[1].connectionServerAddress = "127.0.0.2"; st[1].pingPort = 4001; st[1].status = 1;
    st[2].clusterId = 99; st[2].connectionServerAddress = "127.0.0.3"; st[2].pingPort = 4002; st[2].status = 2;  // unknown cluster
    r.client.setClusterStatus(st);
    CHECK(r.client.findCluster(10)->online && !r.client.findCluster(10)->loading);
    CHECK(r.client.findCluster(11)->online && r.client.findCluster(11)->loading);
    CHECK(!r.client.findCluster(12)->online && r.client.findCluster(12)->pingPort == 0);
    bool unknown = false;
    for (const std::string &w : r.warnings)
        if (w.find("Received cluster status for unknown cluster") == 0) unknown = true;
    CHECK(unknown);
    // the next status message resets clusters it does not mention
    st.resize(1);
    r.client.setClusterStatus(st);
    CHECK(r.client.findCluster(10)->online);
    CHECK(!r.client.findCluster(11)->online && r.client.findCluster(11)->address.empty());
    // disabled pinging sends nothing
    r.client.setPingingEnabled(false);
    g_now += 5000;
    r.client.update();
    CHECK(r.client.findCluster(10)->ping.sampleCount() == 0);
    r.client.setPingingEnabled(true);
}

int main()
{
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    testNormalSession();
    testWindow();
    testPeriod();
    testBrokenAndOversized();
    testStaleAndFold();
    testStatusBookkeeping();
    testIcmp();
    if (g_failures)
    {
        std::printf("udp_ping_test: %d FAILED\n", g_failures);
        return 1;
    }
    std::printf("udp_ping_test: all checks passed\n");
    return 0;
}
