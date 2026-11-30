// ZlibCompressor.cpp -- see ZlibCompressor.h (independent RFC 1950/1951 encoder; inflate from shared/file).
#include "ZlibCompressor.h"

#include "Inflate.h"

#include <cstring>
#include <vector>

namespace
{
    struct BitWriter
    {
        std::vector<uint8_t> &out;
        uint32_t buf = 0;
        int cnt = 0;
        explicit BitWriter(std::vector<uint8_t> &o) : out(o) {}
        void put(uint32_t bits, int n) // LSB-first
        {
            buf |= bits << cnt;
            cnt += n;
            while (cnt >= 8)
            {
                out.push_back((uint8_t)buf);
                buf >>= 8;
                cnt -= 8;
            }
        }
        void putHuff(uint32_t code, int n) // Huffman codes are stored MSB-first
        {
            uint32_t r = 0;
            for (int i = 0; i < n; ++i)
                r |= ((code >> i) & 1u) << (n - 1 - i);
            put(r, n);
        }
        void flush()
        {
            if (cnt > 0)
                out.push_back((uint8_t)buf);
            buf = 0;
            cnt = 0;
        }
    };

    const uint16_t kLenBase[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    const uint8_t kLenExtra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    const uint16_t kDistBase[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    const uint8_t kDistExtra[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

    void putLiteral(BitWriter &w, int v)
    {
        if (v < 144) w.putHuff(0x30 + v, 8);
        else if (v < 256) w.putHuff(0x190 + (v - 144), 9);
        else if (v < 280) w.putHuff(v - 256, 7);
        else w.putHuff(0xC0 + (v - 280), 8);
    }

    void putMatch(BitWriter &w, int len, int dist)
    {
        int li = 28;
        while (kLenBase[li] > len) --li;
        putLiteral(w, 257 + li);
        if (kLenExtra[li]) w.put((uint32_t)(len - kLenBase[li]), kLenExtra[li]);
        int di = 29;
        while (kDistBase[di] > dist) --di;
        w.putHuff((uint32_t)di, 5);
        if (kDistExtra[di]) w.put((uint32_t)(dist - kDistBase[di]), kDistExtra[di]);
    }

    uint32_t adler32(const uint8_t *p, size_t n)
    {
        uint32_t a = 1, b = 0;
        for (size_t i = 0; i < n; ++i)
        {
            a = (a + p[i]) % 65521u;
            b = (b + a) % 65521u;
        }
        return (b << 16) | a;
    }
}

int ZlibCompressor::compress(const uint8_t *src, int srcLen, uint8_t *dest, int destLen)
{
    if (srcLen < 0 || destLen < 0)
        return -1;
    std::vector<uint8_t> out;
    out.reserve((size_t)srcLen + 16);
    out.push_back(0x78); // CMF: deflate, 32K window
    out.push_back(0x9C); // FLG: default level, check bits ok (0x789C % 31 == 0)

    BitWriter w(out);
    w.put(1, 1); // BFINAL
    w.put(1, 2); // BTYPE = 01 fixed Huffman

    const int kHashSize = 1 << 12;
    const int kWindow = 32768;
    const int kMaxChain = 32;
    std::vector<int> head(kHashSize, -1);
    std::vector<int> prev((size_t)(srcLen > 0 ? srcLen : 1), -1);
    auto hash3 = [&](int i) { return ((src[i] << 8) ^ (src[i + 1] << 4) ^ src[i + 2]) & (kHashSize - 1); };
    auto insert = [&](int i) {
        if (i + 2 < srcLen)
        {
            int h = hash3(i);
            prev[(size_t)i] = head[(size_t)h];
            head[(size_t)h] = i;
        }
    };

    int i = 0;
    while (i < srcLen)
    {
        int bestLen = 0, bestDist = 0;
        if (i + 2 < srcLen)
        {
            int cand = head[(size_t)hash3(i)];
            int chain = 0;
            while (cand >= 0 && i - cand <= kWindow && chain++ < kMaxChain)
            {
                int maxLen = srcLen - i;
                if (maxLen > 258) maxLen = 258;
                int l = 0;
                while (l < maxLen && src[cand + l] == src[i + l]) ++l;
                if (l > bestLen)
                {
                    bestLen = l;
                    bestDist = i - cand;
                    if (l == maxLen) break;
                }
                cand = prev[(size_t)cand];
            }
        }
        if (bestLen >= 3)
        {
            putMatch(w, bestLen, bestDist);
            for (int k = 0; k < bestLen; ++k) insert(i + k);
            i += bestLen;
        }
        else
        {
            putLiteral(w, src[i]);
            insert(i);
            ++i;
        }
    }
    putLiteral(w, 256); // end of block
    w.flush();
    uint32_t a = adler32(src, (size_t)srcLen);
    out.push_back((uint8_t)(a >> 24));
    out.push_back((uint8_t)(a >> 16));
    out.push_back((uint8_t)(a >> 8));
    out.push_back((uint8_t)a);

    if ((int)out.size() > destLen)
        return -1;
    std::memcpy(dest, out.data(), out.size());
    return (int)out.size();
}

int ZlibCompressor::expand(const uint8_t *src, int srcLen, uint8_t *dest, int destLen)
{
    if (srcLen <= 0)
        return -1;
    std::vector<uint8_t> out;
    if (!zlibInflate(src, (size_t)srcLen, out, 0))
        return -1;
    if ((int)out.size() > destLen)
        return -1;
    if (!out.empty())
        std::memcpy(dest, out.data(), out.size());
    return (int)out.size();
}
