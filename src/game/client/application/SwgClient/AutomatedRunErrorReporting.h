// AutomatedRunErrorReporting.h -- not part of the original client. In the automated modes (--smoke, --world-replay, --space-flight,
// --crash-test) SwgClient runs under ctest or a script, where a modal Debug CRT dialog ("Debug Assertion Failed!" with
// Abort/Retry/Ignore, "vector subscript out of range", /RTC failures) or a Windows error box would block the run until a
// click or the timeout. install() sends those reports to stderr (and the client log) instead and ends the process on an
// invalid parameter, the same handling as tests/common/NoErrorDialogs.cpp. Normal interactive runs never call it and keep
// the default CRT behaviour.
#ifndef SWG_SWGCLIENT_AUTOMATEDRUNERRORREPORTING_H
#define SWG_SWGCLIENT_AUTOMATEDRUNERRORREPORTING_H

namespace AutomatedRunErrorReporting
{
    void install();
}

#endif
