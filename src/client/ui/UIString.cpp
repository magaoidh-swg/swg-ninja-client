// UIString.cpp -- see UIString.h.
#include "UIString.h"

namespace UIUnicode
{
    UIString narrowToWide(const char *s)
    {
        UIString out;
        if (!s)
            return out;
        for (; *s; ++s)
            out.push_back(static_cast<UIChar>(static_cast<unsigned char>(*s)));
        return out;
    }

    UIString narrowToWide(const UINarrowString &s)
    {
        UIString out;
        out.reserve(s.size());
        for (size_t i = 0; i < s.size(); ++i)
            out.push_back(static_cast<UIChar>(static_cast<unsigned char>(s[i])));
        return out;
    }

    UINarrowString wideToNarrow(const UIString &s)
    {
        UINarrowString out;
        out.reserve(s.size());
        for (size_t i = 0; i < s.size(); ++i)
            out.push_back(static_cast<char>(s[i] & 0xff));
        return out;
    }

    int icmp(const UIString &a, const UIString &b)
    {
        // _wcsicmp compares the NUL-terminated strings: an embedded NUL ends the comparison.
        size_t i = 0;
        for (;; ++i)
        {
            const unsigned ca = i < a.size() ? UICType::toLower(a[i]) : 0u;
            const unsigned cb = i < b.size() ? UICType::toLower(b[i]) : 0u;
            if (ca != cb)
                return ca < cb ? -1 : 1;
            if (ca == 0)
                return 0;
        }
    }

    bool isWhitespace(UIChar c) { return c == ' ' || c == '\n' || c == '\r' || c == '\t'; }

    void tokenize(const UIString &s, std::vector<UIString> &out)
    {
        out.clear();
        size_t i = 0;
        while (i < s.size())
        {
            while (i < s.size() && isWhitespace(s[i]))
                ++i;
            if (i >= s.size())
                break;
            size_t j = i;
            while (j < s.size() && !isWhitespace(s[j]))
                ++j;
            out.push_back(s.substr(i, j - i));
            i = j;
        }
    }

    void trim(UIString &s)
    {
        size_t b = 0, e = s.size();
        while (b < e && isWhitespace(s[b]))
            ++b;
        while (e > b && isWhitespace(s[e - 1]))
            --e;
        s = s.substr(b, e - b);
    }
}
