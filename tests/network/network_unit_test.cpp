// network_unit_test.cpp -- unit + in-process loopback tests for src/shared/network.
//   (a) CRC / variable-length / XOR / compression / codec round trips and known answers
//   (d) GameNetworkMessage type CRCs vs Core3 constants (core3_opcodes.inc, generated from Core3 sources)
//   plus Archive encodings and a C++<->C++ UdpManager session on 127.0.0.1 with and without simulated loss.
// Known-answer values marked "engine3 port" were computed with an independent port of engine3 BaseProtocol,
// the rest are derived from the rules documented in the headers.
#include "Archive.h"
#include "AutoByteStream.h"
#include "GameNetworkConnection.h"
#include "GameNetworkMessage.h"
#include "LoginMessages.h"
#include "UdpCodec.h"
#include "UdpConnection.h"
#include "UdpManager.h"
#include "UdpMisc.h"
#include "ZlibCompressor.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

namespace
{
    int g_failures = 0;
    int g_checks = 0;
#define CHECK(cond)                                                                    \
    do                                                                                 \
    {                                                                                  \
        ++g_checks;                                                                    \
        if (!(cond))                                                                   \
        {                                                                              \
            ++g_failures;                                                              \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                \
        }                                                                              \
    } while (0)

    std::vector<uint8_t> hex(const char *h)
    {
        std::vector<uint8_t> v;
        for (size_t i = 0; h[i] && h[i + 1]; i += 2)
        {
            unsigned b = 0;
            std::sscanf(h + i, "%2x", &b);
            v.push_back((uint8_t)b);
        }
        return v;
    }

    // plain bitwise reflected CRC-32 (zlib crc32) -- independent of UdpMisc's table
    uint32_t bitwiseCrc32(const std::vector<uint8_t> &d)
    {
        uint32_t c = 0xFFFFFFFFu;
        for (uint8_t b : d)
        {
            c ^= b;
            for (int k = 0; k < 8; ++k)
                c = (c & 1) ? (c >> 1) ^ 0xEDB88320u : (c >> 1);
        }
        return ~c;
    }

    struct Rng
    {
        uint32_t s;
        explicit Rng(uint32_t seed) : s(seed) {}
        uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    };

