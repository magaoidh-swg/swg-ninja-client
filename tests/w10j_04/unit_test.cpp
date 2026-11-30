// unit_test.cpp -- CrashCapture's pure functions and the ExceptionHandler additions (output directory, report without the Fatal tail).
// Expected values are written out by hand from the Windows exception code table / the report layout, not computed by the code under test.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "CrashCapture.h"
#include "CrashReportInformation.h"
#include "ExceptionHandler.h"
#include "Log.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    int g_failures = 0;
    void check(bool ok, char const *what)
    {
        std::printf("  %s: %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok)
            ++g_failures;
    }

    char g_dumpPath[512];
    bool fakeMiniDump(char const *fileName, _EXCEPTION_POINTERS *)
    {
        std::snprintf(g_dumpPath, sizeof(g_dumpPath), "%s", fileName);
        HANDLE const file = CreateFileA(fileName, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            return false;
        DWORD written;
        WriteFile(file, "MDMP", 4, &written, nullptr);
        CloseHandle(file);
        return true;
    }
    char const *fakeProgram() { return "TestProgram.exe"; }
    void fakeLocalTime(struct tm *out)
    {
        std::memset(out, 0, sizeof(*out));
        out->tm_year = 126;   // 2026
        out->tm_mon = 9;      // October
        out->tm_mday = 20;
        out->tm_hour = 22;
        out->tm_min = 37;
        out->tm_sec = 32;
    }

    std::string slurp(std::string const &path)
    {
        std::string text;
        FILE *file = std::fopen(path.c_str(), "rb");
        if (!file)
            return text;
        char buffer[1024];
        size_t n;
        while ((n = std::fread(buffer, 1, sizeof(buffer), file)) > 0)
            text.append(buffer, n);
        std::fclose(file);
        return text;
    }
}

// the address text is 8 hex digits on x86 (as the original's) and 16 on x64 (a full pointer)
#if defined(_M_X64)
#define SWG_ADDR(x86, x64) x64
#else
#define SWG_ADDR(x86, x64) x86
#endif

int main()
{
    std::printf("crash capture unit test\n");

    // exceptionName: the documented NTSTATUS names
    check(std::strcmp(CrashCapture::exceptionName(0xC0000005ul), "EXCEPTION_ACCESS_VIOLATION") == 0, "0xC0000005 is an access violation");
    check(std::strcmp(CrashCapture::exceptionName(0xC00000FDul), "EXCEPTION_STACK_OVERFLOW") == 0, "0xC00000FD is a stack overflow");
    check(std::strcmp(CrashCapture::exceptionName(0xC0000094ul), "EXCEPTION_INT_DIVIDE_BY_ZERO") == 0, "0xC0000094 is an integer divide by zero");
    check(std::strcmp(CrashCapture::exceptionName(0x80000003ul), "EXCEPTION_BREAKPOINT") == 0, "0x80000003 is a breakpoint (the int3 of Fatal in the original)");
    check(std::strcmp(CrashCapture::exceptionName(0xE06D7363ul), "C++ exception (MSVC)") == 0, "0xE06D7363 is an MSVC C++ exception");
    check(std::strcmp(CrashCapture::exceptionName(0x12345678ul), "UNKNOWN") == 0, "an unknown code is UNKNOWN");

    // describeException
    {
        EXCEPTION_RECORD record;
        std::memset(&record, 0, sizeof(record));
        record.ExceptionCode = 0xC0000005ul;
        record.ExceptionAddress = reinterpret_cast<PVOID>(static_cast<uintptr_t>(0x00401234u));
        record.NumberParameters = 2;
        record.ExceptionInformation[0] = 1;
        record.ExceptionInformation[1] = 0x10u;
        char text[256];
        CrashCapture::describeException(record, text, sizeof(text));
        check(std::strcmp(text, "Exception 0xC0000005 (EXCEPTION_ACCESS_VIOLATION) at 0x" SWG_ADDR("00401234", "0000000000401234") ", writing 0x" SWG_ADDR("00000010", "0000000000000010")) == 0, "a write access violation is described with the address");
        record.ExceptionInformation[0] = 0;
        CrashCapture::describeException(record, text, sizeof(text));
        check(std::strstr(text, ", reading 0x" SWG_ADDR("00000010", "0000000000000010")) != nullptr, "a read access violation says reading");
        record.ExceptionInformation[0] = 8;
        CrashCapture::describeException(record, text, sizeof(text));
        check(std::strstr(text, ", executing 0x" SWG_ADDR("00000010", "0000000000000010")) != nullptr, "a data execution prevention fault says executing");
        record.ExceptionCode = 0xC0000094ul;
        CrashCapture::describeException(record, text, sizeof(text));
        check(std::strcmp(text, "Exception 0xC0000094 (EXCEPTION_INT_DIVIDE_BY_ZERO) at 0x" SWG_ADDR("00401234", "0000000000401234")) == 0, "other exceptions carry no access information");
    }

    // ExceptionHandler::writeReports: the original's file names and report layout, into a chosen directory, no Fatal
    {
        char temp[MAX_PATH];
        GetTempPathA(MAX_PATH, temp);
        std::string const directory = std::string(temp) + "w10j_04_unit_" + std::to_string(GetCurrentProcessId());
        CreateDirectoryA(directory.c_str(), nullptr);

        ExceptionHandler::reset();
        ExceptionHandler::Platform platform = { nullptr, &fakeLocalTime, &fakeMiniDump, nullptr, &fakeProgram };
        ExceptionHandler::setPlatform(&platform);
        ExceptionHandler::setOutputDirectory(directory.c_str());
        CrashReportInformation::setLines(std::vector<std::string>{ "first line\n" }, std::vector<std::string>{ "second line\n" });

        EXCEPTION_RECORD record;
        std::memset(&record, 0, sizeof(record));
        record.ExceptionCode = 0xC0000005ul;
        record.ExceptionAddress = reinterpret_cast<PVOID>(static_cast<uintptr_t>(0x00AABBCCu));
        CONTEXT context;
        std::memset(&context, 0, sizeof(context));
        EXCEPTION_POINTERS pointers = { &record, &context };

        check(!ExceptionHandler::writeReports(&pointers), "with writeMiniDumps off nothing is written");
        ExceptionHandler::setWriteMiniDumps(true);
        check(ExceptionHandler::writeReports(&pointers), "with writeMiniDumps on both reports are written");
        check(!ExceptionHandler::isFatalDeclared(), "writeReports does not take the Fatal path (not run)");

        std::string const text = ExceptionHandler::getLastTextFileName();
        std::string const dump = ExceptionHandler::getLastMiniDumpFileName();
        std::string const stamp = "20261020223732";
        check(text.compare(0, directory.size(), directory) == 0 && text.find("TestProgram.exe-") != std::string::npos && text.find("-" + stamp + ".txt") != std::string::npos,
              "the text report is <dir>\\<program>-<version>-<yyyymmddhhmmss>.txt");
        check(dump.find("-" + stamp + ".mdmp") != std::string::npos && dump.compare(0, directory.size(), directory) == 0, "the minidump is named like the text report with .mdmp");
        check(std::strcmp(g_dumpPath, dump.c_str()) == 0, "the minidump writer got that path");
        std::string const body = slurp(text);
        check(body.compare(0, 26, "automated crash dump from ") == 0 && body.find("TestProgram.exe ") != std::string::npos, "the report starts \"automated crash dump from <program> <version>\"");
        check(body.find("Exception c0000005(-1073741819)=code 00aabbcc=addr\n") != std::string::npos, "the report carries the exception text");
        check(body.find("first line\nsecond line\n") != std::string::npos, "the CrashReportInformation lines follow, in order");

        DeleteFileA(text.c_str());
        DeleteFileA(dump.c_str());
        RemoveDirectoryA(directory.c_str());
        ExceptionHandler::reset();
        CrashReportInformation::clear();
    }

    // the client log and CrashCapture write the same file through two handles: a line CrashCapture appends must survive the next Log::write
    // (a crash report written while another thread keeps logging, the filter re-assertion line) and Log::install still starts an empty file
    {
        char temp[MAX_PATH];
        GetTempPathA(MAX_PATH, temp);
        std::string const path = std::string(temp) + "w10j_04_unit_log_" + std::to_string(GetCurrentProcessId()) + ".log";
        {
            FILE *stale = std::fopen(path.c_str(), "wb");
            if (stale)
            {
                std::fputs("stale line of an earlier run\n", stale);
                std::fclose(stale);
            }
        }
        check(Log::install(path), "Log::install opens the log");
        Log::write("first log line");
        CrashCapture::Options options;
        options.logPath = path.c_str();
        options.writeMiniDump = false;
        CrashCapture::install(options);
        CrashCapture::logLine("[crash] line appended by the crash capture");
        Log::write("second log line");
        Log::remove();
        std::string const body = slurp(path);
        check(body.find("stale line of an earlier run") == std::string::npos, "Log::install truncates the file");
        size_t const first = body.find("first log line");
        size_t const crash = body.find("[crash] line appended by the crash capture\n");
        size_t const second = body.find("second log line");
        check(first != std::string::npos && crash != std::string::npos && second != std::string::npos && first < crash && crash < second,
              "the crash capture's line survives the next Log::write, in order");
        DeleteFileA(path.c_str());
    }

    std::printf("%d failure(s)\n", g_failures);
    return g_failures ? 1 : 0;
}

