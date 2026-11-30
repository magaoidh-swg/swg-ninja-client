// UIUtils.cpp -- see UIUtils.h.
#include "UIUtils.h"

#include "UIPalette.h"

#include "UIBaseObject.h"
#include "UIOutputStream.h"

#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <string>

namespace
{
    // Layout strings ("Horizontal", "Vertical"); boolean strings.
    const UIString &sTrue() { static const UIString s = UIUnicode::narrowToWide("true"); return s; }
    const UIString &sFalse() { static const UIString s = UIUnicode::narrowToWide("false"); return s; }
    const UIString &sHorizontal() { static const UIString s = UIUnicode::narrowToWide("Horizontal"); return s; }
    const UIString &sVertical() { static const UIString s = UIUnicode::narrowToWide("Vertical"); return s; }
    // the word-breaking characters of the text widgets
    const UIString &breakingChars() { static const UIString s = UIUnicode::narrowToWide(".\\/!@#$%^&*()-+=|'\"?><{}[]"); return s; }
    // sharedUnicode whitespace " \n\r\t" (string)
    const UIString &whitespaceChars() { static const UIString s = UIUnicode::narrowToWide(" \n\r\t"); return s; }

    UIUtils::PaletteLookup s_paletteLookup = nullptr;

    // _snprintf as linked into the client (static MSVC6 CRT): returns the would-be length when it fits (== count means no NUL was written),
    // -1 when truncated. Used only where the original's exact buffer behaviour is observable.
    int crtSnprintf(char *buf, size_t count, const char *fmt, ...)
    {
        char tmp[2048];
        va_list ap;
        va_start(ap, fmt);
        const int n = std::vsnprintf(tmp, sizeof(tmp), fmt, ap);
        va_end(ap);
        if (n < 0)
            return -1;
        if (static_cast<size_t>(n) < count)
        {
            std::memcpy(buf, tmp, static_cast<size_t>(n) + 1);
            return n;
        }
        std::memcpy(buf, tmp, count);
        return static_cast<size_t>(n) == count ? n : -1;
    }


    // "%0.2f" as the MSVC6 CRT prints it: the value is first reduced to 17 significant digits, then rounded HALF UP at the decimal place
    // (the UCRT rounds the exact binary value half to even, so 2.125 prints "2.12" there but "2.13" in the 2005 client).
    std::string crtFixed2(double v)
    {
        if (v != v || v - v != 0.0)
        {
            char t[64];
            std::snprintf(t, sizeof(t), "%0.2f", v);
            return t;
        }
        const bool neg = std::signbit(v);
        const bool exactZero = (v == 0.0);   // a negative zero prints without a sign in the 2005 CRT (-0.001 still prints "-0.00")
        if (neg) v = -v;
        std::string digits;
        int exp10 = 0;
        if (v == 0.0)
        {
            digits = "0";
        }
        else
        {
            char t[64];
            std::snprintf(t, sizeof(t), "%.16e", v);   // d.dddddddddddddddde+XXX
            digits.push_back(t[0]);
            digits.append(t + 2, 16);
            exp10 = std::atoi(t + 19);
        }
        // value = 0.d0d1d2... * 10^(exp10+1); integer part has exp10+1 digits when exp10 >= 0
        std::string intPart, frac;
        if (exp10 >= 0)
        {
            while (static_cast<int>(digits.size()) < exp10 + 3) digits.push_back('0');
            intPart = digits.substr(0, static_cast<size_t>(exp10) + 1);
            frac = digits.substr(static_cast<size_t>(exp10) + 1);
        }
        else
        {
            intPart = "0";
            frac = std::string(static_cast<size_t>(-exp10 - 1), '0') + digits;
        }
        while (frac.size() < 3) frac.push_back('0');
        const bool up = frac[2] >= '5';
        std::string all = intPart + frac.substr(0, 2);
        if (up)
        {
            int i = static_cast<int>(all.size()) - 1;
            while (i >= 0 && all[static_cast<size_t>(i)] == '9')
            {
                all[static_cast<size_t>(i)] = '0';
                --i;
            }
            if (i < 0)
                all.insert(all.begin(), '1');
            else
                ++all[static_cast<size_t>(i)];
        }
        std::string r = all.substr(0, all.size() - 2) + "." + all.substr(all.size() - 2);
        return (neg && !exactZero ? "-" : "") + r;
    }

