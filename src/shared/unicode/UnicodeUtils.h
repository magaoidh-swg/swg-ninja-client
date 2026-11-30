// UnicodeUtils.h -- conversion, case, trimming and tokenizing helpers of the sharedUnicode library.
//
//   toLower(NarrowString)  (per-byte CRT tolower)
//   toUpper(NarrowString)  (per-byte CRT toupper)
//   toLower(String)  (ASCII A-Z only)
//   toUpper(String)  (ASCII a-z only)
//   getFirstToken(String...)
//   getFirstToken(NarrowString...)
//   tokenize(String, vector<String>, delimiters, separators)
//   toInt(String)
//   isUnicode(String)
//   appendStringField(String&, src, width, fa, pad, truncate)  (fa LEFT 0 / RIGHT 1 / CENTER 2)
//   getTrim(String, white)  (instantiation used by tokenize; all-whitespace input is returned unchanged)
//   utf8ToWide(UTF8String&, String&), utf8ToWide(UTF8String)  (both: UTF8ToUnicode(c_str()) -- stops at a NUL)
//   wideToUTF8(String, UTF8String&), wideToUTF8(String), wideToNarrow(String), narrowToWide(NarrowString)
//   Archive get/put of Unicode::String (see src/shared/network/archive/Archive.h)
//   Other helpers: trim, skipWhitespace, getNthToken, toFloat,
//             toBool, intToWide, utf8Size, truncateToUTF8Size, appendStringField(String, NarrowString), caseInsensitiveCompare
#ifndef SWG_SHARED_UNICODE_UNICODEUTILS_H
#define SWG_SHARED_UNICODE_UNICODEUTILS_H

#include "Unicode.h"
#include "utf8.h"

#include <cstddef>
#include <string>
#include <vector>

namespace Unicode
{
    typedef std::string UTF8String;
    typedef std::vector<Unicode::String> UnicodeStringVector;
    typedef std::vector<Unicode::NarrowString> UnicodeNarrowStringVector;

    // ---- conversions (the instantiations listed above; the const char * / output-reference forms are inline in the original) ---------------------------------------------------------------
    String narrowToWide(const char *nstr);
    String narrowToWide(const NarrowString &nstr);
    String &narrowToWide(const NarrowString &nstr, String &str);
    String &narrowToWide(const char *nstr, String &str);
    // wide -> narrow: each unit is truncated to 8 bits.
    NarrowString wideToNarrow(const String &nstr);
    NarrowString &wideToNarrow(const String &nstr, NarrowString &str);
    String utf8ToWide(const UTF8String &nstr);
    String &utf8ToWide(const UTF8String &nstr, String &str);
    UTF8String wideToUTF8(const String &nstr);
    UTF8String &wideToUTF8(const String &nstr, UTF8String &str);

    // ---- verified ---------------------------------------------------------------------------------------------------
    NarrowString toLower(const NarrowString &nstr);
    NarrowString toUpper(const NarrowString &nstr);
    String toLower(const String &nstr);
    String toUpper(const String &nstr);

    bool getFirstToken(const String &str, size_t pos, size_t &endpos, String &token, const unicode_char_t *sepChars = whitespace);
    bool getFirstToken(const NarrowString &str, size_t pos, size_t &endpos, NarrowString &token, const char *sepChars = ascii_whitespace);
    bool getNthToken(const String &str, size_t n, size_t &pos, size_t &endpos, String &token, const unicode_char_t *sepChars = whitespace);
    bool getNthToken(const NarrowString &str, size_t n, size_t &pos, size_t &endpos, NarrowString &token, const char *sepChars = ascii_whitespace);

    bool tokenize(const String &theStr, UnicodeStringVector &result, const String *delimiters = nullptr, const String *separators = nullptr);
    bool tokenize(const String &theStr, UnicodeStringVector &result, size_t tokenPos, size_t &whichToken, size_t &token_start, size_t &token_end,
                  const String *delimiters = nullptr, const String *separators = nullptr);

    int toInt(const String &str);
    float toFloat(const String &str);
    bool toBool(const String &str);
    bool isUnicode(const String &theStr);
    String intToWide(int value);
    void intToWide(int value, String &str);

    const String getTrim(const String &str, const unicode_char_t *white = whitespace);
    String &trim(String &str, const unicode_char_t *white = whitespace);
    const NarrowString getTrim(const NarrowString &str, const char *white = ascii_whitespace);  // located and diff-tested by shared-game-data
    NarrowString &trim(NarrowString &str, const char *white = ascii_whitespace);
    size_t skipWhitespace(const String &str, size_t pos, const unicode_char_t *white = whitespace);
    size_t skipWhitespace(const NarrowString &str, size_t pos, const char *white = ascii_whitespace);

    unsigned int utf8Size(const String &str);
    unsigned short utf8CharSize(unicode_char_t value);
    void truncateToUTF8Size(String &str, unsigned int size);

    enum FieldAlignment { FA_LEFT, FA_RIGHT, FA_CENTER };
    String &appendStringField(String &dst, const String &src, size_t width, FieldAlignment fa = FA_LEFT, unicode_char_t pad = ' ', bool truncate = false);
    String &appendStringField(String &dst, const NarrowString &src, size_t width, FieldAlignment fa = FA_LEFT, unicode_char_t pad = ' ', bool truncate = false);

    // ASCII-only tolower on a wide character.
    inline unicode_char_t toLowerWideChar(unicode_char_t c) { return (c > 0x40 && c < 0x5b) ? static_cast<unicode_char_t>(c + 0x20) : c; }
    // ASCII-only toupper on a wide character.
    inline unicode_char_t toUpperWideChar(unicode_char_t c) { return (c > 0x60 && c < 0x7b) ? static_cast<unicode_char_t>(c - 0x20) : c; }

    template <typename T> bool isWhitespace(T c) { return c == ' ' || c == '\n' || c == '\r' || c == '\t'; }
}

#endif
