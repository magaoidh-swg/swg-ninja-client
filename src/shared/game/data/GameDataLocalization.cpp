#include "GameDataLocalization.h"
#include "UtilityDiag.h"

namespace
{
    GameDataLocalization::LocalizeFunc s_localizer = 0;
    unsigned s_unimplemented = 0;
}

void GameDataLocalization::setLocalizer(LocalizeFunc function) { s_localizer = function; }
unsigned GameDataLocalization::getUnimplementedCallCount() { return s_unimplemented; }

bool GameDataLocalization::localize(const std::string &table, const std::string &name, GameDataUnicodeString &out)
{
    out.clear();
    if (!s_localizer)
    {
        if (s_unimplemented++ == 0)
            UtilityDiag::unimplemented("StringId::localize (LocalizationManager, shared-messaging-localization package)");
        return false;
    }
    return s_localizer(table, name, out);
}
