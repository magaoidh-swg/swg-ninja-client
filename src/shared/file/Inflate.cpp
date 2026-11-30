// Inflate.cpp -- see Inflate.h.
//
// The decoder is table driven: while a scene loads, the main thread spends most of its time in the archive reads (TreeFile::open -> zlibInflate) of the
// textures, meshes and shaders the scene's objects load, and reading every Huffman code one bit at a time is too slow for that.  The original links the
// zlib library's table driven inflate.  This decoder is written from
// RFC 1950 / 1951 alone: a 64 bit bit buffer, and for each Huffman code a table of the codes up to kFastBits long, indexed by the next kFastBits bits of the stream
// (the canonical code of RFC 1951 3.2.2, bit reversed because the stream is read from the least significant bit); a longer code, an unassigned entry and the last bits of
// the input take the canonical bit at a time decode.  The output, the Adler-32 check and every accept / reject decision are those of the bit at a
// time decoder; a code length set that is over-subscribed (not a
// valid deflate stream) gets no table, so even such a stream decodes exactly as the bit at a time decoder decodes it.
#include "Inflate.h"

#include <cstring>

namespace
{
    const int kFastBits = 10;
    const uint32_t kFastMask = (1u << kFastBits) - 1u;

    // the bits of the deflate stream, least significant bit first (RFC 1951 3.1.1)
    struct Bits
    {
        const uint8_t *p;
        size_t n;
        size_t pos;            // the next byte to load
        uint64_t buffer;       // `count` bits, the next one in bit 0
        int count;
        Bits(const uint8_t *s, size_t len) : p(s), n(len), pos(0), buffer(0), count(0) {}

        // at least 56 bits when the input has them.  With 8 bytes left a whole word is or-ed in: the bits above `count` are then the next bytes of the stream
        // already, and the next refill ors the same values into the same places
        void refill()
        {
            if (pos + 8 <= n)
            {
                uint64_t word;
                std::memcpy(&word, p + pos, 8);
                buffer |= word << count;
                const int bytes = (63 - count) >> 3;
                pos += static_cast<size_t>(bytes);
                count += bytes * 8;
                return;
            }
            while (count <= 56 && pos < n)
            {
                buffer |= static_cast<uint64_t>(p[pos++]) << count;
                count += 8;
            }
        }
        // `k` (0 .. 32) bits; false when the input ends first
        bool get(int k, uint32_t &value)
        {
            if (count < k)
            {
                refill();
                if (count < k)
                    return false;
            }
            value = k == 0 ? 0u : static_cast<uint32_t>(buffer & ((static_cast<uint64_t>(1) << k) - 1u));
            buffer >>= k;
            count -= k;
            return true;
        }
        // the byte position after the last bit taken (the bytes loaded but not taken go back): what a reader that loads one byte at a time has consumed
        size_t consumed() const { return pos - static_cast<size_t>(count / 8); }
        // to the next byte boundary (a stored block, RFC 1951 3.2.4): the bits left of the current byte are dropped, the whole bytes loaded go back
        void alignToByte()
        {
            pos = consumed();
            buffer = 0;
            count = 0;
        }
    };

    struct Huff
    {
        uint16_t count[16];                  // the codes of each length (count[0]: the unused symbols)
        uint16_t symbol[288];                // the symbols in canonical order
        uint16_t fast[1u << kFastBits];      // (length << 9) | symbol of the code the next kFastBits bits start with; 0 = none that short
    };

    void build(Huff &h, const uint8_t *lengths, int n)
    {
        for (int i = 0; i < 16; ++i) h.count[i] = 0;
        for (int i = 0; i < n; ++i) h.count[lengths[i]]++;
        uint16_t offs[16];
        offs[1] = 0;
        for (int i = 1; i < 15; ++i) offs[i + 1] = static_cast<uint16_t>(offs[i] + h.count[i]);
        for (int i = 0; i < n; ++i) if (lengths[i]) h.symbol[offs[lengths[i]]++] = static_cast<uint16_t>(i);

        std::memset(h.fast, 0, sizeof(h.fast));
        int left = 1;                        // an over-subscribed set is no prefix code: no table, the bit at a time decode alone
        for (int len = 1; len <= 15; ++len)
        {
            left <<= 1;
            left -= h.count[len];
            if (left < 0)
                return;
        }
        uint32_t next[16];
        uint32_t code = 0;
        next[0] = 0;
        for (int len = 1; len <= 15; ++len)
        {
            code = (code + (len > 1 ? h.count[len - 1] : 0u)) << 1;
            next[len] = code;
        }
        // RFC 1951 3.2.2: next[len] starts at ((next[len - 1] + count[len - 1]) << 1) with count[0] taken as 0
        for (int i = 0; i < n; ++i)
        {
            const int len = lengths[i];
            if (len == 0)
                continue;
            const uint32_t c = next[len]++;
            if (len > kFastBits)
                continue;
            uint32_t reversed = 0;
            for (int b = 0; b < len; ++b)
                reversed |= ((c >> b) & 1u) << (len - 1 - b);
            const uint16_t entry = static_cast<uint16_t>((len << 9) | i);
            for (uint32_t k = reversed; k <= kFastMask; k += (1u << len))
                h.fast[k] = entry;
        }
    }

