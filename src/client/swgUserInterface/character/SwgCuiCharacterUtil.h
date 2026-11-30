// SwgCuiCharacterUtil.h -- small helpers shared by the screens of this library.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUICHARACTERUTIL_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHARACTER_SWGCUICHARACTERUTIL_H

#include "UIText.h"
#include "Unicode.h"
#include "X87Precision.h"

#include <cstdio>
#include <string>

namespace SwgCuiCharacterUtil
{
    // UIText::Clear: a pre-localized text is emptied through SetLocalText, any other through SetText
    inline void clearText(UIText &text)
    {
        if (text.GetFlags() & UIText::F_PreLocalized)
            text.SetLocalText(UIString());
        else
            text.SetText(UIString());
    }

    inline Unicode::String widen(const char *ascii)
    {
        Unicode::String s;
        for (; *ascii; ++ascii)
            s.push_back(static_cast<Unicode::String::value_type>(static_cast<unsigned char>(*ascii)));
        return s;
    }
    inline Unicode::String widen(const std::string &ascii) { return widen(ascii.c_str()); }

    // sprintf(buffer, format, ...) and the narrow-to-wide copy the screens use for numbers ("%d", "%+d", "%d/%d" ...)
    inline Unicode::String formatInt(const char *format, int a)
    {
        char buffer[0x80];
        std::snprintf(buffer, sizeof(buffer), format, a);
        return widen(buffer);
    }
    inline Unicode::String formatInt(const char *format, int a, int b)
    {
        char buffer[0x80];
        std::snprintf(buffer, sizeof(buffer), format, a, b);
        return widen(buffer);
    }

    // __ftol returns a long long (edx:eax) from a 64 bit fistp with the rounding mode set to truncation; the callers use eax, the low dword.  A value
    // whose magnitude is below 2^63 gives the low 32 bits of its truncation (so 2^31 .. 2^63 wrap), a NaN or anything larger gives the integer indefinite
    // 0x8000000000000000 whose low dword is 0
    inline int ftolTruncate(double v)
    {
        if (!(v > -9223372036854775809.0 && v < 9223372036854775808.0))
            return 0;
        return static_cast<int>(static_cast<unsigned int>(static_cast<unsigned long long>(static_cast<long long>(v)) & 0xffffffffull));
    }

    // trunc(a / b * c): fild a; fidiv b; fimul c; __ftol  (the quotient and the product are rounded to the precision of the control word)
    inline int ftolDivMul(int a, int b, int c)
    {
        double v;
        if (X87::precision24())
            v = X87::mul24(X87::div24(static_cast<double>(a), static_cast<double>(b)), static_cast<double>(c));
        else
            v = static_cast<double>(a) / static_cast<double>(b) * static_cast<double>(c);
        return ftolTruncate(v);
    }

    // the food / drink bars of the character sheet: ratio = filling / max clamped to [0, 1] (a NaN stays a NaN: the compares of the original leave it alone)
    // width = trunc(parentWidth * ratio)
    inline int ftolFractionOfWidth(int filling, int max, int width)
    {
        const bool p24 = X87::precision24();
        double ratio = p24 ? X87::div24(static_cast<double>(filling), static_cast<double>(max)) : static_cast<double>(filling) / static_cast<double>(max);
        if (ratio < 0.0)
            ratio = 0.0;
        else if (ratio > 1.0)
            ratio = 1.0;
        const double v = p24 ? X87::mul24(static_cast<double>(width), ratio) : static_cast<double>(width) * ratio;
        return ftolTruncate(v);
    }

    // trunc(a * b / c) as the retail x87 code computes it: fild a; fimul b; fidiv c; __ftol -- every arithmetic result is rounded to the precision selected by
    // the control word (24 bits in the retail client, 53 in the tests that never install FloatingPointUnit), integer operands are exact
    inline int ftolMulDiv(int a, int b, int c)
    {
        double v;
        if (X87::precision24())
            v = X87::div24(X87::mul24(static_cast<double>(a), static_cast<double>(b)), static_cast<double>(c));
        else
            v = static_cast<double>(a) * static_cast<double>(b) / static_cast<double>(c);
        return ftolTruncate(v);
    }
}

#endif
