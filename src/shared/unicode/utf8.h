// utf8.h -- UTF-8 <-> UTF-16 helpers of the sharedUnicode library (UTF8_* / UTF16_* functions, UTF8ToUnicode).
//
#ifndef SWG_SHARED_UNICODE_UTF8_H
#define SWG_SHARED_UNICODE_UTF8_H

#include "Unicode.h"

namespace Unicode
{
    typedef Unicode::unicode_char_t UTF16;   // char16_t (see Unicode.h)

    int UTF8_charSize(const char *ptr);
    int UTF8_convertCharToUTF16(const char *ptr, UTF16 *ret);
    int UTF8_convertToUTF16(const char *ptr, UTF16 *ret, int limit);
    int UTF16_convertCharToUTF8(UTF16 char16, char *ret, int limit);
    int UTF16_convertToUTF8(const UTF16 *ptr, char *ret, int limit);
    Unicode::String UTF8ToUnicode(const char *source);
}

#endif
