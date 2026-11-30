// UdpCodec.h -- raw-packet transforms of a UdpConnection: the encrypt passes + CRC applied by PhysicalSend and undone
// by ProcessRawPacket. Pure functions so they can be vector-tested against the engine3 port
// and differentially against the original machine code (tests/udpParity).
//
#ifndef SWG_NETWORK_UDPCODEC_H
#define SWG_NETWORK_UDPCODEC_H

#include <cstdint>
#include <functional>
#include <vector>

enum EncryptMethod
{
    cEncryptMethodNone = 0,
    cEncryptMethodUserSupplied = 1,  // sharedNetwork: zlib compression + trailing flag byte
    cEncryptMethodUserSupplied2 = 2, // the client's handler copies the buffer unchanged
    cEncryptMethodXorBuffer = 3,     // key buffer from the PRNG
    cEncryptMethodXor = 4
};

// Per-connection values the server dictates in the Confirm packet (copied as 5 dwords to UdpConnection+0x11C at
// encryptCode (also the CRC seed), crcBytes, encryptMethod[2], maxRawPacketSize.
struct UdpConnectionConfig
{
    uint32_t encryptCode = 0;
    int crcBytes = 0;
    EncryptMethod encryptMethod[2] = {cEncryptMethodNone, cEncryptMethodNone};
    int maxRawPacketSize = 496;

    // derived by UdpCodec::setupEncryptModel (UdpConnection::SetupEncryptModel)
    // Params.userSuppliedEncryptExpansionBytes (manager+0x138) / ...2 (+0x13C): the client sets 1 and leaves 0
    // UdpManager::Params::Params.
    int userSuppliedExpansion[2] = {1, 0};
    std::vector<uint8_t> xorKeyBuffer; // conn+0x190, built lazily for cEncryptMethodXorBuffer
};

// The user supplied passes of the UdpManager handler.  In the original the UdpManager::Params carries a handler object and the encrypt pass of method 1
// (UserSupplied) calls its OnUserSuppliedEncrypt / OnUserSuppliedDecrypt, method 2 its Encrypt2 / Decrypt2: the client
// ManagerHandler compresses there and keeps the byte counters the net status window reads (NetworkHandler
// getRecvTotalCompressedByteCount ...).  When a pass is set, encode / decode run the method through it; an empty pass runs the built-in one (the same algorithm, no counters).
// The decrypt pass of method 1 writes into a buffer of the hard maximum raw packet size (the handler expands into a ConfigSharedNetwork::getMaxRawPacketSize sized buffer,
// which can exceed the maxRawPacketSize of the connection), and is not called for an empty payload (the handler reads the flag byte at the end).
struct UserSuppliedPasses
{
    typedef std::function<int(uint8_t *dest, const uint8_t *src, int len)> Pass;
    Pass encrypt;      // method 1 (cEncryptMethodUserSupplied)
    Pass decrypt;
    Pass encrypt2;     // method 2 (cEncryptMethodUserSupplied2)
    Pass decrypt2;
    bool any() const { return encrypt || decrypt || encrypt2 || decrypt2; }
};

namespace UdpCodec
{
    enum DecodeResult
    {
        cDecodeOk = 0,
        cDecodeTooShort,     // corrupt reason 6 (shorter than crcBytes)
        cDecodeCrcMismatch,  // CRC-reject callback
        cDecodeBadHeader,    // corrupt reason 3
        cDecodeDecryptFailed // corrupt reason 4
    };

    // Expansion of the encrypt passes (conn+0x194): sum over the two passes of the method's expansion
    // (UserSupplied -> userSuppliedExpansion[0], UserSupplied2 -> userSuppliedExpansion[1], others 0).
    int encryptExpansionBytes(const UdpConnectionConfig &config);

    // UdpConnection::SetupEncryptModel: for method 3 and only if not built yet, generates the XorBuffer key buffer
    // from `managerMaxRawPacketSize` (UdpManager::Params::maxRawPacketSize) and config.encryptCode.
    void setupEncryptModel(UdpConnectionConfig &config, int managerMaxRawPacketSize);

    // The key buffer generator used by setupEncryptModel.
    std::vector<uint8_t> buildXorBufferKey(uint32_t encryptCode, int managerMaxRawPacketSize);

    // 00 01 / 00 02 / 00 1D / 00 1E are never CRC'd or encrypted.
    bool isUnencryptedPacket(const uint8_t *data, int len);

    bool encode(const UdpConnectionConfig &config, const uint8_t *data, int len, std::vector<uint8_t> &out, const UserSuppliedPasses *passes = nullptr);
    DecodeResult decode(const UdpConnectionConfig &config, const uint8_t *data, int len, std::vector<uint8_t> &out, const UserSuppliedPasses *passes = nullptr);

    // Individual passes (return output length, -1 on failure). dest must hold len + 1 bytes.
    int xorEncrypt(uint32_t key, uint8_t *dest, const uint8_t *src, int len);
    int xorDecrypt(uint32_t key, uint8_t *dest, const uint8_t *src, int len);
    int compressEncrypt(uint8_t *dest, const uint8_t *src, int len);
    int compressDecrypt(uint8_t *dest, const uint8_t *src, int len, int maxOut);
    // Returns len, or -1 when the payload is longer than the key buffer, where the original would
    // read past the heap block.
    int xorBufferEncrypt(uint32_t encryptCode, const uint8_t *key, int keyLen, uint8_t *dest, const uint8_t *src, int len);
    int xorBufferDecrypt(uint32_t encryptCode, const uint8_t *key, int keyLen, uint8_t *dest, const uint8_t *src, int len);
    // UserSupplied2 (client ManagerHandler): memcpy, returns len.
    int userSupplied2Encrypt(uint8_t *dest, const uint8_t *src, int len);
    int userSupplied2Decrypt(uint8_t *dest, const uint8_t *src, int len);

    // Append the low crcBytes of CRC32(seed) big-endian.
    void appendCrc(std::vector<uint8_t> &packet, uint32_t seed, int crcBytes);
}

#endif
