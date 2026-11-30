// SwgCuiDatapadUtil.h -- small helpers shared by the screens of this library.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_DATAPAD_SWGCUIDATAPADUTIL_H
#define SWG_CLIENT_SWGUSERINTERFACE_DATAPAD_SWGCUIDATAPADUTIL_H

#include "UIString.h"
#include "Unicode.h"
#include "X87Precision.h"

#include <cstdio>
#include <string>

namespace SwgCuiDatapadUtil
{
    // __ftol returns a long long (edx:eax) from a 64 bit fistp with the rounding mode set to truncation; the callers use eax, the low dword.  A value
    // whose magnitude is below 2^63 gives the low 32 bits of its truncation (so 2^31 .. 2^63 wrap), a NaN or anything larger gives the integer indefinite
    // 0x8000000000000000 whose low dword is 0
    inline int ftolTruncate(double v)
    {
        if (!(v > -9223372036854775809.0 && v < 9223372036854775808.0))
            return 0;
        return static_cast<int>(static_cast<unsigned int>(static_cast<unsigned long long>(static_cast<long long>(v)) & 0xffffffffull));
    }

    // the narrow-to-wide copy of the screens
    inline UIString widen(const char *ascii)
    {
        UIString s;
        for (; *ascii; ++ascii)
            s.push_back(static_cast<UIChar>(static_cast<unsigned char>(*ascii)));
        return s;
    }
    inline UIString widen(const std::string &ascii) { return widen(ascii.c_str()); }

    inline UIString toUi(const Unicode::String &s) { return UIString(s.begin(), s.end()); }
    inline Unicode::String fromUi(const UIString &s) { return Unicode::String(s.begin(), s.end()); }

    inline std::string narrow(const UIString &s)
    {
        std::string r;
        r.reserve(s.size());
        for (size_t i = 0; i < s.size(); ++i)
            r.push_back(static_cast<char>(s[i]));
        return r;
    }

    inline UIString formatInt(const char *format, int a)
    {
        char buffer[0x80];
        std::snprintf(buffer, sizeof(buffer), format, a);
        return widen(buffer);
    }
}

#endif
