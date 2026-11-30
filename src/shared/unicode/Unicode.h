// Unicode.h -- Unicode::String and the character-class constants of the sharedUnicode ("unicode") library.
//
#ifndef SWG_SHARED_UNICODE_UNICODE_H
#define SWG_SHARED_UNICODE_UNICODE_H

#include <string>

namespace Unicode
{
    typedef char16_t unicode_char_t;
    typedef std::basic_string<unicode_char_t, std::char_traits<unicode_char_t>, std::allocator<unicode_char_t> > String;
    typedef std::string NarrowString;

    const unicode_char_t whitespace[] = { ' ', '\n', '\r', '\t', 0 };
    const unicode_char_t endlines[] = { '\r', '\n', 0 };
    const char ascii_whitespace[] = { ' ', '\n', '\r', '\t', 0 };
    const char ascii_endlines[] = { '\r', '\n', 0 };
}

#endif
