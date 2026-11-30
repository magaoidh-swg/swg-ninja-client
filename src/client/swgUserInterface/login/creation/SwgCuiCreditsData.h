// SwgCuiCreditsData.h -- the credits text of the "Credits" screen (SwgCuiCredits ..): datatables/player/credits.iff read into (column, text) lines.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CREATION_SWGCUICREDITSDATA_H
#define SWG_CLIENT_SWGUSERINTERFACE_LOGIN_CREATION_SWGCUICREDITSDATA_H

#include "Unicode.h"

#include <utility>
#include <vector>

namespace SwgCuiCreditsData
{
    typedef std::pair<int, Unicode::String> Line;        // 0x10 bytes in the binary: the column at +0, the text at +4
    typedef std::vector<Line> LineVector;

    extern const char *const cs_dataFileName;            // "datatables/player/credits.iff"
    enum { EmptyLineColumn = 7, ExpectedColumns = 6 };

    void load();                                         // clears first; a missing file / a table without six columns leaves the lines empty and warns
    void clear();
    const LineVector &getLines();
}

#endif