    // copy the NUL-terminated static buffer to the output string (zero-extending bytes)
    void bufferToWide(const char *buf, UIString &out) { out = UIUnicode::narrowToWide(buf); }

    UIString::const_iterator skipSpace(const UIString &s, UIString::const_iterator i)
    {
        while (i != s.end() && UICType::isSpace(*i))
            ++i;
        return i;
    }

    unsigned long hexToUl(const UIString &s)
    {
        unsigned long r = 0;
        for (size_t k = 0; k < s.size(); ++k)
        {
            const UIChar c = s[k];
            r <<= 4;
            if (c >= '0' && c <= '9')
                r |= static_cast<unsigned long>(c - '0');
            else if (c >= 'a' && c <= 'f')
                r |= static_cast<unsigned long>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F')
                r |= static_cast<unsigned long>(c - 'A' + 10);
        }
        return r;
    }

    // shared body of ParseColor (3 pairs) and ParseColorARGB (4 pairs)
    bool parseHexColor(const UIString &s, int pairs, UIString out[4])
    {
        UIString::const_iterator i = skipSpace(s, s.begin());
        if (i == s.end())
            return false;
        if (*i != '#')
            return false;
        for (int p = 0; p < pairs; ++p)
        {
            ++i;
            if (i == s.end() || !UICType::isXDigit(*i))
                return false;
            out[p] = UIString(1, *i);
            ++i;
            if (i == s.end() || !UICType::isXDigit(*i))
                return false;
            out[p].push_back(*i);
        }
        ++i;
        i = skipSpace(s, i);
        return i == s.end();
    }

    // Scan the prefix of `s` that the client's atof (_fltin) accepts: [ws][sign]digits[.digits][(e|E|d|D)[sign]digits]
    std::string atofPrefix(const char *s)
    {
        std::string out;
        while (UICType::isSpace(static_cast<unsigned char>(*s)))
            ++s;
        if (*s == '-' || *s == '+')
            out.push_back(*s++);
        size_t digits = 0;
        while (UICType::isDigit(static_cast<unsigned char>(*s)))
        {
            out.push_back(*s++);
            ++digits;
        }
        if (*s == '.')
        {
            out.push_back(*s++);
            while (UICType::isDigit(static_cast<unsigned char>(*s)))
            {
                out.push_back(*s++);
                ++digits;
            }
        }
        if (digits == 0)
            return std::string();
        if (*s == 'e' || *s == 'E' || *s == 'd' || *s == 'D')
        {
            std::string exp(1, 'e');
            const char *p = s + 1;
            if (*p == '-' || *p == '+')
                exp.push_back(*p++);
            if (UICType::isDigit(static_cast<unsigned char>(*p)))
            {
                while (UICType::isDigit(static_cast<unsigned char>(*p)))
                    exp.push_back(*p++);
                out += exp;
            }
        }
        return out;
    }
}

// ---- new code ([ClientImprovements] smoothPlay): the conversions' memory (UIUtils::SetFastConversions) ------------------------------------
namespace
{
    std::atomic<bool> s_fastConversions{ false };

    bool fastConversions() { return s_fastConversions.load(std::memory_order_relaxed); }

    // a direct mapped table of a thread's answers, allocated by its first use and never freed (the UI's thread; a few KB)
    template <class Entry, size_t Size> struct Memo
    {
        Entry entries[Size];
        Entry &at(uint32_t hash) { return entries[hash & (Size - 1)]; }
    };

