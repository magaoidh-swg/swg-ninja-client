// NetconnTest.h -- assertion helpers and shared fixtures of the connection-layer tests.
#ifndef SWG_NETCONN_TEST_H
#define SWG_NETCONN_TEST_H

#include "Clock.h"
#include "Fatal.h"
#include "NetworkSupport.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace NetconnTest
{
    inline int &failures() { static int f = 0; return f; }
    inline int &checks() { static int c = 0; return c; }

    // ---- captured log lines (SharedNetworkSupport::LogSink) and reports (Warning / Fatal) --------------------------------------
    struct LogLine
    {
        std::string channel;
        std::string text;
    };
    inline std::vector<LogLine> &logLines() { static std::vector<LogLine> v; return v; }
    inline void captureLog(const char *channel, const char *text)
    {
        LogLine l;
        l.channel = channel;
        l.text = text;
        logLines().push_back(l);
    }
    inline int countLog(const std::string &channelPrefix)
    {
        int n = 0;
        for (size_t i = 0; i < logLines().size(); ++i)
            if (logLines()[i].channel.compare(0, channelPrefix.size(), channelPrefix) == 0)
                ++n;
        return n;
    }
    inline const LogLine *findLog(const std::string &channelPrefix, size_t startIndex = 0)
    {
        for (size_t i = startIndex; i < logLines().size(); ++i)
            if (logLines()[i].channel.compare(0, channelPrefix.size(), channelPrefix) == 0)
                return &logLines()[i];
        return 0;
    }

    inline std::vector<std::string> &reports() { static std::vector<std::string> v; return v; }
    inline void captureReport(int, const char *text) { reports().push_back(text); }
    inline bool anyReportContains(const std::string &needle)
    {
        for (size_t i = 0; i < reports().size(); ++i)
            if (reports()[i].find(needle) != std::string::npos)
                return true;
        return false;
    }
    inline std::vector<std::string> &fatals() { static std::vector<std::string> v; return v; }
    inline void captureFatal(const char *text) { fatals().push_back(text); }

    inline void installCapture()
    {
        SharedNetworkSupport::setLogSink(&captureLog);
        FoundationDebug::setReportSink(&captureReport);
        FoundationDebug::setFatalHook(&captureFatal);
        logLines().clear();
        reports().clear();
        fatals().clear();
    }
    inline void clearCapture()
    {
        logLines().clear();
        reports().clear();
        fatals().clear();
    }

    // ---- fake clock --------------------------------------------------------------------------------------------------------------
    inline int64_t &fakeNow() { static int64_t n = 0; return n; }
    inline bool fakeFrequency(int64_t *f) { *f = 1000; return true; }       // 1 tick == 1 ms
    inline bool fakeCounter(int64_t *c) { *c = fakeNow(); return true; }
    inline void fakeSleep(unsigned) {}
    inline const Clock::Platform &fakePlatform()
    {
        static const Clock::Platform p = { &fakeFrequency, &fakeCounter, &fakeSleep };
        return p;
    }
    // installs the fake clock; time starts at `startMs`
    inline void installFakeClock(int64_t startMs)
    {
        Clock::setPlatform(&fakePlatform());
        fakeNow() = startMs;
        Clock::install(false, false);
    }
    // advances the fake clock by deltaMs and publishes it as the new frame start (Clock::update)
    inline void advance(int64_t deltaMs)
    {
        fakeNow() += deltaMs;
        Clock::update();
    }
}

#define CHECK(cond)                                                                                                   \
    do {                                                                                                              \
        ++NetconnTest::checks();                                                                                      \
        if (!(cond)) {                                                                                                \
            ++NetconnTest::failures();                                                                                \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);                                               \
        }                                                                                                             \
    } while (0)

#define CHECK_EQ(a, b)                                                                                                \
    do {                                                                                                              \
        ++NetconnTest::checks();                                                                                      \
        if (!((a) == (b))) {                                                                                          \
            ++NetconnTest::failures();                                                                                \
            std::printf("FAIL %s:%d  %s == %s\n", __FILE__, __LINE__, #a, #b);                                        \
        }                                                                                                             \
    } while (0)

#define CHECK_STR(a, b)                                                                                               \
    do {                                                                                                              \
        ++NetconnTest::checks();                                                                                      \
        const std::string sa_(a), sb_(b);                                                                             \
        if (sa_ != sb_) {                                                                                             \
            ++NetconnTest::failures();                                                                                \
            std::printf("FAIL %s:%d  \"%s\" != \"%s\"  (%s vs %s)\n", __FILE__, __LINE__, sa_.c_str(), sb_.c_str(), #a, #b); \
        }                                                                                                             \
    } while (0)

#endif
