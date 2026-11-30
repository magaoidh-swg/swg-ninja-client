// UdpCodec.cpp -- see UdpCodec.h.
#include "UdpCodec.h"

#include "UdpLibrary.h"
#include "UdpMisc.h"
#include "ZlibCompressor.h"

#include <cstring>
#include <memory>

namespace
{
    inline uint32_t loadLE(const uint8_t *p)
    {
        uint32_t v;
        std::memcpy(&v, p, 4);
        return v;
    }
    inline void storeLE(uint8_t *p, uint32_t v) { std::memcpy(p, &v, 4); }

    int runPass(EncryptMethod method, bool encrypt, const UdpConnectionConfig &config, uint8_t *dest, const uint8_t *src, int len, const UserSuppliedPasses *passes)
    {
        switch (method)
        {
        case cEncryptMethodNone:
            if (len > 0) std::memcpy(dest, src, (size_t)len);
            return len;
        case cEncryptMethodUserSupplied:
            if (passes)
            {
                const UserSuppliedPasses::Pass &pass = encrypt ? passes->encrypt : passes->decrypt;
                if (pass)
                    return (!encrypt && len < 1) ? -1 : pass(dest, src, len);   // the decrypt pass reads the flag byte at the end of the payload
            }
            return encrypt ? UdpCodec::compressEncrypt(dest, src, len)
                           : UdpCodec::compressDecrypt(dest, src, len, config.maxRawPacketSize);
        case cEncryptMethodXor:
            return encrypt ? UdpCodec::xorEncrypt(config.encryptCode, dest, src, len)
                           : UdpCodec::xorDecrypt(config.encryptCode, dest, src, len);
        case cEncryptMethodUserSupplied2:
            if (passes)
            {
                const UserSuppliedPasses::Pass &pass = encrypt ? passes->encrypt2 : passes->decrypt2;
                if (pass)
                    return pass(dest, src, len);
            }
            return encrypt ? UdpCodec::userSupplied2Encrypt(dest, src, len) : UdpCodec::userSupplied2Decrypt(dest, src, len);
        case cEncryptMethodXorBuffer:
            return encrypt ? UdpCodec::xorBufferEncrypt(config.encryptCode, config.xorKeyBuffer.data(), (int)config.xorKeyBuffer.size(), dest, src, len)
                           : UdpCodec::xorBufferDecrypt(config.encryptCode, config.xorKeyBuffer.data(), (int)config.xorKeyBuffer.size(), dest, src, len);
        default:
            return -1; // methods > 4: SetupEncryptModel leaves the slot untouched; a connection never negotiates them
        }
    }

    // One pass over a whole packet honouring the 1/2-byte header rule. Returns false on failure.
    bool passPacket(EncryptMethod method, bool encrypt, const UdpConnectionConfig &config, std::vector<uint8_t> &packet,
                    UdpCodec::DecodeResult *why, const UserSuppliedPasses *passes)
    {
        if (method == cEncryptMethodNone)
            return true;
        int len = (int)packet.size();
        if (len < 1)
        {
            if (why) *why = UdpCodec::cDecodeBadHeader;
            return false;
        }
        int hdr = (packet[0] == 0) ? 2 : 1;
        if (len < hdr)
        {
            if (why) *why = UdpCodec::cDecodeBadHeader;
            return false;
        }
        // decrypt of a compressed packet may expand up to maxRawPacketSize; allow generous room
        int room = len + 1;
        if (!encrypt && method == cEncryptMethodUserSupplied)
        {
            room = hdr + (config.maxRawPacketSize > len ? config.maxRawPacketSize : len) + 1;
            if (passes && passes->decrypt && room < hdr + cUdpHardMaxRawPacketSize + 1)
                room = hdr + cUdpHardMaxRawPacketSize + 1;      // the expand buffer of the handler is not bounded by the maxRawPacketSize of the connection
        }
        std::unique_ptr<uint8_t[]> out(new uint8_t[(size_t)room]);
        std::memcpy(out.get(), packet.data(), (size_t)hdr);
        int r = runPass(method, encrypt, config, out.get() + hdr, packet.data() + hdr, len - hdr, passes);
        if (r < 0 || r > room - hdr)
        {
            if (why) *why = UdpCodec::cDecodeDecryptFailed;
            return false;
        }
        packet.assign(out.get(), out.get() + hdr + r);
        return true;
    }
}