    uint32_t mix(uint32_t h) { h ^= h >> 16; h *= 0x7feb352du; h ^= h >> 15; h *= 0x846ca68bu; h ^= h >> 16; return h; }

    uint32_t hashString(const UIString &s)
    {
        uint32_t h = 2166136261u;
        for (size_t i = 0; i < s.size(); ++i)
            h = (h ^ static_cast<uint32_t>(s[i])) * 16777619u;
        return mix(h ^ static_cast<uint32_t>(s.size()));
    }

    // value -> text (FormatFloat, FormatLong, FormatPoint, FormatColor): the key is the value's bits
    struct FormatEntry
    {
        bool used = false;
        uint64_t key = 0;
        UIString text;
    };
    // text -> value (ParseFloat, ParseLong, ParsePoint, ParseColor): the parse's result and the value it wrote
    struct ParseEntry
    {
        bool used = false;
        UIString key;
        bool ok = false;
        uint64_t value = 0;
    };

    enum Conversion { C_float, C_long, C_point, C_color, C_count };
    typedef Memo<FormatEntry, 256> FormatMemo;
    typedef Memo<ParseEntry, 256> ParseMemo;
    thread_local FormatMemo *t_format[C_count] = { nullptr, nullptr, nullptr, nullptr };
    thread_local ParseMemo *t_parse[C_count] = { nullptr, nullptr, nullptr, nullptr };

    FormatEntry &formatEntry(Conversion c, uint64_t key)
    {
        if (!t_format[c])
            t_format[c] = new FormatMemo;
        return t_format[c]->at(mix(static_cast<uint32_t>(key) ^ mix(static_cast<uint32_t>(key >> 32) + static_cast<uint32_t>(c))));
    }

    ParseEntry &parseEntry(Conversion c, const UIString &s)
    {
        if (!t_parse[c])
            t_parse[c] = new ParseMemo;
        return t_parse[c]->at(hashString(s));
    }

    // the remembered text of `key`, else `format` makes it (and it is remembered)
    template <class Format> bool rememberedFormat(Conversion c, uint64_t key, UIString &out, Format format)
    {
        FormatEntry &e = formatEntry(c, key);
        if (e.used && e.key == key)
        {
            out = e.text;
            return true;
        }
        const bool ok = format(out);
        e.used = true;
        e.key = key;
        e.text = out;
        return ok;
    }

    // the remembered result of parsing `s`: true and the value (written through `store`), or false (nothing written, as the parse does)
    template <class Parse, class Store> bool rememberedParse(Conversion c, const UIString &s, Parse parse, Store store)
    {
        ParseEntry &e = parseEntry(c, s);
        if (e.used && e.key == s)
        {
            if (e.ok)
                store(e.value);
            return e.ok;
        }
        uint64_t value = 0;
        const bool ok = parse(value);
        e.used = true;
        e.key = s;
        e.ok = ok;
        e.value = value;
        if (ok)
            store(value);
        return ok;
    }

    uint64_t packFloat(float f) { uint32_t bits = 0; std::memcpy(&bits, &f, sizeof(bits)); return bits; }
    float unpackFloat(uint64_t v) { const uint32_t bits = static_cast<uint32_t>(v); float f = 0.0f; std::memcpy(&f, &bits, sizeof(f)); return f; }
    uint64_t packPoint(const UIPoint &p) { return (static_cast<uint64_t>(static_cast<uint32_t>(p.x)) << 32) | static_cast<uint32_t>(p.y); }
    UIPoint unpackPoint(uint64_t v) { return UIPoint(static_cast<UIScalar>(static_cast<int32_t>(static_cast<uint32_t>(v >> 32))), static_cast<UIScalar>(static_cast<int32_t>(static_cast<uint32_t>(v)))); }
    uint64_t packColor(const UIColor &c) { return (static_cast<uint64_t>(c.a) << 24) | (static_cast<uint64_t>(c.r) << 16) | (static_cast<uint64_t>(c.g) << 8) | c.b; }
    UIColor unpackColor(uint64_t v)
    {
        UIColor c;
        c.a = static_cast<unsigned char>(v >> 24);
        c.r = static_cast<unsigned char>(v >> 16);
        c.g = static_cast<unsigned char>(v >> 8);
        c.b = static_cast<unsigned char>(v);
        return c;
    }

