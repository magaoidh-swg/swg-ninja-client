// GameDataText.h -- narrow-string helpers shared by the sharedGame/sharedSkillSystem data loaders.
//
#ifndef SWG_SHARED_SKILLSYSTEM_GAMEDATATEXT_H
#define SWG_SHARED_SKILLSYSTEM_GAMEDATATEXT_H

#include "UnicodeUtils.h"

#include <cstddef>
#include <string>
#include <type_traits>
#include <vector>

// Unicode::String of the original (STLport basic_string<unsigned short>, UTF-16 code units); identical to Unicode::String since
typedef std::u16string GameDataUnicodeString;
static_assert(std::is_same<GameDataUnicodeString, Unicode::String>::value, "GameDataUnicodeString must be Unicode::String");

namespace GameDataText
{
    // Unicode::getFirstToken, narrow
    inline bool getFirstToken(const std::string &s, std::size_t pos, std::size_t &endpos, std::string &token, const char *delimiters)
    {
        return Unicode::getFirstToken(s, pos, endpos, token, delimiters);
    }

    // The loop shared by all list columns (e.g. lines "while (getFirstToken(...)) { push_back; if (endpos == -1) break; pos = endpos + 1; }")
    inline void tokenizeList(const std::string &cell, std::vector<std::string> &out, const char *delimiters = ",")
    {
        out.clear();
        std::size_t pos = 0, endpos = 0;
        std::string token;
        while (getFirstToken(cell, pos, endpos, token, delimiters))
        {
            out.push_back(token);
            if (endpos == std::string::npos)
                break;
            pos = endpos + 1;
        }
    }

    // Quirk of the original (found by the differential test): a string made only of whitespace has no first non-whitespace
    // character, the function then skips the substring step and returns the input UNCHANGED ("   " stays "   "); "" stays "".
    inline std::string trim(const std::string &s, const char *whitespace = " \n\r\t")
    {
        return Unicode::getTrim(s, whitespace);
    }

    // Unicode::wideToNarrow: every code unit is narrowed with a plain cast (std::transform); narrowToWide is the inverse widening
    inline std::string wideToNarrow(const GameDataUnicodeString &s)
    {
        std::string r;
        r.reserve(s.size());
        for (std::size_t i = 0; i < s.size(); ++i)
            r.push_back(static_cast<char>(s[i]));
        return r;
    }
    inline GameDataUnicodeString narrowToWide(const std::string &s)
    {
        GameDataUnicodeString r;
        r.reserve(s.size());
        for (std::size_t i = 0; i < s.size(); ++i)
            r.push_back(static_cast<char16_t>(static_cast<unsigned char>(s[i])));
        return r;
    }
    // narrow Unicode::toUpper, CRT toupper in the C locale
    inline std::string toUpper(const std::string &s)
    {
        return Unicode::toUpper(s);
    }

    // narrow Unicode::toLower, C locale
    inline std::string toLower(const std::string &s)
    {
        return Unicode::toLower(s);
    }
}

#endif
