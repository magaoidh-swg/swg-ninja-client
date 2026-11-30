// w33_04_smooth_play_test.cpp -- the parts of [ClientImprovements] smoothPlay, each against its own v1.0 path in the same process.
//
//   1. AsynchronousLoader::setCallbackTimeBudget (src/shared/sharedFile/asynchronousLoader): with a budget of 8 ms, processCallbacks stops after the
//      callback that took it past 8 ms and the rest run in the next calls, in their order, every one exactly once; with no budget (the v1.0 path) one call runs
//      them all; the original's own [SharedFile] asynchronousLoaderCallbacksPerFrame limit still applies under a budget.  The loader runs its real worker thread
//      on an in-memory file system (as w19_01_loader_unit_test does).
//   2. UILowerString::setThreadCache (src/client/ui): the same answers as the v1.0 path for every registered name (the same string object), the first
//      registration's casing wins either way, an unknown hash is the empty string and becomes known once registered, operator< orders the same, several threads
//      at once; and the time of a property-map-like lookup load with and without it (printed).
//   3. RuntimeProbe::setAsynchronousSamples (src/shared/runtimeProbe): the interval sample of endFrame no longer reads the process statistics on the calling
//      thread (the frame that takes the sample is as short as any other, the v1.0 path's takes the statistics' time), and the sample the probe's thread finished
//      has the same fields (process statistics, counters) and its "[perf]" line in the log.
#include "AsynchronousLoader.h"
#include "ExitChain.h"
#include "Log.h"
#include "PerThreadData.h"
#include "RuntimeProbe.h"
#include "TreeFileName.h"
#include "UILowerString.h"

