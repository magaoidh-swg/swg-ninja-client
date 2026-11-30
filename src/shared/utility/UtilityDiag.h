// UtilityDiag.h -- diagnostics entry points of the data-table / slot / customization / game-data packages.
//
#ifndef SWG_SHARED_UTILITY_UTILITYDIAG_H
#define SWG_SHARED_UTILITY_UTILITYDIAG_H

#include "Fatal.h"

#include <string>
#include <vector>

namespace UtilityDiag
{
    typedef FatalException FatalError;

    template <class... Args>
    void warning(const char *format, Args... args)
    {
        ::Warning(format, args...);
    }

    template <class... Args>
    [[noreturn]] void fatal(const char *format, Args... args)
    {
        ::Fatal(format, args...);
        throw FatalException(std::string("Fatal returned (fatal hook installed): ") + (format ? format : ""));
    }

    // Flag an unreconstructed code path: reports "UNIMPLEMENTED: ..." (never silently succeeds).
    void unimplemented(const char *what);

    // test support
    void setRecording(bool enable);                  // also clears the recorded lists
    const std::vector<std::string> &recordedWarnings();
    const std::vector<std::string> &recordedUnimplemented();
    unsigned warningCount();                         // FoundationDebug::getWarningCount()
    void resetRecorded();
}

#endif
