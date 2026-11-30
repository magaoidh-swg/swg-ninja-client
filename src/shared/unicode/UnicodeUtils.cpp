#include "UnicodeUtils.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace Unicode
{
    // ------------------------------------------------------------------------------------------------------------------
    String &narrowToWide(const char *nstr, String &str)
    {
        str.clear();
        for (; *nstr; ++nstr)
            str.push_back(static_cast<unicode_char_t>(static_cast<unsigned char>(*nstr)));
        return str;
    }

    String &narrowToWide(const NarrowString &nstr, String &str)
    {
        str.assign(nstr.size(), 0);
        for (size_t i = 0; i < nstr.size(); ++i)
            str[i] = static_cast<unicode_char_t>(static_cast<unsigned char>(nstr[i]));
        return str;
    }

    String narrowToWide(const char *nstr)
    {
        String result;
        narrowToWide(nstr, result);
        return result;
    }

    String narrowToWide(const NarrowString &nstr)
    {
        String result;
        narrowToWide(nstr, result);
        return result;
    }

    NarrowString &wideToNarrow(const String &str, NarrowString &nstr)
    {
        nstr.assign(str.size(), '\0');
        for (size_t i = 0; i < str.size(); ++i)
            nstr[i] = static_cast<char>(str[i]);
        return nstr;
    }

    NarrowString wideToNarrow(const String &str)
    {
        NarrowString result;
        wideToNarrow(str, result);
        return result;
    }

    // the binary converts the C string (c_str, so an embedded NUL ends the text) with UTF8ToUnicode.
    // The original reads past the end of truncated multi-byte sequences (undefined behaviour); this code does not.
    String &utf8ToWide(const UTF8String &nstr, String &str)
    {
        str = UTF8ToUnicode(nstr.c_str());
        return str;
    }

    String utf8ToWide(const UTF8String &nstr)
    {
        String result;
        utf8ToWide(nstr, result);
        return result;
    }

    UTF8String &wideToUTF8(const String &nstr, UTF8String &str)
    {
        str.clear();
        str.reserve(nstr.size() * 3 + 2);
        for (String::const_iterator from = nstr.begin(); from != nstr.end(); ++from)
        {
            if (*from >= 0x0001 && *from <= 0x007f)
                str += static_cast<char>(((*from) & 0x007f));
            else if (*from == 0x0000)
                str += static_cast<char>(0x0000);
            else if (*from >= 0x0800)
            {
                str += static_cast<char>(0x00e0 | (((*from) >> 12) & 0x0f));
                str += static_cast<char>(0x0080 | (((*from) >> 6) & 0x3f));
                str += static_cast<char>(0x0080 | ((*from) & 0x3f));
            }
            else
            {
                str += static_cast<char>(0x00c0 | (((*from) >> 6) & 0x1f));
                str += static_cast<char>(0x0080 | ((*from) & 0x3f));
            }
        }
        return str;
    }

    UTF8String wideToUTF8(const String &nstr)
    {
        UTF8String result;
        wideToUTF8(nstr, result);
        return result;
    }

    // ------------------------------------------------------------------------------------------------------------------
    // copy, then per-byte tolower/toupper (CRT)
    NarrowString toLower(const NarrowString &nstr)
    {
        NarrowString retval(nstr);
        for (size_t i = 0; i < retval.size(); ++i)
            retval[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(retval[i])));
        return retval;
    }

    NarrowString toUpper(const NarrowString &nstr)
    {
        NarrowString retval(nstr);
        for (size_t i = 0; i < retval.size(); ++i)
            retval[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(retval[i])));
        return retval;
    }

    String toLower(const String &nstr)
    {
        String retval(nstr);
        for (size_t i = 0; i < retval.size(); ++i)
            retval[i] = toLowerWideChar(retval[i]);
        return retval;
    }

    String toUpper(const String &nstr)
    {
        String retval(nstr);
        for (size_t i = 0; i < retval.size(); ++i)
            retval[i] = toUpperWideChar(retval[i]);
        return retval;
    }

    // ------------------------------------------------------------------------------------------------------------------
    // trimming
    // The instantiation called by tokenize with the whitespace set: the range
    // [find_first_not_of(white), find_last_not_of(white)] is returned; when the string contains NO character outside the set
    // the string is returned UNCHANGED.
    const String getTrim(const String &str, const unicode_char_t *white)
    {
        const size_t first = str.find_first_not_of(white);
        if (first == String::npos)
            return str;
        const size_t last = str.find_last_not_of(white);
        return str.substr(first, last == String::npos ? String::npos : (last - first) + 1);
    }

    String &trim(String &str, const unicode_char_t *white)
    {
        return (str = getTrim(str, white));
    }

    // The narrow instantiation: an all-whitespace string is returned unchanged.
    const NarrowString getTrim(const NarrowString &str, const char *white)
    {
        const size_t first = str.find_first_not_of(white);
        if (first == NarrowString::npos)
            return str;
        const size_t last = str.find_last_not_of(white);
        return str.substr(first, last == NarrowString::npos ? NarrowString::npos : (last - first) + 1);
    }

    NarrowString &trim(NarrowString &str, const char *white)
    {
        return (str = getTrim(str, white));
    }

    size_t skipWhitespace(const String &str, size_t pos, const unicode_char_t *white) { return str.find_first_not_of(white, pos); }
    size_t skipWhitespace(const NarrowString &str, size_t pos, const char *white) { return str.find_first_not_of(white, pos); }

    // ------------------------------------------------------------------------------------------------------------------
    template <typename T, typename U>
    static bool getFirstTokenTemplate(const T &str, size_t pos, size_t &endpos, T &token, const U *sepChars)
    {
        const size_t first_nonspace = str.find_first_not_of(sepChars, pos);
        if (first_nonspace != T::npos)
        {
            const size_t first_space = str.find_first_of(sepChars, first_nonspace);
            if (first_space != T::npos)
                token = str.substr(first_nonspace, first_space - first_nonspace);
            else
                token = str.substr(first_nonspace);
            endpos = first_space;
            return true;
        }
        return false;
    }

    bool getFirstToken(const String &str, size_t pos, size_t &endpos, String &token, const unicode_char_t *sepChars)
    {
        return getFirstTokenTemplate(str, pos, endpos, token, sepChars);
    }

    bool getFirstToken(const NarrowString &str, size_t pos, size_t &endpos, NarrowString &token, const char *sepChars)
    {
        return getFirstTokenTemplate(str, pos, endpos, token, sepChars);
    }

    template <typename T, typename U>
    static bool getNthTokenTemplate(const T &str, size_t n, size_t &pos, size_t &endpos, T &token, const U *sepChars)
    {
        size_t desired_first_nonspace = 0;
        size_t space = 0;
        if (n == 0)
            desired_first_nonspace = pos;
        else
        {
            for (size_t i = 0; i < n; ++i)
            {
                space = str.find_first_of(sepChars, pos);
                if (space == T::npos)
                    return false;
                desired_first_nonspace = str.find_first_not_of(sepChars, space);
                if (desired_first_nonspace == T::npos)
                    return false;
                pos = desired_first_nonspace;
            }
        }
        const size_t first_space = str.find_first_of(sepChars, desired_first_nonspace);
        if (first_space != T::npos)
            token = str.substr(desired_first_nonspace, first_space - desired_first_nonspace);
        else
            token = str.substr(desired_first_nonspace);
        endpos = first_space;
        if (pos == endpos)
            return false;
        return true;
    }

    bool getNthToken(const String &str, size_t n, size_t &pos, size_t &endpos, String &token, const unicode_char_t *sepChars)
    {
        return getNthTokenTemplate(str, n, pos, endpos, token, sepChars);
    }

    bool getNthToken(const NarrowString &str, size_t n, size_t &pos, size_t &endpos, NarrowString &token, const char *sepChars)
    {
        return getNthTokenTemplate(str, n, pos, endpos, token, sepChars);
    }

    // ------------------------------------------------------------------------------------------------------------------
    bool tokenize(const String &theStr, UnicodeStringVector &result, const String *delimiters, const String *separators)
    {
        size_t whichToken = 0, token_start = 0, token_end = 0;
        return tokenize(theStr, result, 0, whichToken, token_start, token_end, delimiters, separators);
    }

    // The steps of the original: trim with " \n\r\t", drop one leading '/', the
    // quote / separator / delimiter scanning, the empty quoted token case and the whichToken bookkeeping.
    bool tokenize(const String &theStr, UnicodeStringVector &result, size_t tokenPos, size_t &whichToken, size_t &token_start, size_t &token_end,
                  const String *delimiters, const String *separators)
    {
        size_t end_pos = 0;
        size_t start_pos = 0;
        whichToken = 0;
        result.clear();

        String str = getTrim(theStr);
        if (str.empty())
            return false;
        if (str[0] == '/')
            str.erase(0, 1);

        size_t sep_pos = String::npos;
        for (;;)
        {
            if (end_pos >= str.size())
                break;

            if (separators)
                sep_pos = str.find_first_of(*separators, end_pos);

            if (delimiters)
                start_pos = str.find_first_not_of(*delimiters, end_pos);
            else
                start_pos = str.find_first_not_of(static_cast<unicode_char_t>(' '), end_pos);

            if (start_pos == String::npos)
                break;

            bool separatorFound = false;
            if (sep_pos != String::npos)
            {
                if (sep_pos <= start_pos || start_pos == String::npos)
                {
                    start_pos = sep_pos;
                    end_pos = start_pos + 1;
                    if (end_pos >= str.size())
                        end_pos = str.size() - 1;
                    separatorFound = true;
                }
            }

            bool hasQuotes = false;
            if (!separatorFound)
            {
                if (str[start_pos] == '\"')
                {
                    if (++start_pos >= str.size())
                        break;
                    end_pos = str.find_first_of(static_cast<unicode_char_t>('\"'), start_pos);
                    hasQuotes = true;
                }
                else
                {
                    if (delimiters)
                        end_pos = str.find_first_of(*delimiters, start_pos);
                    else
                        end_pos = str.find_first_of(static_cast<unicode_char_t>(' '), start_pos);
                    if (sep_pos != String::npos && sep_pos > 0)
                    {
                        if (sep_pos < end_pos)
                            end_pos = sep_pos;
                    }
                }
            }

            if (start_pos == end_pos)
            {
                if (hasQuotes)
                {
                    result.push_back(String());
                    ++end_pos;
                    continue;
                }
                break;
            }

            if (start_pos <= tokenPos)
            {
                whichToken = result.size();
                token_start = start_pos;
                token_end = end_pos;
            }

            if (end_pos == String::npos)
            {
                result.push_back(str.substr(start_pos));
                break;
            }
            result.push_back(str.substr(start_pos, end_pos - start_pos));
            if (hasQuotes)
                ++end_pos;
        }
        return true;
    }

    // empty -> 0, otherwise atoi(wideToNarrow(str))
    int toInt(const String &str)
    {
        int result = 0;
        if (!str.empty())
            result = std::atoi(wideToNarrow(str).c_str());
        return result;
    }

    float toFloat(const String &str)
    {
        float result = 0.0f;
        if (!str.empty())
            result = static_cast<float>(std::atof(wideToNarrow(str).c_str()));
        return result;
    }

    bool toBool(const String &str)
    {
        bool result = false;
        if (!str.empty())
            result = (std::atoi(wideToNarrow(str).c_str()) != 0);
        return result;
    }

    void intToWide(int value, String &str)
    {
        char buffer[16];
        std::snprintf(buffer, sizeof(buffer), "%d", value);
        str = narrowToWide(buffer);
    }

    String intToWide(int value)
    {
        String str;
        intToWide(value, str);
        return str;
    }

    bool isUnicode(const String &theStr)
    {
        for (String::const_iterator i = theStr.begin(); i != theStr.end(); ++i)
            if (*i > 255)
                return true;
        return false;
    }

    unsigned short utf8CharSize(unicode_char_t value)
    {
        if (value < 0x80)
            return 1;
        if (value < 0x800)
            return 2;
        return 3;
    }

    unsigned int utf8Size(const String &str)
    {
        unsigned int count = 0;
        for (String::const_iterator from = str.begin(); from != str.end(); ++from)
            count += utf8CharSize(*from);
        return count;
    }

    void truncateToUTF8Size(String &str, unsigned int size)
    {
        if (size < utf8Size(str))
            str = utf8ToWide(wideToUTF8(str).substr(0, size));
    }

    String &appendStringField(String &dst, const String &src, size_t width, FieldAlignment fa, unicode_char_t pad, bool truncate)
    {
        if (src.length() > width && truncate)
            return dst.append(src.substr(0, width));
        if (src.length() >= width)
            return dst.append(src);
        const size_t diff = width - src.length();
        if (fa == FA_RIGHT)
            dst.append(diff, pad);
        else if (fa == FA_CENTER)
            dst.append(diff / 2, pad);
        dst.append(src);
        if (fa == FA_LEFT)
            dst.append(diff, pad);
        else if (fa == FA_CENTER)
            dst.append(diff - diff / 2, pad);
        return dst;
    }

    String &appendStringField(String &dst, const NarrowString &src, size_t width, FieldAlignment fa, unicode_char_t pad, bool truncate)
    {
        return appendStringField(dst, narrowToWide(src), width, fa, pad, truncate);
    }
}
