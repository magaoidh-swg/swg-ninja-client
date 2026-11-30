// w27_09_robustness_test.cpp -- robustness of this client's diagnostics (they have no counterpart in the original: the expectations are
// the behaviours the items ask for).
//   1. DbgHelpLock (src/shared/debug/DbgHelpLock.h): recursive for one thread, exclusive between threads, tryEnter times out while another thread holds it, closeForCrash
//      closes the profiler's door.
//   2. The live counters of MessageDispatch (Receiver / Emitter getLiveCount) are atomic: four threads construct and destroy 30000 objects each and the count is back to
//      the baseline (a plain long drifts under that load).
//   3. A crash inside a profiled region produces a normal crash report: a CHILD of this program installs CrashCapture, switches the sampling profiler on, opens a region and
//      writes through a null pointer while the sampler thread is walking its stack with dbghelp.  Six runs: the child ends by itself with the access violation exit code
//      0xC0000005, its log holds the CRASH report (exception, faulting module, call stack; the frame names need a PDB next to the exe, without one only a note is
//      printed) and "Crash reports written", and next to the log are a .txt report and a real minidump (MDMP).
// Usage: w27_09_robustness_test              (parent: runs 1, 2, 3)
//        w27_09_robustness_test --child <log> (the crashing child)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "CrashCapture.h"
#include "DbgHelpLock.h"
#include "Emitter.h"
#include "Message.h"
#include "Receiver.h"
#include "RuntimeProbe.h"

#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

extern "C" __declspec(noinline) void w27_09_crashInsideProfiledRegion()
{
    volatile int *volatile nothing = nullptr;
    *nothing = 27;
}