    // the original bodies of the functions below, without the conversion memory (the two calls they make into UIUtils are named here)
    using UIUtils::CrtAtoi;
    using UIUtils::CrtAtof;
    bool parseLongUncached(const UIString &s, long &out);
    bool parseFloatUncached(const UIString &s, float &out);
    bool parsePointUncached(const UIString &s, UIPoint &p);
    bool parseColorUncached(const UIString &s, UIColor &out);
    bool formatLongUncached(UIString &out, long in);
    bool formatFloatUncached(UIString &out, float in);
    bool formatPointUncached(UIString &out, const UIPoint &in);
    bool formatColorUncached(UIString &out, const UIColor &in);
}

void UIUtils::SetFastConversions(bool enabled) { s_fastConversions.store(enabled); }
bool UIUtils::GetFastConversions() { return fastConversions(); }

int UIUtils::CrtAtoi(const char *s)
{
    // MSVC6 atol: skip isspace, optional sign, accumulate in a 32-bit int (wraps on overflow)
    while (UICType::isSpace(static_cast<unsigned char>(*s)))
        ++s;
    char sign = *s;
    if (*s == '-' || *s == '+')
        ++s;
    uint32_t total = 0;
    while (UICType::isDigit(static_cast<unsigned char>(*s)))
        total = 10u * total + static_cast<uint32_t>(*s++ - '0');
    return static_cast<int>(sign == '-' ? 0u - total : total);
}

double UIUtils::CrtAtof(const char *s)
{
    const std::string p = atofPrefix(s);
    if (p.empty())
        return 0.0;
    return std::strtod(p.c_str(), nullptr);
}

void UIUtils::SetPaletteLookup(PaletteLookup lookup) { s_paletteLookup = lookup; }

// ------------------------------------------------------------------------------------------------------------------ parsing

bool UIUtils::ParseBoolean(const UIString &s, bool &b)
{
    if (UIUnicode::icmp(s, sTrue()) == 0)
    {
        b = true;
        return true;
    }
    if (UIUnicode::icmp(s, sFalse()) == 0)
    {
        b = false;
        return true;
    }
    return false;
}

bool UIUtils::ParseLong(const UIString &s, long &out)
{
    if (fastConversions())   // the remembered answer (SetFastConversions)
        return rememberedParse(C_long, s, [&s](uint64_t &v) { long l = 0; const bool ok = parseLongUncached(s, l); v = static_cast<uint32_t>(l); return ok; },
                               [&out](uint64_t v) { out = static_cast<long>(static_cast<int32_t>(static_cast<uint32_t>(v))); });
    return parseLongUncached(s, out);
}

namespace
{
bool parseLongUncached(const UIString &s, long &out)
{
    UIString n;
    UIString::const_iterator i = skipSpace(s, s.begin());
    if (i == s.end())
        return false;
    if (*i == '-')
    {
        n.push_back(*i++);
        if (i == s.end())
            return false;
    }
    for (; i != s.end() && UICType::isDigit(*i); ++i)
        n.push_back(*i);
    if (i != s.end())
        return false;
    out = CrtAtoi(UIUnicode::wideToNarrow(n).c_str());
    return true;
}
}

bool UIUtils::ParseInteger(const UIString &s, int &out)
{
    long tmp = 0;
    if (ParseLong(s, tmp))
    {
        out = static_cast<int>(tmp);
        return true;
    }
    return false;
}