    // the canonical decode, one bit at a time (RFC 1951 3.2.2)
    int decodeSlow(Bits &b, const Huff &h)
    {
        int code = 0, first = 0, index = 0;
        for (int len = 1; len <= 15; ++len)
        {
            uint32_t bit;
            if (!b.get(1, bit))
                return -1;
            code |= static_cast<int>(bit);
            const int count = h.count[len];
            if (code - count < first) return h.symbol[index + (code - first)];
            index += count;
            first += count;
            first <<= 1;
            code <<= 1;
        }
        return -1;
    }

    inline int decode(Bits &b, const Huff &h)
    {
        if (b.count < 15)
            b.refill();
        const uint16_t entry = h.fast[static_cast<uint32_t>(b.buffer) & kFastMask];
        const int len = entry >> 9;
        if (len != 0 && len <= b.count)
        {
            b.buffer >>= len;
            b.count -= len;
            return entry & 0x1ff;
        }
        return decodeSlow(b, h);
    }

    // the output, written in place into the vector (grown by doubling when the expected size was short or not given)
    struct Output
    {
        std::vector<uint8_t> &v;
        size_t size;
        explicit Output(std::vector<uint8_t> &vector) : v(vector), size(0) {}
        void reserveFor(size_t more)
        {
            if (size + more <= v.size())
                return;
            size_t capacity = v.size() < 1024 ? 1024 : v.size();
            while (capacity < size + more)
                capacity *= 2;
            v.resize(capacity);
        }
        void copy(size_t distance, size_t length)                 // distance <= size (checked by the caller)
        {
            reserveFor(length);
            uint8_t *const base = v.data();
            const uint8_t *from = base + size - distance;
            uint8_t *to = base + size;
            if (distance >= length)
                std::memcpy(to, from, length);
            else
                for (size_t i = 0; i < length; ++i)
                    to[i] = from[i];                              // an overlapping copy repeats the last `distance` bytes
            size += length;
        }
    };

    const uint16_t lbase[29] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
    const uint16_t lext[29]  = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
    const uint16_t dbase[30] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
    const uint16_t dext[30]  = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};

    // the symbols of one block (RFC 1951 3.2.5); the literals go straight into the output's storage
    bool codes(Bits &b, Output &out, const Huff &lit, const Huff &dist)
    {
        uint8_t *base = out.v.data();
        size_t capacity = out.v.size();
        for (;;)
        {
            int s;
            if (b.count < 15)
                b.refill();
            const uint16_t entry = lit.fast[static_cast<uint32_t>(b.buffer) & kFastMask];
            const int codeLength = entry >> 9;
            if (codeLength != 0 && codeLength <= b.count)
            {
                b.buffer >>= codeLength;
                b.count -= codeLength;
                s = entry & 0x1ff;
            }
            else
            {
                s = decodeSlow(b, lit);
                if (s < 0) return false;
            }
            if (s < 256)
            {
                if (out.size == capacity)
                {
                    out.reserveFor(1);
                    base = out.v.data();
                    capacity = out.v.size();
                }
                base[out.size++] = static_cast<uint8_t>(s);
            }
            else if (s == 256) return true;
            else
            {
                s -= 257;
                if (s >= 29) return false;
                uint32_t extra;
                if (!b.get(lext[s], extra)) return false;
                const size_t len = lbase[s] + extra;
                const int ds = decode(b, dist);
                if (ds < 0 || ds >= 30) return false;
                if (!b.get(dext[ds], extra)) return false;
                const size_t d = dbase[ds] + extra;
                if (d > out.size) return false;
                out.copy(d, len);
                base = out.v.data();
                capacity = out.v.size();
            }
        }
    }

    struct FixedTables
    {
        Huff lit, dist;
        FixedTables()
        {
            uint8_t l[288];
            int i = 0;
            for (; i < 144; ++i) l[i] = 8;
            for (; i < 256; ++i) l[i] = 9;
            for (; i < 280; ++i) l[i] = 7;
            for (; i < 288; ++i) l[i] = 8;
            build(lit, l, 288);
            uint8_t d[30];
            for (i = 0; i < 30; ++i) d[i] = 5;
            build(dist, d, 30);
        }
    };
    const FixedTables &fixedTables()
    {
        static const FixedTables tables;                         // a thread safe static: the loader thread and the terrain worker read archives too
        return tables;
    }

    // RFC 1950 8.2, the sums reduced every 5552 bytes (the most that cannot overflow 32 bits); the same value as reducing after every byte
    uint32_t adler32(const uint8_t *data, size_t length)
    {
        uint32_t a = 1, b = 0;
        size_t i = 0;
        while (i < length)
        {
            size_t block = length - i < 5552 ? length - i : 5552;
            for (; block; --block)
            {
                a += data[i++];
                b += a;
            }
            a %= 65521;
            b %= 65521;
        }
        return (b << 16) | a;
    }
}

