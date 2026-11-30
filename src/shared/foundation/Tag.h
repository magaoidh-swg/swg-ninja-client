// Tag.h -- four-character tags (IFF chunk/form ids, TRE magic).
#ifndef SWG_FOUNDATION_TAG_H
#define SWG_FOUNDATION_TAG_H

#include <cstdint>
#include <string>

typedef uint32_t Tag;

// Tag value is the four characters read big-endian, i.e. TAG_STR("FORM") == 0x464F524D, the same order the
// bytes appear in an IFF file. Tags with digits or spaces ("0001", "SPS ") use TAG_STR as well.
#define TAG_STR(s) \
    ((Tag)(((uint32_t)(unsigned char)(s)[0] << 24) | ((uint32_t)(unsigned char)(s)[1] << 16) | \
           ((uint32_t)(unsigned char)(s)[2] << 8) | (uint32_t)(unsigned char)(s)[3]))
#define TAG(a, b, c, d) \
    ((Tag)(((uint32_t)(unsigned char)(#a[0]) << 24) | ((uint32_t)(unsigned char)(#b[0]) << 16) | \
           ((uint32_t)(unsigned char)(#c[0]) << 8) | (uint32_t)(unsigned char)(#d[0])))

#define TAG_FORM TAG_STR("FORM")
#define TAG_CAT  TAG_STR("CAT ")
#define TAG_LIST TAG_STR("LIST")

inline std::string tagToString(Tag t)
{
    std::string s(4, ' ');
    for (int i = 0; i < 4; ++i)
    {
        unsigned char c = (unsigned char)(t >> (24 - 8 * i));
        s[i] = (c >= 32 && c < 127) ? (char)c : '?';
    }
    return s;
}

#endif
