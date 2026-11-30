// SwgCuiLoginUtil.h -- small helpers shared by the SwgCui login screens: the UIString <-> Unicode::String conversion (the UI library's strings are
// std::u16string, the shared library's are std::basic_string<unsigned short>; the original has one string type), the "ui" string table lookup the screens use
// (StringId(table "ui", text), StringId::localize) and the page-path message helpers.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_LOGIN_SWGCUILOGINUTIL_H
#define SWG_CLIENT_SWGUSERINTERFACE_LOGIN_SWGCUILOGINUTIL_H

#include "LocalizationManager.h"
#include "StringId.h"
#include "UIString.h"
#include "Unicode.h"
#include "UnicodeUtils.h"

#include <string>

namespace SwgCuiLoginUtil
{
    inline UIString toUIString(const Unicode::String &s) { return UIString(s.begin(), s.end()); }
    inline Unicode::String toUnicodeString(const UIString &s) { return Unicode::String(s.begin(), s.end()); }
    inline UIString narrowToUI(const std::string &s) { return UIString(s.begin(), s.end()); }

    // the narrow text of a UI string (Unicode::wideToNarrow: characters above 255 become '?')
    inline std::string uiToNarrow(const UIString &s) { return Unicode::wideToNarrow(toUnicodeString(s)); }

    // StringId("ui", id).localize().  Without an installed LocalizationManager (tests, early start-up) the id itself comes back so that the screens still work.
    inline Unicode::String uiText(const char *id)
    {
        if (!LocalizationManager::isInstalled())
            return Unicode::narrowToWide(std::string(id));
        return StringId("ui", id).localize();
    }
    inline UIString uiTextUI(const char *id) { return toUIString(uiText(id)); }
}

#endif
