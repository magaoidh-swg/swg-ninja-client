// SetupLog.cpp -- see SetupLog.h.
#include "SetupLog.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdarg>
#include <cstdio>

namespace SetupLog
{

void message(const char *format, ...)
{
    char buffer[1024];
    va_list args;
    va_start(args, format);
    _vsnprintf_s(buffer, sizeof(buffer), _TRUNCATE, format, args);
    va_end(args);
    OutputDebugStringA(buffer);
    OutputDebugStringA("\n");
    const HANDLE err = GetStdHandle(STD_ERROR_HANDLE);
    if (err != nullptr && err != INVALID_HANDLE_VALUE)
        std::fprintf(stderr, "%s\n", buffer);
}

void unimplemented(const char *what, const char *detail)
{
    message("SwgClientSetup UNIMPLEMENTED: %s (%s)", what, detail);
}

void invalidParameter(const char *where)
{
    message("SwgClientSetup: invalid parameter in %s (the original terminates through _invalid_parameter_noinfo)", where);
    TerminateProcess(GetCurrentProcess(), STATUS_INVALID_CRUNTIME_PARAMETER);
    for (;;)
        Sleep(INFINITE);
}

}
