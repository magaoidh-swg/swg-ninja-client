#include "Log.h"

#include <cstdarg>
#include <cstdio>
#include <mutex>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace
{
    FILE *s_file = nullptr;
    std::string s_path;
    bool s_echo = false;
    FILE *s_echoFile = nullptr;
    DWORD s_startTick = 0;
    std::mutex s_lock;
}

bool Log::install(const std::string &filePath)
{
    std::lock_guard<std::mutex> g(s_lock);
    if (s_file)
    {
        fclose(s_file);
        s_file = nullptr;
    }
    s_path = filePath;
    s_startTick = GetTickCount();
    // truncate, then write in append mode: every line goes to the current end of the file, so lines another handle appends meanwhile (CrashCapture:
    // crash report, exit trace, filter re-assertion) are never overwritten by the next Log::write (a "w" stream writes at its own offset)
    s_file = fopen(filePath.c_str(), "w");
    if (s_file)
    {
        fclose(s_file);
        s_file = fopen(filePath.c_str(), "a");
    }
    return s_file != nullptr;
}

void Log::remove()
{
    std::lock_guard<std::mutex> g(s_lock);
    if (s_file)
    {
        fclose(s_file);
        s_file = nullptr;
    }
}

void Log::setEchoToStderr(bool enable) { s_echo = enable; }
void Log::setEchoFile(FILE *file)
{
    s_echoFile = file;
    s_echo = file != nullptr;
}
const std::string &Log::path() { return s_path; }

void Log::write(const char *format, ...)
{
    char body[2048];
    va_list ap;
    va_start(ap, format);
    _vsnprintf(body, sizeof(body) - 1, format, ap);
    va_end(ap);
    body[sizeof(body) - 1] = 0;

    char line[2176];
    _snprintf(line, sizeof(line) - 2, "[%8lu] %s\n", (unsigned long)(GetTickCount() - s_startTick), body);
    line[sizeof(line) - 2] = 0;

    std::lock_guard<std::mutex> g(s_lock);
    if (s_file)
    {
        fputs(line, s_file);
        fflush(s_file);
    }
    if (s_echo) fputs(line, s_echoFile ? s_echoFile : stderr);
    OutputDebugStringA(line);
}
