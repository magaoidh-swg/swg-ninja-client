// Report.cpp -- see Report.h.
#include "Report.h"
#include "AutomatedDesktop.h"

#include "DebugFlags.h"
#include "FloatingPointUnit.h"
#include "Os.h"
#include "PerThreadData.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdio>
#include <cstring>

namespace
{
    Report::Callback ms_logCallback = nullptr;
    Report::Callback ms_warningCallback = nullptr;
    Report::Callback ms_fatalCallback = nullptr;
    bool             ms_logAllReports = false;
    int              ms_flags = 0;
    Report::Platform ms_platform = {};

    // a buffer of 8192 characters; _vsnprintf writes at most 8191 and the last character is set to 0
    const int kBufferSize = 8192;

    int getFlags()
    {
        // the per-thread flags live at PerThreadData+8 (the TLS lookup)
        PerThreadData *data = PerThreadData::getData();
        return data ? static_cast<int>(data->m_reserved) : ms_flags;
    }

    void doOutputDebugString(char const *text)
    {
        if (ms_platform.outputDebugString)
            ms_platform.outputDebugString(text);
        else
            OutputDebugStringA(text);
    }
    uint16_t doGetControlWord()
    {
        return ms_platform.getControlWord ? ms_platform.getControlWord() : FloatingPointUnit::getControlWord();
    }
    void doSetControlWord(uint16_t cw)
    {
        if (ms_platform.setControlWord)
            ms_platform.setControlWord(cw);
        else
            FloatingPointUnit::setHardwareControlWord(cw);
    }
    bool doIsMainThread()
    {
        return ms_platform.isMainThread ? ms_platform.isMainThread() : Os::isMainThread();
    }
    void doMessageBox(char const *text, char const *caption)
    {
        AutomatedDesktop::reportOrShow(AutomatedDesktop::isHeadless(),
            [text, caption]() {
                if (ms_platform.messageBox) ms_platform.messageBox(text, caption);
                else MessageBoxA(nullptr, text, caption, 0x30);
            },
            [text, caption]() { std::fprintf(stderr, "%s: %s\n", caption ? caption : "Report", text ? text : ""); });
    }
}

void Report::install()
{
    DebugFlags::registerFlag(ms_logAllReports, "SharedDebug", "logAllReports");
}

void Report::bindLogCallback(Callback callback) { ms_logCallback = callback; }
void Report::bindWarningCallback(Callback callback) { ms_warningCallback = callback; }
void Report::bindFatalCallback(Callback callback) { ms_fatalCallback = callback; }

void Report::setFlags(int flags)
{
    if (ms_logAllReports)
        flags |= RF_log;
    PerThreadData *data = PerThreadData::getData();
    if (!data)
        ms_flags = flags;
    else
        data->m_reserved = static_cast<uint32_t>(flags);
}

void Report::puts(char const *string)
{
    const unsigned flags = static_cast<unsigned>(getFlags());

    // fatal beats warning beats log: only the first matching callback is invoked
    Callback callback = nullptr;
    bool selected = false;
    if (flags & RF_fatal)
    {
        callback = ms_fatalCallback;
        selected = true;
    }
    else if (flags & RF_warning)
    {
        callback = ms_warningCallback;
        selected = true;
    }
    else if (flags & RF_log)
    {
        callback = ms_logCallback;
        selected = true;
    }
    if (selected && callback)
        callback(string);

    if (flags & RF_log)
    {
        const uint16_t controlWordBefore = doGetControlWord();
        doOutputDebugString(string);
        // fatal strings and dialog messages carry no newline: add it to the log
        if (flags & (RF_fatal | RF_dialog))
            doOutputDebugString("\n");
        // OutputDebugString under a debugger resets the x87 precision: restore it
        if (controlWordBefore != doGetControlWord())
            doSetControlWord(controlWordBefore);
    }

    if ((flags & RF_dialog) && doIsMainThread())
        doMessageBox(string, (flags & RF_fatal) ? "Fatal Report" : "Report");
}

void Report::vprintf(char const *format, va_list va)
{
    char buffer[kBufferSize];
    buffer[kBufferSize - 1] = '\0';
    _vsnprintf(buffer, kBufferSize - 1, format, va);
    // when the text filled the whole count the original overwrites the last two characters with "+\n"
    if (std::strlen(buffer) == static_cast<size_t>(kBufferSize - 1))
    {
        buffer[kBufferSize - 3] = '+';
        buffer[kBufferSize - 2] = '\n';
    }
    puts(buffer);
}

void Report::printf(char const *format, ...)
{
    va_list va;
    va_start(va, format);
    vprintf(format, va);
    va_end(va);
}

bool Report::getLogAllReports() { return ms_logAllReports; }
void Report::setLogAllReports(bool enabled) { ms_logAllReports = enabled; }
int  Report::getStaticFlags() { return ms_flags; }
void Report::setPlatform(Platform const *platform) { ms_platform = platform ? *platform : Platform(); }

void Report::reset()
{
    ms_logCallback = nullptr;
    ms_warningCallback = nullptr;
    ms_fatalCallback = nullptr;
    ms_logAllReports = false;
    ms_flags = 0;
    ms_platform = Platform();
}
