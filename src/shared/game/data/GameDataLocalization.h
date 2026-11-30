// GameDataLocalization.h -- the seam between the sharedGame data managers and the localization system.
//
// The original resolves a StringId (table, name) to a Unicode::String through LocalizationManager (SetupSharedGame::install
// builds it; localize takes the StringId made from (table, name)). That system lives in
// another library. Managers that need a localized text (GameLanguageManager at install time) call GameDataLocalization::localize();
// SetupSharedGame::install registers the StringId based localizer when it installs LocalizationManager. Until a localizer is
// registered that call logs UNIMPLEMENTED and yields an empty string -- it never invents text.
#ifndef SWG_SHARED_GAME_DATA_GAMEDATALOCALIZATION_H
#define SWG_SHARED_GAME_DATA_GAMEDATALOCALIZATION_H

#include "GameDataText.h"
#include <string>

namespace GameDataLocalization
{
    typedef bool (*LocalizeFunc)(const std::string &table, const std::string &name, GameDataUnicodeString &out);

    void setLocalizer(LocalizeFunc function);          // nullptr clears
    // StringId(table, name).localize(); returns false (and leaves `out` empty) if no localizer is registered or it fails
    bool localize(const std::string &table, const std::string &name, GameDataUnicodeString &out);
    unsigned getUnimplementedCallCount();               // how many times localize() was called without a localizer
}

#endif