bool UIUtils::ParseFloat(const UIString &s, float &out)
{
    if (fastConversions())
        return rememberedParse(C_float, s, [&s](uint64_t &v) { float f = 0.0f; const bool ok = parseFloatUncached(s, f); v = packFloat(f); return ok; },
                               [&out](uint64_t v) { out = unpackFloat(v); });
    return parseFloatUncached(s, out);
}

namespace
{
bool parseFloatUncached(const UIString &s, float &out)
{
    UIString n;
    UIString::const_iterator i = skipSpace(s, s.begin());
    if (i == s.end())
        return false;
    if (*i == '-')
    {
        n.push_back(*i++);
        if (i == s.end())
            return false;
    }
    for (; i != s.end() && (UICType::isDigit(*i) || *i == '.'); ++i)
        n.push_back(*i);
    if (i != s.end())
        return false;
    out = static_cast<float>(CrtAtof(UIUnicode::wideToNarrow(n).c_str()));
    return true;
}
}

bool UIUtils::ParseFloatPoint(const UIString &s, UIFloatPoint &p)
{
    const size_t comma = s.find(UIChar(','), 0);
    if (comma == UIString::npos)
        return false;
    p.x = static_cast<float>(CrtAtof(UIUnicode::wideToNarrow(s.substr(0, comma)).c_str()));
    p.y = static_cast<float>(CrtAtof(UIUnicode::wideToNarrow(s.substr(comma + 1)).c_str()));
    return true;
}

bool UIUtils::ParsePoint(const UIString &s, UIPoint &p)
{
    if (fastConversions())
        return rememberedParse(C_point, s, [&s](uint64_t &v) { UIPoint q(0, 0); const bool ok = parsePointUncached(s, q); v = packPoint(q); return ok; },
                               [&p](uint64_t v) { p = unpackPoint(v); });
    return parsePointUncached(s, p);
}

namespace
{
bool parsePointUncached(const UIString &s, UIPoint &p)
{
    const size_t comma = s.find(UIChar(','), 0);
    if (comma == UIString::npos)
        return false;
    const std::string tmp = UIUnicode::wideToNarrow(s);
    p.x = CrtAtoi(tmp.c_str());
    p.y = CrtAtoi(tmp.c_str() + comma + 1);
    return true;
}
}

bool UIUtils::ParseRect(const UIString &ws, UIRect &out)
{
    size_t commas[3];
    size_t pos = 0;
    for (int i = 0; i < 3; ++i)
    {
        commas[i] = ws.find(UIChar(','), pos);
        if (commas[i] == UIString::npos)
            return false;
        pos = commas[i] + 1;
    }
    const std::string s = UIUnicode::wideToNarrow(ws);
    out.left = CrtAtoi(s.c_str());
    out.top = CrtAtoi(s.c_str() + commas[0] + 1);
    out.right = CrtAtoi(s.c_str() + commas[1] + 1);
    out.bottom = CrtAtoi(s.c_str() + commas[2] + 1);
    return true;
}

bool UIUtils::ParseColor(const UIString &s, UIColor &out)
{
    if (fastConversions())
        return rememberedParse(C_color, s, [&s](uint64_t &v) { UIColor c; const bool ok = parseColorUncached(s, c); v = packColor(c); return ok; },
                               [&out](uint64_t v) { out = unpackColor(v); });
    return parseColorUncached(s, out);
}

namespace
{
bool parseColorUncached(const UIString &s, UIColor &out)
{
    UIString c[4];
    if (!parseHexColor(s, 3, c))
        return false;
    out.r = static_cast<unsigned char>(hexToUl(c[0]));
    out.g = static_cast<unsigned char>(hexToUl(c[1]));
    out.b = static_cast<unsigned char>(hexToUl(c[2]));
    out.a = 0xff;
    return true;
}
}