int UdpCodec::encryptExpansionBytes(const UdpConnectionConfig &config)
{
    int n = 0;
    for (int i = 0; i < 2; ++i)
    {
        if (config.encryptMethod[i] == cEncryptMethodUserSupplied)
            n += config.userSuppliedExpansion[0]; // conn+0x194 += Params+0x138
        else if (config.encryptMethod[i] == cEncryptMethodUserSupplied2)
            n += config.userSuppliedExpansion[1]; // conn+0x194 += Params+0x13C
    }
    return n;
}

std::vector<uint8_t> UdpCodec::buildXorBufferKey(uint32_t encryptCode, int managerMaxRawPacketSize)
{
    // v = maxRaw + 1; size = ((v + (v < 0 ? 3 : 0)) >> 2) << 2
    const int v = managerMaxRawPacketSize + 1;
    const int size = ((v + (v < 0 ? 3 : 0)) >> 2) << 2;
    std::vector<uint8_t> key;
    if (size > 0)
        key.resize((size_t)size);
    int32_t seed = (int32_t)encryptCode;
    for (int i = 0; i < size; ++i)
        key[(size_t)i] = (uint8_t)UdpMisc::RandomStep(&seed);
    return key;
}

void UdpCodec::setupEncryptModel(UdpConnectionConfig &config, int managerMaxRawPacketSize)
{
    for (int i = 0; i < 2; ++i)
        if (config.encryptMethod[i] == cEncryptMethodXorBuffer && config.xorKeyBuffer.empty())
            config.xorKeyBuffer = buildXorBufferKey(config.encryptCode, managerMaxRawPacketSize);
}

int UdpCodec::xorBufferEncrypt(uint32_t encryptCode, const uint8_t *key, int keyLen, uint8_t *dest, const uint8_t *src, int len)
{
    // deviation: the original has no length check and reads past the key buffer; the reconstruction fails the pass instead
    if (len > keyLen)
        return -1;
    uint32_t prev = encryptCode;
    int i = 0;
    for (; i + 4 <= len; i += 4)
    {
        const uint32_t v = loadLE(src + i) ^ prev ^ loadLE(key + i);
        storeLE(dest + i, v);
        prev = v;
    }
    for (; i < len; ++i)
        dest[i] = (uint8_t)(src[i] ^ key[i]);
    return len;
}

int UdpCodec::xorBufferDecrypt(uint32_t encryptCode, const uint8_t *key, int keyLen, uint8_t *dest, const uint8_t *src, int len)
{
    if (len > keyLen)
        return -1;
    uint32_t prev = encryptCode;
    int i = 0;
    for (; i + 4 <= len; i += 4)
    {
        const uint32_t c = loadLE(src + i);
        storeLE(dest + i, loadLE(key + i) ^ c ^ prev);
        prev = c;
    }
    for (; i < len; ++i)
        dest[i] = (uint8_t)(src[i] ^ key[i]);
    return len;
}

int UdpCodec::userSupplied2Encrypt(uint8_t *dest, const uint8_t *src, int len)
{
    if (len > 0) std::memcpy(dest, src, (size_t)len);
    return len;
}

int UdpCodec::userSupplied2Decrypt(uint8_t *dest, const uint8_t *src, int len)
{
    if (len > 0) std::memcpy(dest, src, (size_t)len);
    return len;
}

bool UdpCodec::isUnencryptedPacket(const uint8_t *data, int len)
{
    return len >= 2 && data[0] == 0 && (data[1] == 0x01 || data[1] == 0x02 || data[1] == 0x1D || data[1] == 0x1E);
}

