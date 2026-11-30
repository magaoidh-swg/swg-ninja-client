// CuiTextUtils.h -- the few-line text helpers the screens (mediators) and their hosts share: emptying a UIText and the conversions into the string types of the
// UI library (UIString) and of the shared unicode library (Unicode::String).  Each of them used to be redefined in the anonymous namespace of every file that
// needed it; a file now names the ones it uses with a using-declaration (using CuiTextUtils::clearText;).
#ifndef SWG_CLIENT_USERINTERFACE_CUITEXTUTILS_H
#define SWG_CLIENT_USERINTERFACE_CUITEXTUTILS_H

#include "UIString.h"
#include "UIText.h"
#include "Unicode.h"
#include "UnicodeUtils.h"

#include <string>

namespace CuiTextUtils
{
    // UIText::Clear: a pre-localized text is emptied through SetLocalText, any other through SetText
    inline void clearText(UIText &text)
    {
        if (text.GetFlags() & UIText::F_PreLocalized)
            text.SetLocalText(UIString());
        else
            text.SetText(UIString());
    }

    // A Unicode::String handed to the UI library.  The two string types are the same type in this reconstruction (see Unicode.h), so this is a plain copy.
    inline UIString toUi(const Unicode::String &text) { return UIString(text.begin(), text.end()); }

    // A narrow string as a UIString, every char converted on its own by the string's iterator constructor.  For ASCII text the result equals narrowToUi's;
    // a char outside ASCII is converted as a plain char here (sign-extended where char is signed), whereas narrowToUi reads it as an unsigned byte.
    inline UIString widenChars(const std::string &s) { return UIString(s.begin(), s.end()); }

    // A narrow C string as a UIString through the UI library's own converter (UIUnicode::narrowToWide: each byte is zero-extended).
    inline UIString narrowToUi(const char *s) { return UIUnicode::narrowToWide(s); }

    // A narrow C string as a Unicode::String through the shared unicode library (Unicode::narrowToWide).
    inline Unicode::String wide(const char *s) { return Unicode::narrowToWide(s); }
}

#endif
