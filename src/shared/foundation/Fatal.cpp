// Fatal.cpp -- see Fatal.h (Fatal, Warning, WarningStrictFatal
// bodies, formatter, small accessors).
#include "Fatal.h"
#include "Crc.h"
#include "Log.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>

namespace
{
    // locks critical section around the shared fatal buffer.
    std::recursive_mutex s_lock;
    FoundationDebug::ReportSink s_sink = nullptr;
    FoundationDebug::FatalHook s_hook = nullptr;
    bool s_throwOnFatal = false;
    bool s_strict = false;
    int  s_warningCount = 0;
    int  s_fatalDepth = 32;        // ConfigSharedFoundation::fatalCallStackDepth default
    int  s_warningDepth = -1;      // ConfigSharedFoundation::warningCallStackDepth default
    const size_t kFatalBufferSize = 32768;    // 0x8000 - strlen(preamble)
    const size_t kWarningBufferSize = 4096;   // 0x1000
    std::string s_preamble;

    void defaultSink(int, const char *text)
    {
        Log::write("%s", text);
    }
}

void FoundationDebug::setReportSink(ReportSink sink) { s_sink = sink; }

void FoundationDebug::report(int flags, const char *text)
{
    if (s_sink)
        s_sink(flags, text);
    else
        defaultSink(flags, text);
}

void FoundationDebug::reportf(int flags, const char *format, ...)
{
    char buffer[2048];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    buffer[sizeof(buffer) - 1] = '\0';
    report(flags, buffer);
}

void FoundationDebug::setFatalHook(FatalHook hook) { s_hook = hook; }
void FoundationDebug::setThrowOnFatal(bool enable) { s_throwOnFatal = enable; }
int  FoundationDebug::getWarningCount() { return s_warningCount; }
void FoundationDebug::resetWarningCount() { s_warningCount = 0; }
void FoundationDebug::setStrict(bool enable) { s_strict = enable; }
bool FoundationDebug::getStrict() { return s_strict; }

void FoundationDebug::setCallStackDepths(int fatalDepth, int warningDepth)
{
    s_fatalDepth = fatalDepth;
    s_warningDepth = warningDepth;
}

void FoundationDebug::appendFatalPreamble(const char *text)
{
    std::lock_guard<std::recursive_mutex> guard(s_lock);
    if (text)
        s_preamble += text;
    if (s_preamble.size() > kFatalBufferSize - 2)
        s_preamble.resize(kFatalBufferSize - 2);
}

const char *FoundationDebug::getFatalPreamble() { return s_preamble.c_str(); }
void FoundationDebug::clearFatalPreamble() { s_preamble.clear(); }

// The original writes into a caller buffer of `size` bytes: it places a NUL at size-1, writes the location
// prefix, vsnprintf's the message into the remainder, then a '\n' if there is room; when the buffer is exactly exhausted
// the last two characters become "+\n".
std::string FoundationDebug::formatMessage(const char *prefix, size_t bufferSize, const char *format, va_list args)
{
    char head[256];
    // "unknown location : %s %08x: " -- %08x is the raw CRC of the format string.
    snprintf(head, sizeof(head), "unknown location : %s %08x: ", prefix, (unsigned)Crc::calculate(format));
    std::string out = head;

    size_t capacity = bufferSize ? bufferSize - 1 : 0; // payload bytes available
    if (out.size() > capacity)
        out.resize(capacity);
    size_t remaining = capacity - out.size();

    std::string body(remaining + 1, '\0');
    int written = vsnprintf(&body[0], body.size(), format, args);
    size_t used = written < 0 ? remaining : ((size_t)written > remaining ? remaining : (size_t)written);
    out.append(body, 0, used);
    remaining -= used;

    if (remaining != 0)
    {
        out += '\n';
        --remaining;
    }
    // tail: buffer exactly exhausted (this includes "message + newline fill the last slot")
    if (remaining == 0 && out.size() >= 2)
    {
        out[out.size() - 2] = '+';
        out[out.size() - 1] = '\n';
    }
    return out;
}

namespace
{
    void fatalV(const char *format, va_list args)
    {
        std::string message;
        {
            std::lock_guard<std::recursive_mutex> guard(s_lock);
            size_t room = kFatalBufferSize > s_preamble.size() ? kFatalBufferSize - s_preamble.size() : 1;
            message = s_preamble + FoundationDebug::formatMessage("FATAL", room, format, args);
        }
        FoundationDebug::report(FoundationDebug::RF_fatal, message.c_str());

        if (s_hook)
        {
            s_hook(message.c_str());
            return;
        }
        if (s_throwOnFatal)
            throw FatalException(message);
        // The original executes int3 here (breakpoint -> unhandled exception filter); this implementation terminates.
        std::abort();
    }

    void warningV(const char *format, va_list args)
    {
        std::string message = FoundationDebug::formatMessage("WARNING", kWarningBufferSize, format, args);
        ++s_warningCount;
        FoundationDebug::report(FoundationDebug::RF_warning, message.c_str());
    }
}

void Fatal(char const *format, ...)
{
    va_list args;
    va_start(args, format);
    fatalV(format, args);
    va_end(args);
}

void Warning(char const *format, ...)
{
    va_list args;
    va_start(args, format);
    warningV(format, args);
    va_end(args);
}

void WarningStrictFatal(char const *format, ...)
{
    va_list args;
    va_start(args, format);
    if (s_strict)
        fatalV(format, args);
    else
        warningV(format, args);
    va_end(args);
}
