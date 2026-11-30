// Crc.cpp -- see Crc.h.
#include "Crc.h"
#include <cstring>

namespace
{
    struct Table
    {
        uint32_t t[256];
        Table()
        {
            for (uint32_t i = 0; i < 256; ++i)
            {
                uint32_t c = i << 24;
                for (int k = 0; k < 8; ++k)
                    c = (c & 0x80000000u) ? ((c << 1) ^ 0x04C11DB7u) : (c << 1);
                t[i] = c;
            }
        }
    };
    const Table &table()
    {
        static const Table instance;
        return instance;
    }
}

uint32_t Crc::calculate(const void *data, size_t length, uint32_t init)
{
    const uint32_t *t = table().t;
    const unsigned char *p = static_cast<const unsigned char *>(data);
    uint32_t c = init;
    for (size_t i = 0; i < length; ++i)
        c = t[((c >> 24) ^ p[i]) & 0xFF] ^ (c << 8);
    return c ^ 0xFFFFFFFFu;
}

uint32_t Crc::calculate(const char *s) { return calculate(s, std::strlen(s)); }

std::string Crc::normalize(const std::string &s)
{
    std::string r(s);
    for (size_t i = 0; i < r.size(); ++i)
        if (r[i] >= 'A' && r[i] <= 'Z') r[i] = (char)(r[i] - 'A' + 'a');
    return r;
}

uint32_t Crc::normalizeAndCalculate(const char *s)
{
    std::string n = normalize(s);
    return calculate(n.data(), n.size());
}
