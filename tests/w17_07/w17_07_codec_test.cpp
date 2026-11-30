// w17_07_codec_test.cpp -- the user supplied passes of the UDP codec (UdpCodec::UserSuppliedPasses) and the ManagerHandler byte counters the net status window reads.
//
// In the original the encrypt methods 1 and 2 of UdpConnection call the OnUserSupplied* functions of the UdpManager's handler; the client's
// ManagerHandler compresses there and keeps the per connection and global totals NetworkHandler::getRecvTotalCompressedByteCount ... return.
// When the library compresses inside its own codec and never reaches the handler, the totals stay zero and "bandwidth in" of the net status window
// stays blank.  Checked here, with the codec alone (no sockets):
//   * the bytes on the wire are identical with and without the passes (the handler's algorithm is the codec's),
//   * the counters take exactly what the original adds: send uncompressed += the payload length without the header byte, send compressed += the pass result (compressed
//     length + the flag byte; the payload length + 1 for a payload that does not compress), recv compressed += the length handed to the decrypt pass, recv uncompressed +=
//     the expanded length,
//   * a packet that does not decode fails the same way (invalid flag, an empty payload that the handler never sees),
//   * method 2 (UserSupplied2, a plain copy in the client's handler) goes through the handler too.
#include "TestHarness.h"
#include "PerThreadData.h"