bool UIUtils::ParseColorARGB(const UIString &s, UIColor &out)
{
    UIString c[4];
    if (!parseHexColor(s, 4, c))
        return false;
    out.a = static_cast<unsigned char>(hexToUl(c[0]));
    out.r = static_cast<unsigned char>(hexToUl(c[1]));
    out.g = static_cast<unsigned char>(hexToUl(c[2]));
    out.b = static_cast<unsigned char>(hexToUl(c[3]));
    return true;
}

bool UIUtils::FindPaletteColor(const UINarrowString &name, UIColor &out)
{
    if (s_paletteLookup)
        return s_paletteLookup(name, out);
    UIPalette *palette = UIPalette::GetDefaultPalette();
    return palette && palette->GetColor(UILowerString(name), out);
}

bool UIUtils::ParseColorOrPalette(const UIString &s, UIColor &out)
{
    if (ParseColor(s, out))
        return true;
    return FindPaletteColor(UIUnicode::wideToNarrow(s), out);
}

bool UIUtils::ParseLayout(const UIString &in, Layout &out)
{
    if (UIUnicode::icmp(in, sHorizontal()) == 0)
    {
        out = L_horizontal;
        return true;
    }
    if (UIUnicode::icmp(in, sVertical()) == 0)
    {
        out = L_vertical;
        return true;
    }
    return false;
}

int UIUtils::ParseLongVector(const UIString &s, LongList &out)
{
    out.clear();
    std::vector<UIString> tokens;
    UIUnicode::tokenize(s, tokens);
    out.reserve(tokens.size());
    for (size_t i = 0; i < tokens.size(); ++i)
        out.push_back(CrtAtoi(UIUnicode::wideToNarrow(tokens[i]).c_str()));
    return static_cast<int>(out.size());
}

int UIUtils::ParseTwoTokens(const UIString &str, UIString tokens[2])
{
    const size_t commaPos = str.find_first_of(UIChar(','));
    tokens[0] = str.substr(0, commaPos);
    UIUnicode::trim(tokens[0]);
    if (commaPos != UIString::npos)
    {
        tokens[1] = str.substr(commaPos + 1);
        UIUnicode::trim(tokens[1]);
        return 2;
    }
    return 1;
}

// ----------------------------------------------------------------------------------------------------------------- formatting

bool UIUtils::FormatBoolean(UIString &out, bool in)
{
    out = in ? sTrue() : sFalse();
    return true;
}

bool UIUtils::FormatLong(UIString &out, long in)             // _snprintf(buf, 128, "%d", In)
{
    if (fastConversions())
        return rememberedFormat(C_long, static_cast<uint32_t>(in), out, [in](UIString &text) { return formatLongUncached(text, in); });
    return formatLongUncached(out, in);
}

namespace
{
bool formatLongUncached(UIString &out, long in)
{
    static char buffer[128];
    crtSnprintf(buffer, sizeof(buffer), "%d", static_cast<int>(in));
    bufferToWide(buffer, out);
    return true;
}
}

bool UIUtils::FormatInteger(UIString &out, int in) { return FormatLong(out, in); }

bool UIUtils::FormatFloat(UIString &out, float in)           // _snprintf(buf, 32, "%0.2f", (double)In)
{
    if (fastConversions())
        return rememberedFormat(C_float, packFloat(in), out, [in](UIString &text) { return formatFloatUncached(text, in); });
    return formatFloatUncached(out, in);
}

namespace
{
bool formatFloatUncached(UIString &out, float in)
{
    static char buffer[33];
    buffer[32] = 0;   // the original continues into the neighbouring static for results >= 32 characters; we stop at 32
    crtSnprintf(buffer, 32, "%s", crtFixed2(static_cast<double>(in)).c_str());
    bufferToWide(buffer, out);
    return true;
}
}

bool UIUtils::FormatPoint(UIString &out, const UIPoint &in)
{
    if (fastConversions())
        return rememberedFormat(C_point, packPoint(in), out, [&in](UIString &text) { return formatPointUncached(text, in); });
    return formatPointUncached(out, in);
}

