// UIString.h -- UI library string types and the unicode "seam" helpers the UI library calls in sharedUnicode.
//
//   UIString        = Unicode::String   (STLport basic_string<unsigned short>)      -> std::basic_string<char16_t> here
//   UINarrowString  = Unicode::NarrowString (std::string)
//
// SEAM: the original calls sharedUnicode helpers (narrowToWide, wideToNarrow, tokenize
// trim, ...) that belong to the shared-messaging-localization package. Only the minimal subset the UI library needs is implemented
// here, in namespace UIUnicode; replace with the shared implementation once that package lands.
#ifndef SWG_CLIENT_UI_UISTRING_H
#define SWG_CLIENT_UI_UISTRING_H

#include <string>
#include <vector>

typedef char16_t UIChar;
typedef std::basic_string<UIChar> UIString;
typedef std::string UINarrowString;

namespace UIUnicode
{
    // UIUtils helper: each byte is zero-extended (the source bytes are read as unsigned char).
    UIString narrowToWide(const char *s);
    UIString narrowToWide(const UINarrowString &s);
    // family: the low byte of every code unit is kept (no UTF-8 conversion).
    UINarrowString wideToNarrow(const UIString &s);
    // _wcsicmp as linked into the client, C locale: ASCII case folding only. Returns <0, 0, >0.
    int icmp(const UIString &a, const UIString &b);
    // sharedUnicode whitespace set " \n\r\t" (string).
    bool isWhitespace(UIChar c);
    // sharedUnicode tokenize with the default (whitespace) delimiter set, as called by UIUtils::ParseLongVector.
    void tokenize(const UIString &s, std::vector<UIString> &out);
    void trim(UIString &s);   // strips leading/trailing whitespace (sharedUnicode trim)
}

// CRT ctype as linked into the client for the "C" locale (isspace/isdigit/isxdigit/isalnum, table lookups).
// Values >= 256 index outside the CRT table in the original (undefined); the reconstruction returns false for them.
namespace UICType
{
    inline bool isSpace(unsigned c)  { return c == 32 || (c >= 9 && c <= 13); }
    inline bool isDigit(unsigned c)  { return c >= '0' && c <= '9'; }
    inline bool isXDigit(unsigned c) { return isDigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }
    inline bool isAlnum(unsigned c)  { return isDigit(c) || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
    inline unsigned toLower(unsigned c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }
}

#endif
