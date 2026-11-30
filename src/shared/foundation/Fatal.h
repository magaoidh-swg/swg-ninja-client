// Fatal.h -- Fatal / Warning / WarningStrictFatal free functions and their reporting hooks.
#ifndef SWG_FOUNDATION_FATAL_H
#define SWG_FOUNDATION_FATAL_H

#include <cstdarg>
#include <cstddef>
#include <stdexcept>
#include <string>

void Fatal(char const *format, ...);
void Warning(char const *format, ...);
void WarningStrictFatal(char const *format, ...);

// Thrown by Fatal when the throw-on-fatal flag is set. The original throws a plain
// character-buffer object (type info); a std::runtime_error carries the same text.
class FatalException : public std::runtime_error
{
public:
    explicit FatalException(const std::string &text) : std::runtime_error(text) {}
};

namespace FoundationDebug
{
    // Report flags observed in the original: Fatal uses 0xb, Warning uses 7, informational reports use 2.
    enum ReportFlags { RF_log = 2, RF_warning = 7, RF_fatal = 0xb };

    typedef void (*ReportSink)(int flags, const char *text);
    typedef void (*FatalHook)(const char *text);

    void setReportSink(ReportSink sink);      // nullptr -> default sink (Log::write)
    void report(int flags, const char *text); // the Report::printf equivalent
    void reportf(int flags, const char *format, ...);

    // nullptr -> default behaviour (throw FatalException if throw-on-fatal, else abort).
    // If a hook is installed Fatal() calls it after reporting and then RETURNS.
    void setFatalHook(FatalHook hook);
    void setThrowOnFatal(bool enable);
    int  getWarningCount();
    void resetWarningCount();
    void setStrict(bool enable);              // WarningStrictFatal escalates to Fatal when set
    bool getStrict();
    void setCallStackDepths(int fatalDepth, int warningDepth); // ConfigSharedFoundation values; accepted but unused
    // appends text to the fatal preamble (Setup writes "<program>: <version>\n" there).
    void appendFatalPreamble(const char *text);
    const char *getFatalPreamble();
    void clearFatalPreamble();

    // pure part: formats "unknown location : <prefix> <crc(format) %08x>: <message>\n" into a std::string
    // truncating at bufferSize-1 with the "+\n" overflow marker the original writes.
    std::string formatMessage(const char *prefix, size_t bufferSize, const char *format, va_list args);
}

#endif