int UdpCodec::xorEncrypt(uint32_t key, uint8_t *dest, const uint8_t *src, int len)
{
    int i = 0;
    for (; i + 4 <= len; i += 4)
    {
        uint32_t v = loadLE(src + i) ^ key;
        storeLE(dest + i, v);
        key = v;
    }
    for (; i < len; ++i)
        dest[i] = (uint8_t)(src[i] ^ (uint8_t)key);
    return len;
}

int UdpCodec::xorDecrypt(uint32_t key, uint8_t *dest, const uint8_t *src, int len)
{
    int i = 0;
    for (; i + 4 <= len; i += 4)
    {
        uint32_t c = loadLE(src + i);
        storeLE(dest + i, c ^ key);
        key = c;
    }
    for (; i < len; ++i)
        dest[i] = (uint8_t)(src[i] ^ (uint8_t)key);
    return len;
}

int UdpCodec::compressEncrypt(uint8_t *dest, const uint8_t *src, int len)
{
    int result = ZlibCompressor::compress(src, len, dest, len);
    if (result < 0 || result > len)
    {
        if (len > 0) std::memcpy(dest, src, (size_t)len);
        dest[len] = 0;
        return len + 1;
    }
    dest[result] = 1;
    return result + 1;
}

int UdpCodec::compressDecrypt(uint8_t *dest, const uint8_t *src, int len, int maxOut)
{
    if (len < 1)
        return -1;
    uint8_t flag = src[len - 1];
    if (flag == 1)
        return ZlibCompressor::expand(src, len - 1, dest, maxOut);
    if (flag == 0)
    {
        if (len > 1) std::memcpy(dest, src, (size_t)(len - 1));
        return len - 1;
    }
    return -1; // "invalid compression bit in buffer"
}

void UdpCodec::appendCrc(std::vector<uint8_t> &packet, uint32_t seed, int crcBytes)
{
    if (crcBytes <= 0)
        return;
    uint32_t crc = UdpMisc::Crc32(packet.data(), packet.size(), seed);
    for (int i = crcBytes - 1; i >= 0; --i)
        packet.push_back((uint8_t)(crc >> (8 * i)));
}

bool UdpCodec::encode(const UdpConnectionConfig &config, const uint8_t *data, int len, std::vector<uint8_t> &out, const UserSuppliedPasses *passes)
{
    out.assign(data, data + len);
    for (int pass = 0; pass < 2; ++pass)
        if (!passPacket(config.encryptMethod[pass], true, config, out, nullptr, passes))
            return false;
    appendCrc(out, config.encryptCode, config.crcBytes);
    return true;
}

UdpCodec::DecodeResult UdpCodec::decode(const UdpConnectionConfig &config, const uint8_t *data, int len, std::vector<uint8_t> &out, const UserSuppliedPasses *passes)
{
    if (isUnencryptedPacket(data, len))
    {
        out.assign(data, data + len);
        return cDecodeOk;
    }
    int body = len;
    if (config.crcBytes > 0)
    {
        if (len < config.crcBytes)
            return cDecodeTooShort;
        body = len - config.crcBytes;
        uint32_t crc = UdpMisc::Crc32(data, (size_t)body, config.encryptCode);
        uint32_t wire = 0;
        for (int i = 0; i < config.crcBytes; ++i)
            wire = (wire << 8) | data[body + i];
        uint32_t mask = (config.crcBytes >= 4) ? 0xFFFFFFFFu : ((1u << (8 * config.crcBytes)) - 1u);
        if ((crc & mask) != wire)
            return cDecodeCrcMismatch;
    }
    out.assign(data, data + body);
    DecodeResult why = cDecodeOk;
    for (int pass = 1; pass >= 0; --pass)
        if (!passPacket(config.encryptMethod[pass], false, config, out, &why, passes))
            return why;
    return cDecodeOk;
}