    void testCrc()
    {
        const uint8_t msg[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
        CHECK(UdpMisc::Crc32(msg, 9, 0) == 0x22896B0Au);          // engine3 port
        CHECK(UdpMisc::Crc32(msg, 9, 0x12345678u) == 0xAAD05244u); // engine3 port
        CHECK(UdpMisc::Crc32(nullptr, 0, 0xDEADBEEFu) == 0x1A5A601Fu); // engine3 port
        // property: seeded CRC == zlib crc32 over (seed as 4 little-endian bytes || data)
        Rng r(7);
        for (int t = 0; t < 50; ++t)
        {
            uint32_t seed = r.next();
            std::vector<uint8_t> d(r.next() % 600);
            for (auto &b : d) b = (uint8_t)r.next();
            std::vector<uint8_t> cat = {(uint8_t)seed, (uint8_t)(seed >> 8), (uint8_t)(seed >> 16), (uint8_t)(seed >> 24)};
            cat.insert(cat.end(), d.begin(), d.end());
            CHECK(UdpMisc::Crc32(d.data(), d.size(), seed) == bitwiseCrc32(cat));
        }
    }

    void testVariableValue()
    {
        struct V { uint32_t v; const char *enc; } vs[] = {
            {0, "00"}, {0xFD, "FD"}, {0xFE, "FF00FE"}, {0xFF, "FF00FF"}, {0x100, "FF0100"}, {0xFFFE, "FFFFFE"},
            {0xFFFF, "FFFFFF0000FFFF"}, {0x10000, "FFFFFF00010000"}, {0xFFFFFFFFu, "FFFFFFFFFFFFFF"}};
        for (const V &x : vs)
        {
            uint8_t buf[8];
            size_t n = UdpMisc::PutVariableValue(buf, x.v);
            std::vector<uint8_t> want = hex(x.enc);
            CHECK(n == want.size() && std::memcmp(buf, want.data(), n) == 0);
            uint32_t back = 0;
            CHECK(UdpMisc::GetVariableValueChecked(buf, n, &back) == n && back == x.v);
        }
        uint8_t trunc[2] = {0xFF, 0x01};
        uint32_t v = 0;
        CHECK(UdpMisc::GetVariableValueChecked(trunc, 2, &v) == 0);
    }

    void testXorAndCodec()
    {
        Rng r(99);
        for (int len = 0; len < 40; ++len)
        {
            std::vector<uint8_t> p(len), c(len), d(len);
            for (auto &b : p) b = (uint8_t)r.next();
            uint32_t key = r.next();
            UdpCodec::xorEncrypt(key, c.data(), p.data(), len);
            UdpCodec::xorDecrypt(key, d.data(), c.data(), len);
            CHECK(d == p);
            if (len >= 4)
            {
                uint32_t first;
                std::memcpy(&first, c.data(), 4);
                uint32_t plain;
                std::memcpy(&plain, p.data(), 4);
                CHECK(first == (plain ^ key));
            }
        }
        // engine3-port known answer: reliable packet, seed 0x0BADF00D, crc 2, compression flag + xor
        UdpConnectionConfig cfg;
        cfg.encryptCode = 0x0BADF00Du;
        cfg.crcBytes = 2;
        cfg.encryptMethod[0] = cEncryptMethodUserSupplied;
        cfg.encryptMethod[1] = cEncryptMethodXor;
        cfg.maxRawPacketSize = 496;
        std::vector<uint8_t> cooked = hex("0009000102000000AABBCCDD11"), wire, back;
        CHECK(UdpCodec::encode(cfg, cooked.data(), (int)cooked.size(), wire));
        CHECK(wire == hex("00090DF1AF0B0DF105B0C12C14B0E41D")); // engine3 port (incompressible -> flag 0)
        CHECK(UdpCodec::decode(cfg, wire.data(), (int)wire.size(), back) == UdpCodec::cDecodeOk && back == cooked);
        wire[5] ^= 1;
        CHECK(UdpCodec::decode(cfg, wire.data(), (int)wire.size(), back) == UdpCodec::cDecodeCrcMismatch);
        // unencrypted control packets pass through
        std::vector<uint8_t> connect = hex("0001000000020102030400000" "1F0");
        CHECK(UdpCodec::decode(cfg, connect.data(), (int)connect.size(), back) == UdpCodec::cDecodeOk && back == connect);
        // compressible payload: compression flag 1 and round trip; non-zero first byte uses a 1-byte header
        std::vector<uint8_t> big(400);
        for (size_t i = 0; i < big.size(); ++i) big[i] = (uint8_t)("swg galaxies "[i % 13]);
        big[0] = 0x05;
        CHECK(UdpCodec::encode(cfg, big.data(), (int)big.size(), wire));
        CHECK(wire.size() < big.size());
        CHECK(UdpCodec::decode(cfg, wire.data(), (int)wire.size(), back) == UdpCodec::cDecodeOk && back == big);
        // raw zlib round trip incl. empty and incompressible
        for (int n : {0, 1, 7, 64, 495, 3000})
        {
            std::vector<uint8_t> src(n), z(n + 64), out(n + 1);
            for (int i = 0; i < n; ++i) src[i] = (uint8_t)(i % 7 == 0 ? r.next() : i);
            int zl = ZlibCompressor::compress(src.data(), n, z.data(), (int)z.size());
            CHECK(zl > 0);
            int ol = ZlibCompressor::expand(z.data(), zl, out.data(), n + 1);
            CHECK(ol == n && std::equal(src.begin(), src.end(), out.begin()));
        }
        // compression pass falls back to flag 0 when it does not help
        std::vector<uint8_t> rnd(50), tmp(51), tmp2(51);
        for (auto &b : rnd) b = (uint8_t)r.next();
        int el = UdpCodec::compressEncrypt(tmp.data(), rnd.data(), 50);
        CHECK(el == 51 && tmp[50] == 0);
        CHECK(UdpCodec::compressDecrypt(tmp2.data(), tmp.data(), el, 496) == 50 && std::memcmp(tmp2.data(), rnd.data(), 50) == 0);
        tmp[50] = 7;
        CHECK(UdpCodec::compressDecrypt(tmp2.data(), tmp.data(), el, 496) == -1); // invalid compression bit
    }

    void testArchive()
    {
        Archive::ByteStream bs;
        Archive::put(bs, (uint16_t)0x1234);
        Archive::put(bs, (uint32_t)0xA1B2C3D4u);
        Archive::put(bs, (int64_t)-2);
        Archive::put(bs, 1.5f);
        Archive::put(bs, true);
        Archive::put(bs, std::string("abc"));
        std::string longStr(70000, 'x');
        Archive::put(bs, longStr);
        Archive::put(bs, std::u16string(u"Hié"));
        const uint8_t *p = bs.getBuffer();
        CHECK(p[0] == 0x34 && p[1] == 0x12 && p[2] == 0xD4 && p[5] == 0xA1);
        CHECK(p[18] == 1 && p[19] == 3 && p[20] == 0 && p[21] == 'a');
        CHECK(p[24] == 0xFF && p[25] == 0xFF && p[26] == 0x70 && p[27] == 0x11 && p[28] == 0x01 && p[29] == 0x00);
        Archive::ReadIterator ri = bs.begin();
        uint16_t a; uint32_t b; int64_t c; float f; bool t; std::string s1, s2; std::u16string u;
        Archive::get(ri, a); Archive::get(ri, b); Archive::get(ri, c); Archive::get(ri, f); Archive::get(ri, t);
        Archive::get(ri, s1); Archive::get(ri, s2); Archive::get(ri, u);
        CHECK(a == 0x1234 && b == 0xA1B2C3D4u && c == -2 && f == 1.5f && t);
        CHECK(s1 == "abc" && s2 == longStr && u == u"Hié" && ri.getSize() == 0);
        bool threw = false;
        try { Archive::get(ri, a); } catch (const Archive::ReadException &) { threw = true; }
        CHECK(threw);
    }

    struct OpcodeRow { const char *name; uint32_t value; const char *source; bool inExe; };
    const OpcodeRow kCore3[] = {
#include "core3_opcodes.inc"
    };

    void testMessages()
    {
        int checked = 0, inExe = 0;
        for (const OpcodeRow &row : kCore3)
        {
            uint32_t mine = GameNetworkMessage::calculateType(row.name);
            if (mine != row.value)
                std::printf("FAIL type crc %s: 0x%08X != Core3 0x%08X (%s)\n", row.name, mine, row.value, row.source);
            CHECK(mine == row.value);
            ++checked;
            inExe += row.inExe ? 1 : 0;
        }
        std::printf("core3 opcode table: %d message types checked (%d named in the client exe strings)\n", checked, inExe);
        CHECK(checked >= 15);

        // ClientIdMsg layout: u16 count 4, u32 type, u32 gameBits, u32 token len + bytes, u16 version len + bytes
        Archive::ByteStream token(reinterpret_cast<const uint8_t *>("TOKEN"), 5);
        ClientIdMsg m(0, token, "20050408-18:00");
        Archive::ByteStream packed = m.pack();
        const uint8_t *p = packed.getBuffer();
        CHECK(packed.getSize() == 2 + 4 + 4 + 4 + 5 + 2 + 14);
        CHECK(p[0] == 4 && p[1] == 0);
        uint32_t type;
        std::memcpy(&type, p + 2, 4);
        CHECK(type == 0xD5899226u);
        Archive::ReadIterator ri = packed.begin();
        ClientIdMsg back(ri);
        CHECK(back.getVersion() == "20050408-18:00" && back.getToken().getSize() == 5 && back.getGameBitsToClear() == 0);
        SelectCharacter sc(0x1122334455667788LL);
        CHECK(sc.pack().getSize() == 14); // matches the 14-byte SelectCharacter in the live capture

        GameNetworkMessageDispatcher d;
        int64_t got = 0;
        d.registerHandler("SelectCharacter", [&](Archive::ReadIterator &it) { SelectCharacter s(it); got = s.getId(); });
        Archive::ByteStream sb = sc.pack();
        CHECK(d.dispatch(sb.getBuffer(), sb.getSize()) && got == 0x1122334455667788LL);
        CHECK(!d.dispatch(sb.getBuffer(), 3));
        CHECK(!d.dispatch(sb.getBuffer(), 10)); // truncated body -> ReadException -> false
    }

    // ---------------------------------------------------------------------------------- C++ <-> C++ session
    struct Collector : public UdpConnectionHandler
    {
        std::vector<std::vector<uint8_t>> packets;
        bool connected = false;
        bool terminated = false;
        void OnRoutePacket(UdpConnection *, const uint8_t *data, int len) override { packets.emplace_back(data, data + len); }
        void OnConnectComplete(UdpConnection *) override { connected = true; }
        void OnTerminated(UdpConnection *) override { terminated = true; }
    };

    std::vector<uint8_t> makePayload(int index, int size)
    {
        std::vector<uint8_t> v((size_t)size);
        for (int i = 0; i < size; ++i) v[(size_t)i] = (uint8_t)(index * 31 + i * 7 + 1);
        v[0] = (uint8_t)(1 + index % 200); // application packets must not start with 0 (or they get zero-escaped)
        return v;
    }

    void runSession(int lossPercent)
    {
        UdpManagerParams sp;
        sp.allowIncomingConnections = true;
        sp.bindLoopbackOnly = true;
        sp.crcBytes = 2;
        sp.encryptMethod[0] = cEncryptMethodUserSupplied;
        sp.encryptMethod[1] = cEncryptMethodXor;
        sp.simulateIncomingLossPercent = lossPercent;
        sp.simulateOutgoingLossPercent = lossPercent;
        sp.randomSeed = 1;
        for (auto &rc : sp.reliable) rc.resendDelayCap = 400;
        UdpManager server(sp);
        Collector serverSide;
        server.onConnectRequest = [&](UdpConnection *c) { c->SetHandler(&serverSide); };

        UdpManagerParams cp;
        cp.bindLoopbackOnly = true;
        cp.simulateIncomingLossPercent = lossPercent;
        cp.simulateOutgoingLossPercent = lossPercent;
        cp.randomSeed = 2;
        for (auto &rc : cp.reliable) rc.resendDelayCap = 400;
        UdpManager client(cp);
        CHECK(server.IsValid() && client.IsValid());
        UdpConnection *con = client.EstablishConnection("127.0.0.1", server.GetLocalPort());
        Collector clientSide;
        con->SetHandler(&clientSide);

        auto pump = [&](int ms, const std::function<bool()> &done) {
            auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
            while (std::chrono::steady_clock::now() < end)
            {
                client.GiveTime();
                server.GiveTime();
                if (done()) return true;
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            return false;
        };
        CHECK(pump(15000, [&] { return clientSide.connected; }));
        CHECK(con->GetConfig().crcBytes == 2 && con->GetConfig().encryptMethod[1] == cEncryptMethodXor);

        const int small = 60;
        std::vector<std::vector<uint8_t>> sent;
        for (int i = 0; i < small; ++i)
            sent.push_back(makePayload(i, 10 + (i * 37) % 180));
        sent.push_back(makePayload(small, 5000)); // fragmented
        for (auto &s : sent)
            CHECK(con->Send(cUdpChannelReliable1, s.data(), (int)s.size()));
        bool ok = pump(60000, [&] { return serverSide.packets.size() >= sent.size() && con->IsReliableIdle(); });
        CHECK(ok);
        CHECK(serverSide.packets == sent);
        // echo everything back from the server side
        UdpConnection *srvCon = server.Connections().empty() ? nullptr : server.Connections()[0].get();
        CHECK(srvCon != nullptr);
        if (srvCon)
        {
            for (auto &s : sent)
                srvCon->Send(cUdpChannelReliable1, s.data(), (int)s.size());
            CHECK(pump(60000, [&] { return clientSide.packets.size() >= sent.size() && srvCon->IsReliableIdle(); }));
            CHECK(clientSide.packets == sent);
        }
        const UdpConnectionStatistics &st = con->Stats();
        std::printf("session loss=%d%%: sent %llu dgrams, resent %llu, groups %llu, multi %llu, fragments %llu, "
                    "dropped out/in %llu/%llu, crc rejects %llu, avg ping %d ms\n",
                    lossPercent, (unsigned long long)st.totalPacketsSent, (unsigned long long)st.resentPackets,
                    (unsigned long long)st.groupPacketsSent, (unsigned long long)st.multiPacketsSent,
                    (unsigned long long)st.fragmentsSent, (unsigned long long)st.simulatedLossOut,
                    (unsigned long long)st.simulatedLossIn, (unsigned long long)st.crcRejectedPackets, con->GetAveragePing());
        CHECK(st.groupPacketsSent > 0 && st.fragmentsSent > 0);
        CHECK(st.crcRejectedPackets == 0 && st.corruptPackets == 0);
        if (lossPercent > 0)
            CHECK(st.resentPackets > 0);
        con->Disconnect();
        CHECK(pump(3000, [&] { return serverSide.terminated; }) || lossPercent > 0);
    }
}

int main()
{
    testCrc();
    testVariableValue();
    testXorAndCodec();
    testArchive();
    testMessages();
    runSession(0);
    runSession(20);
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    std::printf("RESULT %s\n", g_failures ? "FAIL" : "PASS");
    return g_failures ? 1 : 0;
}
