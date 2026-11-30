// AutomatedRunErrorReporting.cpp -- see AutomatedRunErrorReporting.h (not part of the original client).
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "AutomatedRunErrorReporting.h"
#include "Log.h"

#include <crtdbg.h>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <initializer_list>
#include <stdint.h>

namespace
{
    void __cdecl invalidParameter(wchar_t const *expression, wchar_t const *function, wchar_t const *file, unsigned int line, uintptr_t)
    {
        fwprintf(stderr, L"SwgClient_r: CRT invalid parameter: %ls in %ls (%ls:%u)\n",
            expression ? expression : L"?", function ? function : L"?", file ? file : L"?", line);
        std::fflush(stderr);
        Log::write("FATAL: CRT invalid parameter (details on stderr)");
        std::_Exit(3);
    }
}

void AutomatedRunErrorReporting::install()
{
    ::SetErrorMode(::GetErrorMode() | SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    _set_invalid_parameter_handler(invalidParameter);
#ifdef _DEBUG
    // Debug CRT reports (assertions, STL checks, /RTC failures): stderr and the debugger instead of the dialog
    for (int type : {_CRT_WARN, _CRT_ERROR, _CRT_ASSERT})
    {
        _CrtSetReportMode(type, _CRTDBG_MODE_FILE | _CRTDBG_MODE_DEBUG);
        _CrtSetReportFile(type, _CRTDBG_FILE_STDERR);
    }
#endif
}
