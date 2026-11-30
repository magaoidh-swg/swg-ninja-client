// AudioTestEnv.h -- shared test scaffolding for the clientAudio tests: CHECK macros, foundation bring-up, the client install VFS
// and the recording Miles shim.
#ifndef SWG_TESTS_AUDIO_AUDIOTESTENV_H
#define SWG_TESTS_AUDIO_AUDIOTESTENV_H

#include "Audio.h"
#include "AudioServices.h"
#include "CrcStrings.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "InstallVfs.h"
#include "MemoryBlockManager.h"
#include "MilesShim.h"
#include "PerThreadData.h"
#include "PerformanceTimer.h"
#include "Random.h"
#include "SetupSharedUtility.h"
#include "Watcher.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace AudioTest
{
    inline int &failures() { static int f = 0; return f; }
    inline int &checks() { static int c = 0; return c; }
    inline void check(bool ok, const char *file, int line, const char *format, ...)
    {
        ++checks();
        if (ok)
            return;
        ++failures();
        std::printf("FAIL %s:%d: ", file, line);
        va_list args;
        va_start(args, format);
        std::vprintf(format, args);
        va_end(args);
        std::printf("\n");
    }
    // Fatal() calls made by the code under test are recorded instead of terminating the test
    inline std::vector<std::string> &fatals() { static std::vector<std::string> v; return v; }
    inline void fatalHook(const char *text) { fatals().push_back(text); }
    inline std::vector<std::string> &warnings() { static std::vector<std::string> v; return v; }
    inline void reportSink(int flags, const char *text)
    {
        if (flags == FoundationDebug::RF_warning)
            warnings().push_back(text);
        if (std::getenv("AUDIO_TEST_VERBOSE"))
            std::printf("[report %d] %s", flags, text);
    }

    // foundation services the audio code relies on (same order as the other tests)
    inline void initFoundation(unsigned randomSeed = 12345)
    {
        PerThreadData::install();
        MemoryBlockManager::install(false);
        PersistentCrcString::install();
        CrcLowerString::install();
        WatchedByList::install();
        PerformanceTimer::install();
        Random::install(randomSeed);
        SetupSharedUtility::install();             // DataTable cell pools (music.iff is a DataTable)
        FoundationDebug::setFatalHook(&fatalHook);
        FoundationDebug::setReportSink(&reportSink);
    }

    // the installed client (VFS + config); `ok` is false when the install is missing (tests then SKIP)
    struct Install
    {
        InstallVfs vfs;
        bool ok;
        std::string dir;
        Install(int &argc, char **argv) : ok(false)
        {
            dir = clientDirFromArgs(argc, argv);
            ok = vfs.load(dir) && !vfs.vfs.mountOrder().empty();
        }
    };
}

#define ACHECK(cond, ...) AudioTest::check((cond), __FILE__, __LINE__, __VA_ARGS__)

#endif