namespace
{
bool formatPointUncached(UIString &out, const UIPoint &in)
{
    static char buffer[128];
    crtSnprintf(buffer, sizeof(buffer), "%d,%d", static_cast<int>(in.x), static_cast<int>(in.y));
    bufferToWide(buffer, out);
    return true;
}
}

bool UIUtils::FormatFloatPoint(UIString &out, const UIFloatPoint &in)   // sprintf (unbounded)
{
    static char buffer[128];
    std::snprintf(buffer, sizeof(buffer), "%s,%s", crtFixed2(static_cast<double>(in.x)).c_str(), crtFixed2(static_cast<double>(in.y)).c_str());
    bufferToWide(buffer, out);
    return true;
}

bool UIUtils::FormatRect(UIString &out, const UIRect &in)
{
    static char buffer[128];
    crtSnprintf(buffer, sizeof(buffer), "%d,%d,%d,%d", static_cast<int>(in.left), static_cast<int>(in.top), static_cast<int>(in.right),
                static_cast<int>(in.bottom));
    bufferToWide(buffer, out);
    return true;
}

bool UIUtils::FormatColor(UIString &out, const UIColor &in)
{
    if (fastConversions())   // the key holds the alpha too, which "#%02X%02X%02X" does not print (the same text: still exact)
        return rememberedFormat(C_color, packColor(in), out, [&in](UIString &text) { return formatColorUncached(text, in); });
    return formatColorUncached(out, in);
}

namespace
{
bool formatColorUncached(UIString &out, const UIColor &in)
{
    static char buffer[128];
    crtSnprintf(buffer, sizeof(buffer), "#%02X%02X%02X", static_cast<unsigned>(in.r), static_cast<unsigned>(in.g), static_cast<unsigned>(in.b));
    bufferToWide(buffer, out);
    return true;
}
}

bool UIUtils::FormatColorARGB(UIString &out, const UIColor &in)   // alpha is lower-case hex in the original format string
{
    static char buffer[128];
    crtSnprintf(buffer, sizeof(buffer), "#%02x%02X%02X%02X", static_cast<unsigned>(in.a), static_cast<unsigned>(in.r),
                static_cast<unsigned>(in.g), static_cast<unsigned>(in.b));
    bufferToWide(buffer, out);
    return true;
}

bool UIUtils::FormatLayout(UIString &out, Layout in)
{
    out = (in == L_vertical) ? sVertical() : sHorizontal();
    return true;
}

bool UIUtils::FormatLongList(UIString &out, const LongList &in)
{
    static char buffer[1024];
    size_t pos = 0;
    for (LongList::const_iterator i = in.begin(); i != in.end() && pos < sizeof(buffer); ++i)
    {
        // `pos += _snprintf(...)`: a truncated write returns -1 (pos steps back by one) exactly as in the original
        pos += static_cast<size_t>(crtSnprintf(&buffer[pos], sizeof(buffer) - pos, "%d ", static_cast<int>(*i)));
    }
    buffer[sizeof(buffer) - 1] = '\0';
    bufferToWide(buffer, out);
    return true;
}

// narrow overloads (the original keeps these as separate functions using their own static wide strings)
bool UIUtils::FormatBoolean(UINarrowString &result, bool b)
{
    UIString w;
    FormatBoolean(w, b);
    result = UIUnicode::wideToNarrow(w);
    return true;
}

bool UIUtils::FormatFloat(UINarrowString &result, float f)
{
    UIString w;
    FormatFloat(w, f);
    result = UIUnicode::wideToNarrow(w);
    return true;
}

bool UIUtils::FormatColor(UINarrowString &result, const UIColor &c)
{
    UIString w;
    FormatColor(w, c);
    result = UIUnicode::wideToNarrow(w);
    return true;
}