#include "ConfigSharedNetwork.h"
#include "Fatal.h"
#include "ManagerHandler.h"
#include "UdpCodec.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace
{
    UdpConnectionConfig makeConfig(EncryptMethod first, EncryptMethod second)
    {
        UdpConnectionConfig cfg;
        cfg.encryptCode = 0x5eed1234u;
        cfg.crcBytes = 2;
        cfg.encryptMethod[0] = first;
        cfg.encryptMethod[1] = second;
        cfg.maxRawPacketSize = 496;
        return cfg;
    }

    UserSuppliedPasses bind(ManagerHandler &handler)
    {
        UserSuppliedPasses passes;
        ManagerHandler *const h = &handler;
        passes.encrypt = [h](uint8_t *dest, const uint8_t *src, int len) { return h->OnUserSuppliedEncrypt(0, dest, src, len); };
        passes.decrypt = [h](uint8_t *dest, const uint8_t *src, int len) { return h->OnUserSuppliedDecrypt(0, dest, src, len); };
        passes.encrypt2 = [h](uint8_t *dest, const uint8_t *src, int len) { return h->OnUserSuppliedEncrypt2(0, dest, src, len); };
        passes.decrypt2 = [h](uint8_t *dest, const uint8_t *src, int len) { return h->OnUserSuppliedDecrypt2(0, dest, src, len); };
        return passes;
    }

    std::vector<uint8_t> compressiblePayload(int size)
    {
        std::vector<uint8_t> p(static_cast<size_t>(size));
        for (int i = 0; i < size; ++i)
            p[static_cast<size_t>(i)] = static_cast<uint8_t>((i % 9) * 3 + 1);
        p[0] = 0x05;                               // an application packet never starts with 0 (a zero header byte is escaped)
        return p;
    }

    std::vector<uint8_t> incompressiblePayload(int size)
    {
        std::vector<uint8_t> p(static_cast<size_t>(size));
        uint32_t state = 0x1234abcdu;
        for (int i = 0; i < size; ++i)
        {
            state = state * 1664525u + 1013904223u;
            p[static_cast<size_t>(i)] = static_cast<uint8_t>(state >> 24);
        }
        p[0] = 0x07;
        return p;
    }

    void testCompressible()
    {
        std::printf("-- a payload that compresses: identical wire bytes, counters of\n");
        ManagerHandler::resetTotalsForTesting();
        ManagerHandler *const handler = new ManagerHandler(0);
        const UserSuppliedPasses passes = bind(*handler);
        const UdpConnectionConfig cfg = makeConfig(cEncryptMethodUserSupplied, cEncryptMethodXor);
        const std::vector<uint8_t> payload = compressiblePayload(300);

        std::vector<uint8_t> plain, hooked;
        CHECK(UdpCodec::encode(cfg, payload.data(), static_cast<int>(payload.size()), plain));
        CHECK(handler->getSendUncompressedByteCount() == 0 && ManagerHandler::getSendTotalUncompressedByteCount() == 0);      // the built-in pass keeps no counters
        CHECK(UdpCodec::encode(cfg, payload.data(), static_cast<int>(payload.size()), hooked, &passes));
        CHECK(plain == hooked);

        const int hdr = 1;
        const int body = static_cast<int>(hooked.size()) - hdr - cfg.crcBytes;                   // the pass result: compressed length + the flag byte
        CHECK(body > 0 && body < 299);
        CHECK_EQ(handler->getSendUncompressedByteCount(), 299);
        CHECK_EQ(handler->getSendCompressedByteCount(), body);
        CHECK_EQ(ManagerHandler::getSendTotalUncompressedByteCount(), 299);
        CHECK_EQ(ManagerHandler::getSendTotalCompressedByteCount(), body);
        CHECK_EQ(handler->getRecvCompressedByteCount(), 0);

        std::vector<uint8_t> a, b;
        CHECK(UdpCodec::decode(cfg, hooked.data(), static_cast<int>(hooked.size()), a) == UdpCodec::cDecodeOk);
        CHECK(a == payload);
        CHECK_EQ(handler->getRecvCompressedByteCount(), 0);
        CHECK(UdpCodec::decode(cfg, hooked.data(), static_cast<int>(hooked.size()), b, &passes) == UdpCodec::cDecodeOk);
        CHECK(b == payload);
        CHECK_EQ(handler->getRecvCompressedByteCount(), body);                                    // recv compressed += the length handed to the decrypt pass
        CHECK_EQ(handler->getRecvUncompressedByteCount(), 299);                                   // recv uncompressed += the expanded length
        CHECK_EQ(ManagerHandler::getRecvTotalCompressedByteCount(), body);
        CHECK_EQ(ManagerHandler::getRecvTotalUncompressedByteCount(), 299);
        CHECK(ManagerHandler::getTotalCompressionRatio() > 1.0);

        // the totals keep growing with every packet
        CHECK(UdpCodec::encode(cfg, payload.data(), static_cast<int>(payload.size()), hooked, &passes));
        CHECK_EQ(ManagerHandler::getSendTotalUncompressedByteCount(), 2 * 299);
        CHECK_EQ(ManagerHandler::getSendTotalCompressedByteCount(), 2 * body);
        handler->Release();
    }

    void testIncompressible()
    {
        std::printf("-- a payload that does not compress: stored raw with the flag byte 0\n");
        ManagerHandler::resetTotalsForTesting();
        ManagerHandler *const handler = new ManagerHandler(0);
        const UserSuppliedPasses passes = bind(*handler);
        const UdpConnectionConfig cfg = makeConfig(cEncryptMethodUserSupplied, cEncryptMethodXor);
        const std::vector<uint8_t> payload = incompressiblePayload(120);

        std::vector<uint8_t> plain, hooked;
        CHECK(UdpCodec::encode(cfg, payload.data(), static_cast<int>(payload.size()), plain));
        CHECK(UdpCodec::encode(cfg, payload.data(), static_cast<int>(payload.size()), hooked, &passes));
        CHECK(plain == hooked);
        CHECK_EQ(handler->getSendUncompressedByteCount(), 119);
        CHECK_EQ(handler->getSendCompressedByteCount(), 120);                                    // the payload length + the flag byte
        std::vector<uint8_t> out;
        CHECK(UdpCodec::decode(cfg, hooked.data(), static_cast<int>(hooked.size()), out, &passes) == UdpCodec::cDecodeOk);
        CHECK(out == payload);
        CHECK_EQ(handler->getRecvCompressedByteCount(), 120);
        CHECK_EQ(handler->getRecvUncompressedByteCount(), 0);                                    // a stored packet is not counted as expanded (only flag 1 is)
        handler->Release();
    }

    void testBadPackets()
    {
        std::printf("-- packets that do not decode\n");
        ManagerHandler::resetTotalsForTesting();
        ManagerHandler *const handler = new ManagerHandler(0);
        const UserSuppliedPasses passes = bind(*handler);
        const UdpConnectionConfig compress = makeConfig(cEncryptMethodUserSupplied, cEncryptMethodXor);
        const UdpConnectionConfig raw = makeConfig(cEncryptMethodNone, cEncryptMethodXor);
        std::vector<uint8_t> out;

        // a flag byte that is neither 0 nor 1: "invalid compression bit in buffer", -1, the decrypt fails (built-in and handler alike)
        std::vector<uint8_t> payload = compressiblePayload(40);
        payload.push_back(7);
        std::vector<uint8_t> wire;
        CHECK(UdpCodec::encode(raw, payload.data(), static_cast<int>(payload.size()), wire));
        CHECK(UdpCodec::decode(compress, wire.data(), static_cast<int>(wire.size()), out) == UdpCodec::cDecodeDecryptFailed);
        CHECK(UdpCodec::decode(compress, wire.data(), static_cast<int>(wire.size()), out, &passes) == UdpCodec::cDecodeDecryptFailed);

        // a packet of the header byte and the CRC only: the pass gets no payload and fails without calling the handler (it reads the flag at the end)
        std::vector<uint8_t> headerOnly(1, 0x05);
        CHECK(UdpCodec::encode(raw, headerOnly.data(), 1, wire));
        const int before = handler->getRecvCompressedByteCount();
        CHECK(UdpCodec::decode(compress, wire.data(), static_cast<int>(wire.size()), out, &passes) == UdpCodec::cDecodeDecryptFailed);
        CHECK_EQ(handler->getRecvCompressedByteCount(), before);
        CHECK(UdpCodec::decode(compress, wire.data(), static_cast<int>(wire.size()), out) == UdpCodec::cDecodeDecryptFailed);
        handler->Release();
    }

    void testUserSupplied2()
    {
        std::printf("-- method 2 goes through the handler's Encrypt2 / Decrypt2\n");
        int encrypts = 0, decrypts = 0;
        UserSuppliedPasses passes;
        passes.encrypt2 = [&encrypts](uint8_t *dest, const uint8_t *src, int len) { ++encrypts; std::copy(src, src + len, dest); return len; };
        passes.decrypt2 = [&decrypts](uint8_t *dest, const uint8_t *src, int len) { ++decrypts; std::copy(src, src + len, dest); return len; };
        const UdpConnectionConfig cfg = makeConfig(cEncryptMethodUserSupplied2, cEncryptMethodXor);
        const std::vector<uint8_t> payload = compressiblePayload(64);
        std::vector<uint8_t> plain, hooked, out;
        CHECK(UdpCodec::encode(cfg, payload.data(), static_cast<int>(payload.size()), plain));
        CHECK(UdpCodec::encode(cfg, payload.data(), static_cast<int>(payload.size()), hooked, &passes));
        CHECK(plain == hooked);
        CHECK_EQ(encrypts, 1);
        CHECK(UdpCodec::decode(cfg, hooked.data(), static_cast<int>(hooked.size()), out, &passes) == UdpCodec::cDecodeOk);
        CHECK(out == payload);
        CHECK_EQ(decrypts, 1);
    }
}

int main()
{
    std::setvbuf(stdout, 0, _IONBF, 0);
    PerThreadData::install();
    FoundationDebug::setReportSink([](int, const char *) {});
    ConfigSharedNetwork::installDefaults(45000);
    testCompressible();
    testIncompressible();
    testBadPackets();
    testUserSupplied2();
    std::printf("w17_07_codec_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
