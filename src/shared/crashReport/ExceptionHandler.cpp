// ExceptionHandler.cpp -- see ExceptionHandler.h for the report layout.
#include "ExceptionHandler.h"

#include "ApplicationVersion.h"
#include "CrashReportInformation.h"
#include "DebugHelp.h"
#include "Fatal.h"
#include "Os.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdio>
#include <cstring>

namespace
{
    bool ms_writeMiniDumps;
    bool ms_inHandler;
    bool ms_generating;
    bool ms_fatalDeclared;
    char ms_exceptionText[128];
    char ms_fileName[128];
    char ms_directory[512];              // not in the original: output directory of the report files, empty = current directory
    char ms_lastTextPath[512];           // not in the original: full path of the last .txt report written
    char ms_lastDumpPath[512];           // not in the original: full path of the last .mdmp written
    ExceptionHandler::Platform ms_platform = { 0, 0, 0, 0, 0 };

    void outputDebugString(char const *text)
    {
        if (ms_platform.outputDebugString)
            ms_platform.outputDebugString(text);
        else
            OutputDebugStringA(text);
    }

    void getLocalTime(struct tm *out)
    {
        if (ms_platform.getLocalTime)
        {
            ms_platform.getLocalTime(out);
            return;
        }
        time_t const now = time(0);
        localtime_s(out, &now);
    }

    bool writeMiniDump(char const *fileName, _EXCEPTION_POINTERS *exceptionPointers)
    {
        if (ms_platform.writeMiniDump)
            return ms_platform.writeMiniDump(fileName, exceptionPointers);
        return DebugHelp::writeMiniDump(fileName, exceptionPointers);
    }

    char const *getFatalText()
    {
        if (ms_platform.getFatalText)
            return ms_platform.getFatalText();
        return FoundationDebug::getFatalPreamble();
    }

    char const *getProgramName()
    {
        if (ms_platform.getProgramName)
            return ms_platform.getProgramName();
        return Os::getShortProgramName();
    }

    void write(HANDLE file, char const *text)
    {
        DWORD written;
        WriteFile(file, text, static_cast<DWORD>(std::strlen(text)), &written, 0);
    }

    // "<directory>\<name>" (the original passes the bare name, i.e. the current directory)
    void makePath(char *out, size_t size, char const *name)
    {
        if (ms_directory[0])
            std::snprintf(out, size, "%s\\%s", ms_directory, name);
        else
            std::snprintf(out, size, "%s", name);
    }

    // Formats "Exception %08x(%d)=code %08x=addr\n" into the exception text buffer and passes it to OutputDebugString; returns the exception code
    DWORD formatExceptionText(_EXCEPTION_POINTERS *exceptionPointers)
    {
        DWORD const code = exceptionPointers->ExceptionRecord->ExceptionCode;
        void *const address = exceptionPointers->ExceptionRecord->ExceptionAddress;
        std::snprintf(ms_exceptionText, sizeof(ms_exceptionText), "Exception %08x(%d)=code %08x=addr\n", static_cast<unsigned>(code), static_cast<int>(code),
                      static_cast<unsigned>(reinterpret_cast<uintptr_t>(address)));
        outputDebugString(ms_exceptionText);
        return code;
    }

    // the "if (writeMiniDumps && !generating)" block
    void generateReports(_EXCEPTION_POINTERS *exceptionPointers, DWORD code)
    {
        if (!ms_writeMiniDumps || ms_generating)
            return;
        ms_generating = true;

        struct tm local;
        getLocalTime(&local);
        long long timeStamp = static_cast<long long>(local.tm_year) + 1900;
        timeStamp = timeStamp * 100 + (local.tm_mon + 1);
        timeStamp = timeStamp * 100 + local.tm_mday;
        timeStamp = timeStamp * 100 + local.tm_hour;
        timeStamp = timeStamp * 100 + local.tm_min;
        timeStamp = timeStamp * 100 + local.tm_sec;

        char const *const programName = getProgramName();
        char const *const version = ApplicationVersion::getInternalVersion();

        std::snprintf(ms_fileName, sizeof(ms_fileName), "%s-%s-%I64d.txt", programName, version, timeStamp);
        makePath(ms_lastTextPath, sizeof(ms_lastTextPath), ms_fileName);
        HANDLE const file = CreateFileA(ms_lastTextPath, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_ARCHIVE, 0);
        if (file != INVALID_HANDLE_VALUE)
        {
            write(file, "automated crash dump from ");
            write(file, programName);
            write(file, " ");
            write(file, version);
            write(file, "\n\n\n");
            write(file, code == EXCEPTION_BREAKPOINT ? getFatalText() : ms_exceptionText);
            write(file, "\n\n");
            int index = 0;
            char const *line;
            do
            {
                line = CrashReportInformation::get(index);
                if (line && *line)
                    write(file, line);
                ++index;
            } while (line);
            CloseHandle(file);
        }
        else
            ms_lastTextPath[0] = 0;

        std::snprintf(ms_fileName, sizeof(ms_fileName), "%s-%s-%I64d.mdmp", programName, version, timeStamp);
        makePath(ms_lastDumpPath, sizeof(ms_lastDumpPath), ms_fileName);
        outputDebugString("Generating minidump ");
        outputDebugString(ms_lastDumpPath);
        outputDebugString("\n");
        if (!writeMiniDump(ms_lastDumpPath, exceptionPointers))
            ms_lastDumpPath[0] = 0;
    }
}

void ExceptionHandler::setWriteMiniDumps(bool enabled) { ms_writeMiniDumps = enabled; }
bool ExceptionHandler::getWriteMiniDumps() { return ms_writeMiniDumps; }
void ExceptionHandler::setPlatform(Platform const *platform) { ms_platform = platform ? *platform : Platform{ 0, 0, 0, 0, 0 }; }
bool ExceptionHandler::isFatalDeclared() { return ms_fatalDeclared; }
void ExceptionHandler::setOutputDirectory(char const *directory) { std::snprintf(ms_directory, sizeof(ms_directory), "%s", directory ? directory : ""); }
char const *ExceptionHandler::getLastTextFileName() { return ms_lastTextPath; }
char const *ExceptionHandler::getLastMiniDumpFileName() { return ms_lastDumpPath; }

void ExceptionHandler::reset()
{
    ms_writeMiniDumps = false;
    ms_inHandler = false;
    ms_generating = false;
    ms_fatalDeclared = false;
    ms_directory[0] = 0;
    ms_lastTextPath[0] = 0;
    ms_lastDumpPath[0] = 0;
    ms_platform = Platform{ 0, 0, 0, 0, 0 };
}

// Not in the original: the report half of without the Fatal tail (the crash capture of the client ends the process itself)
bool ExceptionHandler::writeReports(_EXCEPTION_POINTERS *exceptionPointers)
{
    DWORD const code = formatExceptionText(exceptionPointers);
    ms_lastTextPath[0] = 0;
    ms_lastDumpPath[0] = 0;
    generateReports(exceptionPointers, code);
    return ms_lastTextPath[0] != 0 || ms_lastDumpPath[0] != 0;
}

long __stdcall ExceptionHandler::handle(_EXCEPTION_POINTERS *exceptionPointers)
{
    if (ms_inHandler)
        return 0;
    ms_inHandler = true;

    DWORD const code = formatExceptionText(exceptionPointers);
    generateReports(exceptionPointers, code);

    ms_fatalDeclared = true;
    Fatal("ExceptionHandler invoked");
    ms_inHandler = false;
    return 0;
}