namespace
{
    // Receiver is abstract (receiveMessage)
    class CountingReceiver : public MessageDispatch::Receiver
    {
    public:
        void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &) override {}
    };

    int g_failures = 0;
    void check(bool ok, const std::string &what)
    {
        std::printf("  %s: %s\n", ok ? "ok  " : "FAIL", what.c_str());
        if (!ok)
            ++g_failures;
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------- the child
    __declspec(noinline) double profiledWork(double x)
    {
        for (int i = 0; i < 20000; ++i)
            x = x * 1.0000001 + 0.5 / (1.0 + x * 1e-9);
        return x;
    }

    int childMain(const char *logPath)
    {
        CrashCapture::Options options;
        options.logPath = logPath;
        CrashCapture::install(options);
        RuntimeProbe::setProfiling(true, 3.0);
        RuntimeProbe::beginProfile("w27_09 crash region");
        // the region must really be sampled (symbols initialised, sampler thread started); otherwise the child ends with 3 and the parent's exit code check fails
        if (!RuntimeProbe::isProfileSampling())
            return 3;
        // the sampler thread walks this thread's stack about every millisecond; keep working a little while (varying per run through the pid) and then die inside the region
        volatile double sink = 1.0;
        const DWORD until = GetTickCount() + 150 + (GetCurrentProcessId() % 7) * 40;
        while (GetTickCount() < until)
            sink = profiledWork(sink);
        w27_09_crashInsideProfiledRegion();
        return 0;
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------- the parent
    std::string readFile(const std::string &path)
    {
        std::string text;
        FILE *file = std::fopen(path.c_str(), "rb");
        if (!file)
            return text;
        char buffer[8192];
        size_t n;
        while ((n = std::fread(buffer, 1, sizeof(buffer), file)) > 0)
            text.append(buffer, n);
        std::fclose(file);
        return text;
    }

    std::vector<std::string> listFiles(const std::string &directory, const char *extension)
    {
        std::vector<std::string> names;
        WIN32_FIND_DATAA data;
        HANDLE const find = FindFirstFileA((directory + "\\*").c_str(), &data);
        if (find == INVALID_HANDLE_VALUE)
            return names;
        const size_t length = std::strlen(extension);
        do
        {
            const std::string name = data.cFileName;
            if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && name.size() > length && name.compare(name.size() - length, length, extension) == 0)
                names.push_back(name);
        } while (FindNextFileA(find, &data));
        FindClose(find);
        return names;
    }

    void cleanUp(const std::string &directory)
    {
        WIN32_FIND_DATAA data;
        HANDLE const find = FindFirstFileA((directory + "\\*").c_str(), &data);
        if (find != INVALID_HANDLE_VALUE)
        {
            do
            {
                if (!(data.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
                    DeleteFileA((directory + "\\" + data.cFileName).c_str());
            } while (FindNextFileA(find, &data));
            FindClose(find);
        }
        RemoveDirectoryA(directory.c_str());
    }

    void lockTests()
    {
        std::printf("DbgHelpLock\n");
        {
            DbgHelpLock::Guard outer;
            DbgHelpLock::Guard inner;   // recursive
            check(true, "one thread takes the lock twice");
            std::atomic<int> otherResult(-1);
            std::thread other([&]() {
                const bool got = DbgHelpLock::tryEnter(60);
                otherResult = got ? 1 : 0;
                if (got)
                    DbgHelpLock::leave();
            });
            other.join();
            check(otherResult == 0, "another thread cannot take it while it is held (tryEnter times out)");
        }
        std::atomic<int> afterRelease(-1);
        std::thread other([&]() {
            const bool got = DbgHelpLock::tryEnter(1000);
            afterRelease = got ? 1 : 0;
            if (got)
                DbgHelpLock::leave();
        });
        other.join();
        check(afterRelease == 1, "another thread takes it once it is released");

        // mutual exclusion: a counter bumped non atomically under the lock by four threads
        long plain = 0;
        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t)
            threads.emplace_back([&]() {
                for (int i = 0; i < 50000; ++i)
                {
                    DbgHelpLock::Guard guard;
                    const long value = plain;
                    plain = value + 1;
                }
            });
        for (std::thread &t : threads)
            t.join();
        check(plain == 200000, "four threads incrementing under the lock lose no update");
        check(!DbgHelpLock::isClosedForCrash(), "the profiler's door is open before a crash report");
    }

    void counterTests()
    {
        std::printf("MessageDispatch live counters\n");
        const long receivers = MessageDispatch::Receiver::getLiveCount();
        const long emitters = MessageDispatch::Emitter::getLiveCount();
        std::vector<std::thread> threads;
        std::atomic<bool> go(false);
        for (int t = 0; t < 4; ++t)
            threads.emplace_back([&]() {
                while (!go.load())
                    std::this_thread::yield();
                for (int i = 0; i < 30000; ++i)
                {
                    CountingReceiver *const r = new CountingReceiver;
                    MessageDispatch::Emitter *const e = new MessageDispatch::Emitter;
                    delete e;
                    delete r;
                }
            });
        go = true;
        for (std::thread &t : threads)
            t.join();
        check(MessageDispatch::Receiver::getLiveCount() == receivers, "the receiver count is back to the baseline after 120000 concurrent constructions");
        check(MessageDispatch::Emitter::getLiveCount() == emitters, "the emitter count is back to the baseline after 120000 concurrent constructions");
    }

    void crashTests(const char *self)
    {
        std::printf("a crash inside a profiled region\n");
        char temp[MAX_PATH];
        GetTempPathA(MAX_PATH, temp);
        for (int run = 0; run < 6; ++run)
        {
            const std::string directory = std::string(temp) + "w27_09_profiled_crash_" + std::to_string(GetCurrentProcessId()) + "_" + std::to_string(run);
            CreateDirectoryA(directory.c_str(), nullptr);
            const std::string logPath = directory + "\\client.log";
            std::string commandLine = "\"" + std::string(self) + "\" --child \"" + logPath + "\"";
            std::vector<char> mutableCommandLine(commandLine.begin(), commandLine.end());
            mutableCommandLine.push_back(0);
            STARTUPINFOA startup;
            std::memset(&startup, 0, sizeof(startup));
            startup.cb = sizeof(startup);
            PROCESS_INFORMATION process;
            std::memset(&process, 0, sizeof(process));
            if (!CreateProcessA(self, mutableCommandLine.data(), nullptr, nullptr, FALSE, 0, nullptr, directory.c_str(), &startup, &process))
            {
                check(false, "CreateProcess failed: " + std::to_string(GetLastError()));
                cleanUp(directory);
                continue;
            }
            const DWORD wait = WaitForSingleObject(process.hProcess, 90000);
            DWORD exitCode = 0xDEADBEEF;
            if (wait != WAIT_OBJECT_0)
                TerminateProcess(process.hProcess, 1);
            GetExitCodeProcess(process.hProcess, &exitCode);
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
            const std::string tag = "run " + std::to_string(run) + ": ";
            const int before = g_failures;
            check(wait == WAIT_OBJECT_0, tag + "the child ended by itself within 90 s (no deadlock between the report and the sampler)");
            check(exitCode == 0xC0000005ul, tag + "exit code 0xC0000005");
            const std::string log = readFile(logPath);
            check(log.find("CRASH: unhandled exception") != std::string::npos, tag + "the log holds the CRASH report");
            check(log.find("EXCEPTION_ACCESS_VIOLATION") != std::string::npos, tag + "the report names the exception");
            check(log.find("Faulting module: w27_09_robustness_test.exe+0x") != std::string::npos, tag + "the report names the faulting module");
            if (log.find("w27_09_crashInsideProfiledRegion") == std::string::npos)
                std::printf("  note: %sthe stack does not name the faulting function (no PDB next to the exe?)\n", tag.c_str());
            check(log.find("Crash reports written:") != std::string::npos, tag + "the reports were written");
            check(log.find("Process exit: terminating with exit code 0xC0000005") != std::string::npos, tag + "the log ends with the process exit line");
            const std::vector<std::string> dumps = listFiles(directory, ".mdmp");
            check(dumps.size() == 1, tag + "one minidump");
            if (dumps.size() == 1)
            {
                const std::string dump = readFile(directory + "\\" + dumps[0]);
                check(dump.size() > 4096 && dump.compare(0, 4, "MDMP") == 0, tag + "the minidump has the MDMP signature");
            }
            check(listFiles(directory, ".txt").size() == 1, tag + "one text report");
            if (g_failures != before)
                std::printf("---- log of %s ----\n%s\n---- end (directory kept: %s) ----\n", tag.c_str(), log.c_str(), directory.c_str());
            else
                cleanUp(directory);
        }
    }
}

int main(int argc, char **argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc >= 3 && std::strcmp(argv[1], "--child") == 0)
        return childMain(argv[2]);
    lockTests();
    counterTests();
    char self[MAX_PATH];
    GetModuleFileNameA(nullptr, self, MAX_PATH);
    crashTests(self);
    std::printf("%s (%d failure(s))\n", g_failures ? "FAILED" : "PASSED", g_failures);
    return g_failures ? 1 : 0;
}
