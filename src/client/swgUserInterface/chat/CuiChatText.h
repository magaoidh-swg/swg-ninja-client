// CuiChatText.h -- the character helpers the chat text code uses, with the semantics of the MSVC 6 CRT routines the original calls.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CHAT_CUICHATTEXT_H
#define SWG_CLIENT_SWGUSERINTERFACE_CHAT_CUICHATTEXT_H

#include "Unicode.h"

namespace CuiChatText
{
    inline unsigned int crtToUpper(unsigned int c) { return (c > 0x60 && static_cast<int>(c) < 0x7b) ? c - 0x20 : c; }
    inline unsigned int crtToWUpper(unsigned int c) { return (static_cast<unsigned short>(c) > 0x60 && static_cast<unsigned short>(c) < 0x7b) ? c + 0xffe0u : c; }
    inline unsigned int crtToLower(unsigned int c) { return (c > 0x40 && static_cast<int>(c) < 0x5b) ? c + 0x20 : c; }
    // the CRT's isalnum-class test with the mask 0x107 (alpha | digit | upper | lower | ...): ASCII letters and digits in the "C" locale
    inline bool crtIsAlnum(unsigned int c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

    // compares `length` characters of a and b starting at `pos` with tolower; false when pos or pos + length lies outside either string
    bool caseInsensitiveCompare(const Unicode::String &a, const Unicode::String &b, unsigned int pos, unsigned int length);
}

#endif