bool zlibInflate(const uint8_t *src, size_t srcLen, std::vector<uint8_t> &out, size_t expectedSize)
{
    out.clear();
    if (srcLen < 6) return false;
    if ((src[0] & 0x0F) != 8 || ((src[0] << 8) | src[1]) % 31 != 0 || (src[1] & 0x20)) return false;
    out.resize(expectedSize);
    Output output(out);
    Bits b(src + 2, srcLen - 2);
    bool ok = true;
    uint32_t last = 0;
    do
    {
        uint32_t type;
        if (!b.get(1, last) || !b.get(2, type))
        {
            ok = false;
            break;
        }
        if (type == 0)
        {
            b.alignToByte();
            if (b.pos + 4 > b.n)
            {
                ok = false;
                break;
            }
            const unsigned len = b.p[b.pos] | (b.p[b.pos + 1] << 8);
            const unsigned nlen = b.p[b.pos + 2] | (b.p[b.pos + 3] << 8);
            if ((len ^ 0xFFFF) != nlen)
            {
                ok = false;
                break;
            }
            b.pos += 4;
            if (b.pos + len > b.n)
            {
                ok = false;
                break;
            }
            output.reserveFor(len);
            if (len)
                std::memcpy(out.data() + output.size, b.p + b.pos, len);
            output.size += len;
            b.pos += len;
        }
        else if (type == 1)
        {
            const FixedTables &fixed = fixedTables();
            if (!codes(b, output, fixed.lit, fixed.dist))
            {
                ok = false;
                break;
            }
        }
        else if (type == 2)
        {
            uint32_t hlit, hdist, hclen;
            if (!b.get(5, hlit) || !b.get(5, hdist) || !b.get(4, hclen))
            {
                ok = false;
                break;
            }
            const int nlen = static_cast<int>(hlit) + 257, ndist = static_cast<int>(hdist) + 1, ncode = static_cast<int>(hclen) + 4;
            if (nlen > 286 || ndist > 30)
            {
                ok = false;
                break;
            }
            static const uint8_t order[19] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
            uint8_t lengths[320] = {0};
            for (int i = 0; i < ncode && ok; ++i)
            {
                uint32_t v;
                ok = b.get(3, v);
                lengths[order[i]] = static_cast<uint8_t>(v);
            }
            if (!ok) break;
            Huff lencode;
            build(lencode, lengths, 19);
            int idx = 0;
            uint8_t ll[320] = {0};
            while (ok && idx < nlen + ndist)
            {
                const int sym = decode(b, lencode);
                if (sym < 0)
                {
                    ok = false;
                    break;
                }
                if (sym < 16) ll[idx++] = static_cast<uint8_t>(sym);
                else
                {
                    uint8_t prev = 0;
                    uint32_t v;
                    int rep;
                    if (sym == 16)
                    {
                        if (idx == 0 || !b.get(2, v))
                        {
                            ok = false;
                            break;
                        }
                        prev = ll[idx - 1];
                        rep = 3 + static_cast<int>(v);
                    }
                    else if (sym == 17)
                    {
                        if (!b.get(3, v))
                        {
                            ok = false;
                            break;
                        }
                        rep = 3 + static_cast<int>(v);
                    }
                    else
                    {
                        if (!b.get(7, v))
                        {
                            ok = false;
                            break;
                        }
                        rep = 11 + static_cast<int>(v);
                    }
                    if (idx + rep > nlen + ndist)
                    {
                        ok = false;
                        break;
                    }
                    while (rep--) ll[idx++] = prev;
                }
            }
            if (!ok) break;
            Huff lit, dist;
            build(lit, ll, nlen);
            build(dist, ll + nlen, ndist);
            if (!codes(b, output, lit, dist))
            {
                ok = false;
                break;
            }
        }
        else
        {
            ok = false;
            break;
        }
    } while (!last);
    out.resize(output.size);
    if (!ok) return false;

    // Adler-32 trailer (big-endian) follows the deflate stream, byte aligned.
    const size_t t = 2 + b.consumed();
    if (t + 4 > srcLen) return false;
    const uint32_t want = (static_cast<uint32_t>(src[t]) << 24) | (static_cast<uint32_t>(src[t + 1]) << 16) | (static_cast<uint32_t>(src[t + 2]) << 8) | src[t + 3];
    return adler32(out.data(), out.size()) == want;
}
