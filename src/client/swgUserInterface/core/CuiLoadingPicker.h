// CuiLoadingPicker.h -- chooses what the full screen loading page shows for the planet being loaded: a row of datatables/loading/<planet>.iff (or general.iff).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CORE_CUILOADINGPICKER_H
#define SWG_CLIENT_SWGUSERINTERFACE_CORE_CUILOADINGPICKER_H

#include "StringId.h"

#include <string>

namespace CuiLoadingPicker
{
    // picks a row for CuiLoadingManager::getPlanetName.  Two Random::random values are drawn in this order: the first decides the fallback to the "general"
    // table (a space scene, "tutorial" and "simple" aside: an empty planet name or a value divisible by 3 uses "general" and sets the generic loading data flag), the
    // second the row (value % number of rows).  Column 0 -> title, 1 -> screenshot, 2 -> description.  False (outputs cleared) when the table cannot be opened or has no row.
    bool pick(StringId &title, StringId &description, std::string &screenshot);

    // the table the picker reads for a planet name and a first random value (the part of the decision that does not depend on the table): "datatables/loading/<name>.iff",
    // `generic` reports the fallback
    std::string getTableName(const std::string &planetName, int firstRandom, bool &generic);

    // initially true: the process has not shown its first loading screen yet
    bool isFirstLoadingScreenPending();
    void clearFirstLoadingScreenPending();
    void resetForTesting();
}

#endif