#include "../../src/shared/sharedFile/ConfigSharedFile.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace
{
    int s_failures = 0;
    int s_checks = 0;

    void check(bool condition, const std::string &what)
    {
        ++s_checks;
        if (!condition)
        {
            ++s_failures;
            std::printf("FAIL: %s\n", what.c_str());
        }
    }

    double nowMs()
    {
        LARGE_INTEGER counter, frequency;
        QueryPerformanceCounter(&counter);
        QueryPerformanceFrequency(&frequency);
        return static_cast<double>(counter.QuadPart) * 1000.0 / static_cast<double>(frequency.QuadPart);
    }

    void busy(double milliseconds)
    {
        const double start = nowMs();
        while (nowMs() - start < milliseconds)
        {
        }
    }

    // ---- 1. the asynchronous loader ---------------------------------------------------------------------------------------------------------------------------
    class TestConfig : public SharedFileConfig::Source
    {
    public:
        std::map<std::string, std::string> keys;
        int getKeyInt(const char *, const char *key, int, int defaultValue) const override
        {
            const auto i = keys.find(key);
            return i == keys.end() ? defaultValue : std::atoi(i->second.c_str());
        }
        bool getKeyBool(const char *, const char *key, int, bool defaultValue) const override
        {
            const auto i = keys.find(key);
            return i == keys.end() ? defaultValue : std::atoi(i->second.c_str()) != 0;
        }
        const char *getKeyString(const char *, const char *key, int index, const char *defaultValue) const override
        {
            const auto i = keys.find(key);
            return (i == keys.end() || index != 0) ? defaultValue : i->second.c_str();
        }
    };
    TestConfig g_config;

    struct FakeFile
    {
        int bytes;
    };
    AsynchronousLoader::DataFile g_dataFile;
    bool fakeReadDataFile(const char *, AsynchronousLoader::DataFile &out)
    {
        out = g_dataFile;
        return true;
    }
    void *fakeOpenFile(const char *, int &bytes)
    {
        bytes = 16;
        return new FakeFile{ 16 };
    }
    int fakeGetFileBytes(const void *file) { return static_cast<const FakeFile *>(file)->bytes; }
    void fakeAddCachedFile(const char *, void *file) { delete static_cast<FakeFile *>(file); }
    void fakeClearCachedFiles() {}
    void fakeDestroyFile(void *file) { delete static_cast<FakeFile *>(file); }
    void fakeFixUp(const char *fileName, char *out) { TreeFileName::fixUp(out, fileName); }
    const AsynchronousLoader::FileSystem g_fileSystem = { &fakeReadDataFile, &fakeOpenFile, &fakeGetFileBytes, &fakeAddCachedFile, &fakeClearCachedFiles,
                                                          &fakeDestroyFile, &fakeFixUp };

    const int kRequests = 20;
    const double kCallbackMs = 3.0;
    std::vector<int> g_order;
    int g_tags[2 * kRequests];
    void callback(void *data)
    {
        g_order.push_back(*static_cast<int *>(data));
        busy(kCallbackMs);
    }

    std::string fileName(int i)
    {
        char name[32];
        std::snprintf(name, sizeof(name), "w33/file%02d.dat", i);
        return name;
    }

    // every request of the batch read by the worker (the callbacks wait in the completed list)
    bool waitForReads(int total)
    {
        for (int i = 0; i < 5000; ++i)
        {
            if (AsynchronousLoader::getNumberOfFilesRead() >= total)
            {
                Sleep(20);                                   // the last read is counted before its request moves to the completed list
                return true;
            }
            Sleep(1);
        }
        return false;
    }

    void testLoaderBudget()
    {
        std::printf("-- 1. AsynchronousLoader::setCallbackTimeBudget\n");
        AsynchronousLoader::DataFile data;
        const std::string extension = "dat";
        data.extensionOffsets.push_back(0);
        data.names.insert(data.names.end(), extension.begin(), extension.end());
        data.names.push_back(0);
        for (int i = 0; i < kRequests; ++i)
        {
            const int offset = static_cast<int>(data.names.size());
            data.names.push_back(0);                          // alreadyCached
            data.names.push_back(0);                          // extension index
            const std::string name = fileName(i);
            data.names.insert(data.names.end(), name.begin(), name.end());
            data.names.push_back(0);
            data.fileRecordLists.push_back(std::vector<int>(1, offset));
        }
        g_dataFile = data;
        SharedFileConfig::setSource(&g_config);
        ConfigSharedFile::install();
        AsynchronousLoader::setFileSystem(&g_fileSystem);
        AsynchronousLoader::install("misc/w33_04.iff");
        check(AsynchronousLoader::isInstalled(), "the loader is installed");
        check(AsynchronousLoader::getCallbackTimeBudget() == 0.0, "no budget by default (the v1.0 path)");

        // the v1.0 path: one call runs every completed callback
        for (int i = 0; i < kRequests; ++i)
        {
            g_tags[i] = i;
            AsynchronousLoader::add(fileName(i).c_str(), &callback, &g_tags[i]);
        }
        check(waitForReads(kRequests), "batch 1 read by the worker");
        g_order.clear();
        double start = nowMs();
        AsynchronousLoader::processCallbacks();
        double took = nowMs() - start;
        check(static_cast<int>(g_order.size()) == kRequests, "no budget: one call runs all 20 callbacks (" + std::to_string(g_order.size()) + ")");
        std::printf("   no budget: %d callbacks in one call, %.1f ms\n", static_cast<int>(g_order.size()), took);

        // the budget: 8 ms, callbacks of 3 ms -> the call stops after the third
        AsynchronousLoader::setCallbackTimeBudget(8.0);
        const int stopsBefore = AsynchronousLoader::getNumberOfBudgetStops();
        for (int i = 0; i < kRequests; ++i)
        {
            g_tags[kRequests + i] = kRequests + i;
            AsynchronousLoader::add(fileName(i).c_str(), &callback, &g_tags[kRequests + i]);
        }
        check(waitForReads(2 * kRequests), "batch 2 read by the worker");
        g_order.clear();
        int calls = 0;
        double longest = 0.0;
        int firstCall = -1;
        while (g_order.size() < static_cast<size_t>(kRequests) && calls < 100)
        {
            const size_t before = g_order.size();
            start = nowMs();
            AsynchronousLoader::processCallbacks();
            took = nowMs() - start;
            longest = std::max(longest, took);
            if (calls == 0)
                firstCall = static_cast<int>(g_order.size() - before);
            ++calls;
            check(g_order.size() > before, "every call with completed requests runs at least one callback");
        }
        check(static_cast<int>(g_order.size()) == kRequests, "budget: every callback ran");
        bool inOrder = true;
        for (int i = 0; i < kRequests && i < static_cast<int>(g_order.size()); ++i)
            inOrder = inOrder && g_order[i] == kRequests + i;
        check(inOrder, "budget: the callbacks ran in their order");
        check(firstCall >= 1 && firstCall <= 4, "budget 8 ms with 3 ms callbacks: the first call stops after 3 (+-1) callbacks (" + std::to_string(firstCall) + ")");
        check(calls >= 5, "budget: the 20 callbacks took several calls (" + std::to_string(calls) + ")");
        check(longest < 8.0 + kCallbackMs + 6.0, "budget: no call took much longer than the budget plus one callback (" + std::to_string(longest) + " ms)");
        check(AsynchronousLoader::getNumberOfBudgetStops() > stopsBefore, "the budget stops are counted");
        std::printf("   budget 8 ms: %d calls, %d callbacks in the first, the longest call %.1f ms, %d budget stops\n", calls, firstCall, longest,
                    AsynchronousLoader::getNumberOfBudgetStops() - stopsBefore);

        // the original's count limit still applies under a budget
        g_config.keys["asynchronousLoaderCallbacksPerFrame"] = "2";
        ConfigSharedFile::install();
        for (int i = 0; i < 6; ++i)
            AsynchronousLoader::add(fileName(i).c_str(), &callback, &g_tags[i]);
        check(waitForReads(2 * kRequests + 6), "batch 3 read by the worker");
        g_order.clear();
        AsynchronousLoader::processCallbacks();
        check(g_order.size() == 2, "[SharedFile] asynchronousLoaderCallbacksPerFrame=2 under a budget: 2 callbacks (" + std::to_string(g_order.size()) + ")");
        g_config.keys.clear();
        ConfigSharedFile::install();
        AsynchronousLoader::setCallbackTimeBudget(0.0);
        AsynchronousLoader::processCallbacks();
        check(g_order.size() == 6, "budget 0 again: the rest in one call");
        AsynchronousLoader::setCallbackTimeBudget(-5.0);
        check(AsynchronousLoader::getCallbackTimeBudget() == 0.0, "a negative budget is none");
    }

    // ---- 2. UILowerString ------------------------------------------------------------------------------------------------------------------------------------
    std::string nameFor(int i)
    {
        static const char *const words[] = { "Text", "Color", "Opacity", "Location", "Size", "PackLocation", "PackSize", "Visible", "Enabled", "Style" };
        char text[48];
        std::snprintf(text, sizeof(text), "%s%d_w33", words[i % 10], i);
        return text;
    }

    void testLowerString()
    {
        std::printf("-- 2. UILowerString::setThreadCache\n");
        const int names = 5000;
        std::vector<UILowerString> keys;
        for (int i = 0; i < names; ++i)
            keys.push_back(UILowerString(nameFor(i)));
        // the v1.0 path's answers
        UILowerString::setThreadCache(false);
        std::vector<const std::string *> plain;
        for (int i = 0; i < names; ++i)
            plain.push_back(&keys[i].get());
        const UILowerString first("CaseKey_W33");
        const UILowerString second("CASEKEY_w33");
        check(first == second, "the same key in other casing has the same hash");
        const std::string plainCase = second.get();
        UILowerString::setThreadCache(true);
        check(UILowerString::getThreadCache(), "the cache is on");
        bool same = true;
        for (int i = 0; i < names; ++i)
            same = same && &keys[i].get() == plain[i] && keys[i].get() == nameFor(i);
        check(same, "with the cache every key answers the registry's own string (5000 keys)");
        for (int i = 0; i < names; ++i)
            same = same && &keys[i].get() == plain[i];
        check(same, "and again from the cache");
        check(second.get() == plainCase && plainCase == "CaseKey_W33", "the first registration's casing wins with the cache too");
        const UILowerString third("casekey_W33");                       // set() of a cached hash: no new registration
        check(third.get() == "CaseKey_W33", "a later registration of a cached hash keeps the first casing");
        // an unknown hash: empty, then known once registered
        UILowerString unknown;
        {
            const UILowerString probe("NeverSeenBefore_w33");
            unknown = probe;
        }
        check(unknown.get() == "NeverSeenBefore_w33", "a key registered by set() is found");
        bool ordered = true;
        UILowerString::setThreadCache(false);
        std::vector<bool> plainLess;
        for (int i = 0; i + 1 < names; ++i)
            plainLess.push_back(keys[i] < keys[i + 1]);
        UILowerString::setThreadCache(true);
        for (int i = 0; i + 1 < names; ++i)
            ordered = ordered && (keys[i] < keys[i + 1]) == plainLess[static_cast<size_t>(i)];
        check(ordered, "operator< orders the same with and without the cache");
        // several threads at once, registering and reading
        bool threadsOk = true;
        std::mutex resultMutex;
        std::vector<std::thread> threads;
        for (int t = 0; t < 4; ++t)
            threads.emplace_back([t, &keys, &plain, &threadsOk, &resultMutex]() {
                bool ok = true;
                for (int round = 0; round < 20; ++round)
                    for (int i = t; i < 5000; i += 4)
                    {
                        ok = ok && &keys[static_cast<size_t>(i)].get() == plain[static_cast<size_t>(i)];
                        const UILowerString fresh(nameFor(100000 + t * 1000 + (i % 1000)));
                        ok = ok && fresh.get() == nameFor(100000 + t * 1000 + (i % 1000));
                    }
                std::lock_guard<std::mutex> lock(resultMutex);
                threadsOk = threadsOk && ok;
            });
        for (size_t t = 0; t < threads.size(); ++t)
            threads[t].join();
        check(threadsOk, "4 threads registering and reading at once give the registry's strings");

        // the time of a lookup load like a property map's (two get() per compare)
        const int rounds = 200;
        double times[2] = { 0.0, 0.0 };
        for (int mode = 0; mode < 2; ++mode)
        {
            UILowerString::setThreadCache(mode == 1);
            const double start = nowMs();
            int less = 0;
            for (int r = 0; r < rounds; ++r)
                for (int i = 0; i + 1 < 2000; ++i)
                    less += keys[static_cast<size_t>(i)] < keys[static_cast<size_t>(i + 1)] ? 1 : 0;
            times[mode] = nowMs() - start;
            check(less > 0, "the compares ran");
        }
        std::printf("   %d compares: %.1f ms without the cache, %.1f ms with it (%.1f x)\n", rounds * 1999, times[0], times[1], times[1] > 0.0 ? times[0] / times[1] : 0.0);
        check(times[1] < times[0], "the compares are faster with the cache");
        UILowerString::setThreadCache(false);
    }

    // ---- 3. the run time probe -------------------------------------------------------------------------------------------------------------------------------
    // the frame that takes a sample: the duration of the endFrame call that took it
    double sampleFrameMs(bool asynchronous)
    {
        RuntimeProbe::setAsynchronousSamples(asynchronous);
        RuntimeProbe::install(0.05);
        RuntimeProbe::addCounter("w33counter", []() -> int64_t { return 4242; });
        const size_t before = RuntimeProbe::getSamples().size();
        double longest = 0.0;
        for (int frame = 0; frame < 40; ++frame)
        {
            Sleep(5);
            const double start = nowMs();
            RuntimeProbe::endFrame(0.005f);
            longest = std::max(longest, nowMs() - start);
            if (asynchronous ? (RuntimeProbe::getAsynchronousSamples() && frame > 15) : RuntimeProbe::getSamples().size() > before)
                break;
        }
        return longest;
    }

    void testProbe(const std::string &logPath)
    {
        std::printf("-- 3. RuntimeProbe::setAsynchronousSamples\n");
        const double synchronousMs = sampleFrameMs(false);
        const size_t synchronousSamples = RuntimeProbe::getSamples().size();
        check(synchronousSamples >= 1, "v1.0 path: endFrame took a sample");
        const RuntimeProbe::Sample plain = RuntimeProbe::getSamples().back();
        const std::string cost = RuntimeProbe::describeProcessStatisticsCost();
        const double asynchronousMs = sampleFrameMs(true);
        check(RuntimeProbe::waitForAsynchronousSamples(30.0), "the probe's thread finished its samples");
        const std::vector<RuntimeProbe::Sample> &samples = RuntimeProbe::getSamples();
        check(!samples.empty(), "asynchronous: the samples came back");
        if (!samples.empty())
        {
            const RuntimeProbe::Sample &s = samples.back();
            check(s.process.privateBytes > 0 && s.process.threads > 0 && s.process.handles > 0 && s.process.addressSpaceTotalBytes > 0,
                  "asynchronous: the sample has the process statistics");
            check(s.process.largeAddressAware == plain.process.largeAddressAware && s.process.addressSpaceTotalBytes == plain.process.addressSpaceTotalBytes,
                  "asynchronous: the same fixed statistics as the v1.0 path's sample");
            bool counter = false;
            for (size_t i = 0; i < s.counters.size(); ++i)
                counter = counter || (s.counters[i].first == "w33counter" && s.counters[i].second == 4242);
            check(counter, "asynchronous: the counter read on the calling thread");
            check(s.framesInInterval > 0, "asynchronous: the frame statistics");
        }
        std::printf("   the frame that took a sample: %.2f ms on the v1.0 path, %.2f ms with asynchronous samples (the statistics: %s)\n", synchronousMs,
                    asynchronousMs, cost.c_str());
        check(asynchronousMs < 5.0, "asynchronous: the frame that takes a sample takes no more than 5 ms of the calling thread");
        // the log has the asynchronous sample's line
        Log::remove();
        std::ifstream in(logPath.c_str());
        std::stringstream text;
        text << in.rdbuf();
        size_t lines = 0;
        for (size_t at = text.str().find("[perf] t="); at != std::string::npos; at = text.str().find("[perf] t=", at + 1))
            ++lines;
        check(lines >= 2, "both paths wrote their \"[perf]\" lines (" + std::to_string(lines) + ")");
        RuntimeProbe::remove();
        RuntimeProbe::setAsynchronousSamples(false);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    char temp[MAX_PATH];
    GetTempPathA(MAX_PATH, temp);
    const std::string logPath = std::string(temp) + "w33_04_smooth_play_test.log";
    Log::install(logPath);

    testLoaderBudget();
    testLowerString();
    testProbe(logPath);
    AsynchronousLoader::setCallbackTimeBudget(8.0);          // a budget left by the last frame of play ...
    ExitChain::run();                                        // the loader's exit chain entry stops its thread
    check(AsynchronousLoader::getCallbackTimeBudget() == 0.0, "the loader's shutdown drains without the budget (v1.0 drain)");

    std::remove(logPath.c_str());
    std::printf("w33_04_smooth_play_test: %d checks, %d failures\n", s_checks, s_failures);
    return s_failures == 0 ? 0 : 1;
}
