// ExceptionHandler.h -- the unhandled-exception filter that writes the automated crash dump (.txt report + .mdmp minidump).
#ifndef SWG_CRASHREPORT_EXCEPTIONHANDLER_H
#define SWG_CRASHREPORT_EXCEPTIONHANDLER_H

#include <ctime>

struct _EXCEPTION_POINTERS;

class ExceptionHandler
{
public:
    // replaceable services (null = the real thing); used by tests
    struct Platform
    {
        void (*outputDebugString)(char const *text) = nullptr;                                             // OutputDebugStringA
        void (*getLocalTime)(struct tm *out) = nullptr;                                                    // time + localtime
        bool (*writeMiniDump)(char const *fileName, _EXCEPTION_POINTERS *exceptionPointers) = nullptr;     // DebugHelp::writeMiniDump
        char const *(*getFatalText)() = nullptr;                                                           // the Fatal buffer
        char const *(*getProgramName)() = nullptr;                                                         // not in the original: Os::getShortProgramName (null = the real one)
    };

    static void setWriteMiniDumps(bool enabled);
    static bool getWriteMiniDumps();
    static void setPlatform(Platform const *platform);
    static bool isFatalDeclared();
    static void reset();                                                                         // test isolation

    // Additions (not in the original): the same reports without the Fatal tail, into a chosen directory
    static void setOutputDirectory(char const *directory);                                       // "" = current directory (the original)
    static bool writeReports(_EXCEPTION_POINTERS *exceptionPointers);                            // up to the Fatal call; true when a file was written
    static char const *getLastTextFileName();                                                    // full path of the last .txt ("" = none)
    static char const *getLastMiniDumpFileName();                                                // full path of the last .mdmp ("" = none)

    // the registered filter (SetUnhandledExceptionFilter); always returns 0 (EXCEPTION_CONTINUE_SEARCH)
    static long __stdcall handle(_EXCEPTION_POINTERS *exceptionPointers);
};

#endif
