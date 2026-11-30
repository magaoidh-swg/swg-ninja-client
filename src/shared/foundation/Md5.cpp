// Md5.cpp -- see Md5.h.
#include "Md5.h"
#include <cstring>

static const uint32_t K[64] = {
 0xd76aa478,0xe8c7b756,0x242070db,0xc1bdceee,0xf57c0faf,0x4787c62a,0xa8304613,0xfd469501,
 0x698098d8,0x8b44f7af,0xffff5bb1,0x895cd7be,0x6b901122,0xfd987193,0xa679438e,0x49b40821,
 0xf61e2562,0xc040b340,0x265e5a51,0xe9b6c7aa,0xd62f105d,0x02441453,0xd8a1e681,0xe7d3fbc8,
 0x21e1cde6,0xc33707d6,0xf4d50d87,0x455a14ed,0xa9e3e905,0xfcefa3f8,0x676f02d9,0x8d2a4c8a,
 0xfffa3942,0x8771f681,0x6d9d6122,0xfde5380c,0xa4beea44,0x4bdecfa9,0xf6bb4b60,0xbebfbc70,
 0x289b7ec6,0xeaa127fa,0xd4ef3085,0x04881d05,0xd9d4d039,0xe6db99e5,0x1fa27cf8,0xc4ac5665,
 0xf4292244,0x432aff97,0xab9423a7,0xfc93a039,0x655b59c3,0x8f0ccc92,0xffeff47d,0x85845dd1,
 0x6fa87e4f,0xfe2ce6e0,0xa3014314,0x4e0811a1,0xf7537e82,0xbd3af235,0x2ad7d2bb,0xeb86d391};
static const int S[64] = {7,12,17,22,7,12,17,22,7,12,17,22,7,12,17,22,5,9,14,20,5,9,14,20,5,9,14,20,5,9,14,20,
 4,11,16,23,4,11,16,23,4,11,16,23,4,11,16,23,6,10,15,21,6,10,15,21,6,10,15,21,6,10,15,21};

Md5::Md5() : a_(0x67452301), b_(0xefcdab89), c_(0x98badcfe), d_(0x10325476), total_(0), used_(0) {}

void Md5::block(const unsigned char *p)
{
    uint32_t m[16];
    for (int i = 0; i < 16; ++i)
        m[i] = (uint32_t)p[i*4] | ((uint32_t)p[i*4+1] << 8) | ((uint32_t)p[i*4+2] << 16) | ((uint32_t)p[i*4+3] << 24);
    uint32_t a = a_, b = b_, c = c_, d = d_;
    for (int i = 0; i < 64; ++i)
    {
        uint32_t f;
        int g;
        if (i < 16)
        {
            f = (b & c) | (~b & d);
            g = i;
        }
        else if (i < 32)
        {
            f = (d & b) | (~d & c);
            g = (5*i + 1) & 15;
        }
        else if (i < 48)
        {
            f = b ^ c ^ d;
            g = (3*i + 5) & 15;
        }
        else
        {
            f = c ^ (b | ~d);
            g = (7*i) & 15;
        }
        uint32_t tmp = d;
        d = c;
        c = b;
        uint32_t x = a + f + K[i] + m[g];
        b = b + ((x << S[i]) | (x >> (32 - S[i])));
        a = tmp;
    }
    a_ += a;
    b_ += b;
    c_ += c;
    d_ += d;
}

void Md5::update(const void *data, size_t len)
{
    const unsigned char *p = static_cast<const unsigned char *>(data);
    total_ += len;
    while (len)
    {
        size_t n = 64 - used_;
        if (n > len)
            n = len;
        std::memcpy(buf_ + used_, p, n);
        used_ += n;
        p += n;
        len -= n;
        if (used_ == 64)
        {
            block(buf_);
            used_ = 0;
        }
    }
}

void Md5::finish(unsigned char out[16])
{
    uint64_t bits = total_ * 8;
    unsigned char pad = 0x80;
    update(&pad, 1);
    unsigned char z = 0;
    while (used_ != 56)
        update(&z, 1);
    unsigned char l[8];
    for (int i = 0; i < 8; ++i)
        l[i] = (unsigned char)(bits >> (8*i));
    update(l, 8);
    uint32_t v[4] = {a_, b_, c_, d_};
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            out[i*4+j] = (unsigned char)(v[i] >> (8*j));
}

void Md5::digest(const void *data, size_t len, unsigned char out[16])
{
    Md5 m;
    m.update(data, len);
    m.finish(out);
}

std::string Md5::toHex(const unsigned char d[16])
{
    static const char *h = "0123456789abcdef";
    std::string s;
    for (int i = 0; i < 16; ++i)
    {
        s += h[d[i] >> 4];
        s += h[d[i] & 15];
    }
    return s;
}