bool UIUtils::FormatColorARGB(UINarrowString &result, const UIColor &c)
{
    UIString w;
    FormatColorARGB(w, c);
    result = UIUnicode::wideToNarrow(w);
    return true;
}

bool UIUtils::FormatLayout(UINarrowString &result, Layout l)
{
    UIString w;
    FormatLayout(w, l);
    result = UIUnicode::wideToNarrow(w);
    return true;
}

// ----------------------------------------------------------------------------------------------------------- word movement

bool UIUtils::MovePointLeftOneWord(const UIString &str, int startpos, int &newpos)
{
    newpos = startpos;
    if (startpos <= 0)
        return false;

    const size_t npos = UIString::npos;
    const size_t lastWhitePos = str.find_last_of(whitespaceChars(), static_cast<size_t>(startpos) - 1);
    const size_t lastBreakPos = str.find_last_of(breakingChars(), static_cast<size_t>(startpos) - 1);

    size_t pos;
    if (lastWhitePos != npos && (lastWhitePos > lastBreakPos || lastBreakPos == npos))
        pos = lastWhitePos;
    else
        pos = lastBreakPos;

    if (pos == static_cast<size_t>(startpos) - 1)
    {
        if (lastBreakPos == pos)
            pos = str.find_last_not_of(breakingChars(), static_cast<size_t>(startpos) - 1);
        else
            pos = str.find_last_not_of(whitespaceChars(), static_cast<size_t>(startpos) - 1);
    }

    newpos = (pos != npos) ? static_cast<int>(pos + 1) : 0;
    return true;
}

bool UIUtils::MovePointRightOneWord(const UIString &str, int startpos, int &newpos)
{
    newpos = startpos;
    if (startpos < 0)
        return false;

    const size_t npos = UIString::npos;
    const size_t firstWhitePos = str.find_first_of(whitespaceChars(), static_cast<size_t>(startpos));
    const size_t firstBreakPos = str.find_first_of(breakingChars(), static_cast<size_t>(startpos));
    size_t pos = std::min(firstWhitePos, firstBreakPos);

    if (pos == static_cast<size_t>(startpos))
    {
        if (firstBreakPos == pos)
            pos = str.find_first_not_of(breakingChars(), static_cast<size_t>(startpos));
        else
            pos = str.find_first_not_of(whitespaceChars(), static_cast<size_t>(startpos));
    }

    newpos = (pos != npos) ? static_cast<int>(pos) : static_cast<int>(str.size());
    return true;
}

// --------------------------------------------------------------------------------------------------------------- diagnostics

void UIUtils::RunTimeDiagnosticDump(const UIBaseObject *dumpingObject, const char *message, const UIBaseObject *contextObject)
{
    UINarrowString fullPath;
    dumpingObject->GetRoot()->GetPathTo(fullPath, dumpingObject);
    UIOutputStream &out = *GetUIOutputStream();
    out << "Error: '" << fullPath.c_str() << "':" << message << "\n";
    if (contextObject)
    {
        out << "Debug dump of the item:\n";
        UIBaseObject::UIPropertyNameVector names;
        contextObject->GetPropertyNames(names, false);
        for (size_t i = 0; i < names.size(); ++i)
        {
            UIString value;
            contextObject->GetProperty(names[i], value);
            out << "\t" << names[i].get().c_str() << " = " << UIUnicode::wideToNarrow(value) << '\n';
        }
    }
}

bool UIUtils::ClipRect(UIRect &rect, UIScalar left, UIScalar top, UIScalar right, UIScalar bottom)
{
    if (bottom <= rect.top || right <= rect.left || rect.bottom <= top || rect.right <= left)
        return false;
    if (rect.top < top)
        rect.top = top;
    if (rect.left < left)
        rect.left = left;
    if (bottom < rect.bottom)
        rect.bottom = bottom;
    if (right < rect.right)
        rect.right = right;
    return true;
}
