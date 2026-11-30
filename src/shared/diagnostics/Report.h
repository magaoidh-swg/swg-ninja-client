// Report.h -- sharedDebug Report: the printf-style debug sink (REPORT / REPORT_LOG macros end up here).
#ifndef SWG_DIAGNOSTICS_REPORT_H
#define SWG_DIAGNOSTICS_REPORT_H

#include <cstdarg>
#include <cstdint>

class Report
{
public:
    enum
    {
        RF_print   = 0x01,
        RF_log     = 0x02,
        RF_warning = 0x04,
        RF_fatal   = 0x08,
        RF_console = 0x10,
        RF_dialog  = 0x20
    };

    typedef void (*Callback)(char const *string);

    // Replaceable platform services (tests / non-Windows hosts).  A null member means "use the real one".
    struct Platform
    {
        void (*outputDebugString)(char const *text);                 // OutputDebugStringA
        void (*messageBox)(char const *text, char const *caption);   // MessageBoxA(NULL, text, caption, 0x30)
        bool (*isMainThread)();                                      // Os::isMainThread
        uint16_t (*getControlWord)();                                // FloatingPointUnit::getControlWord
        void (*setControlWord)(uint16_t controlWord);                // FloatingPointUnit::setControlWord
    };

    static void install();
    static void bindLogCallback(Callback callback);
    static void bindWarningCallback(Callback callback);
    static void bindFatalCallback(Callback callback);
    static void setFlags(int flags);
    static void puts(char const *string);
    static void vprintf(char const *format, va_list va);
    static void printf(char const *format, ...);

    // reconstruction-only accessors / seams
    static bool getLogAllReports();
    static void setLogAllReports(bool enabled);
    static int  getStaticFlags();
    static void setPlatform(Platform const *platform);      // nullptr -> real services
    static void reset();                                    // clears callbacks, flags and logAllReports (test isolation)
};

#endif
