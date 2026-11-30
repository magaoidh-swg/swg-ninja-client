// utf8.cpp -- see utf8.h.
#include "utf8.h"

#include <cstring>

namespace Unicode
{
    static const signed char UTF8_charSizeArray[16] = { 2, 2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 5, 6 };

    int UTF8_charSize(const char *ptr)
    {
        const unsigned char c = static_cast<unsigned char>(*ptr);
        if ((c & 0x80) == 0)
            return 1;
        return UTF8_charSizeArray[(c & 0x3C) >> 2];
    }

    // The original reads the lead byte as a SIGNED char: for 2/3 byte sequences the lead byte is
    // (char & 0x1f) / sign-extended char arithmetic exactly as in the original (the result is truncated to 16 bits).
    int UTF8_convertCharToUTF16(const char *ptr, UTF16 *ret)
    {
        const int len = UTF8_charSize(ptr);
        if (len == 1)
        {
            *ret = static_cast<UTF16>(static_cast<int>(static_cast<signed char>(ptr[0])));
        }
        else if (len == 2)
        {
            *ret = static_cast<UTF16>(static_cast<signed char>(ptr[0] & 0x1f) * 0x40 + static_cast<signed char>(ptr[1] & 0x3f));
        }
        else if (len == 3)
        {
            *ret = static_cast<UTF16>((static_cast<signed char>(ptr[1] & 0x3f) + static_cast<signed char>(ptr[0]) * 0x40) * 0x40 +
                                      static_cast<signed char>(ptr[2] & 0x3f));
        }
        return len;
    }

    int UTF8_convertToUTF16(const char *ptr, UTF16 *ret, int limit)
    {
        int count = 0;
        if (static_cast<unsigned char>(*ptr) == 0)
        {
            *ret = 0;
            return 0;
        }
        do
        {
            if (limit - 1 <= count)
                break;
            const int clen = UTF8_convertCharToUTF16(ptr, ret);
            ptr += clen;
            ++ret;
            ++count;
        } while (static_cast<unsigned char>(*ptr) != 0);
        *ret = 0;
        return count;
    }

    int UTF16_convertCharToUTF8(UTF16 char16, char *ret, int limit)
    {
        const unsigned char low = static_cast<unsigned char>(char16);
        if (char16 < 0x81)
        {
            if (0 < limit)
            {
                ret[0] = static_cast<char>(low);
                return 1;
            }
        }
        else if (char16 < 0x800)
        {
            if (1 < limit)
            {
                ret[0] = static_cast<char>(static_cast<unsigned char>(((char16 >> 6) & 0x1f) - 0x40));
                ret[1] = static_cast<char>(static_cast<unsigned char>((low & 0x3f) + 0x80));
                return 2;
            }
        }
        else if (2 < limit)
        {
            ret[0] = static_cast<char>(static_cast<unsigned char>(((char16 >> 12) & 0xf) - 0x20));
            ret[1] = static_cast<char>(static_cast<unsigned char>(((char16 >> 6) & 0x3f) + 0x80));
            ret[2] = static_cast<char>(static_cast<unsigned char>((low & 0x3f) + 0x80));
            return 3;
        }
        return 0;
    }

    int UTF16_convertToUTF8(const UTF16 *ptr, char *ret, int limit)
    {
        if (*ptr == 0)
        {
            *ret = 0;
            return 0;
        }
        do
        {
            if (limit == 0)
                break;
            const int clen = UTF16_convertCharToUTF8(*ptr, ret, limit);
            if (clen == 0)
                break;
            ++ptr;
            ret += clen;
            limit -= clen;
        } while (*ptr != 0);
        *ret = 0;
        return 0;
    }

    Unicode::String UTF8ToUnicode(const char *source)
    {
        Unicode::String result;
        const int length = static_cast<int>(std::strlen(source)) + 1;
        UTF16 *buffer = new UTF16[static_cast<size_t>(length)];
        UTF8_convertToUTF16(source, buffer, length);
        size_t n = 0;
        while (buffer[n] != 0)
            ++n;
        result.assign(buffer, n);
        delete[] buffer;
        return result;
    }
}
