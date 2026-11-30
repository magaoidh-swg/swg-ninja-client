// FastAlters.cpp -- see FastAlters.h.
#include "FastAlters.h"

#include "Log.h"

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
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace FastAlters
{
    namespace Detail
    {
        bool s_on = false;
        bool s_verify = false;
        bool s_measuring = false;
        uint64_t s_objectsAltered = 0;
        thread_local bool t_mainThread = false;
        bool s_census = false;
        // fastObjectWork
        bool s_objectWork = false;
        bool s_objectWorkVerify = false;
        bool s_counting = false;
        uint64_t s_workCounts[WC_count] = {};
    }
}

namespace
{
    // the census of a statistics window: class name -> alters by result kind
    struct CensusEntry
    {
        uint64_t kinds[4] = {};
    };
    std::map<std::string, CensusEntry> s_censusWindow;

    uint64_t s_verifyChecks = 0;
    uint64_t s_verifyMismatches = 0;

    // the measurement window
    struct Measurement
    {
        double windowSeconds = 1.0;
        bool alternate = false;
        LARGE_INTEGER frequency = {};
        LARGE_INTEGER windowStart = {};
        LARGE_INTEGER passStart = {};
        long long alterTicks = 0;
        unsigned frames = 0;
        uint64_t objectsAtWindowStart = 0;
        uint64_t threadCpuAtWindowStart = 0;   // 100 ns units
        uint64_t checksAtWindowStart = 0;
        uint64_t mismatchesAtWindowStart = 0;
        bool started = false;
        // fastObjectWork
        bool alternateObjectWork = false;
        uint64_t workAtWindowStart[FastAlters::WC_count] = {};
    };

    const char *const s_workCounterNames[FastAlters::WC_count] = {
        "ground queries", "ground reused", "ground computed", "dpvs matrices", "occlusion updates", "occlusion cell changes" };

    Measurement &measurement()
    {
        static Measurement m;
        return m;
    }

    // true when the environment variable `name` is set to exactly "1"
    bool environmentIsOne(const char *name)
    {
        const char *const value = std::getenv(name);
        return value && std::strcmp(value, "1") == 0;
    }

    uint64_t threadCpu()
    {
        FILETIME creation, exitTime, kernel, user;
        if (!GetThreadTimes(GetCurrentThread(), &creation, &exitTime, &kernel, &user))
            return 0;
        const uint64_t k = (static_cast<uint64_t>(kernel.dwHighDateTime) << 32) | kernel.dwLowDateTime;
        const uint64_t u = (static_cast<uint64_t>(user.dwHighDateTime) << 32) | user.dwLowDateTime;
        return k + u;
    }

    void startWindow(Measurement &m, const LARGE_INTEGER &now)
    {
        m.windowStart = now;
        m.alterTicks = 0;
        m.frames = 0;
        m.objectsAtWindowStart = FastAlters::Detail::s_objectsAltered;
        m.threadCpuAtWindowStart = threadCpu();
        m.checksAtWindowStart = s_verifyChecks;
        m.mismatchesAtWindowStart = s_verifyMismatches;
        for (int i = 0; i < FastAlters::WC_count; ++i)
            m.workAtWindowStart[i] = FastAlters::Detail::s_workCounts[i];
        m.started = true;
    }
}

void FastAlters::setOn(bool on)
{
    Detail::s_on = on;
    Detail::t_mainThread = true;
}
void FastAlters::setVerifying(bool verify) { Detail::s_verify = verify; }

// ---- fastObjectWork ----
void FastAlters::setObjectWorkOn(bool on)
{
    Detail::s_objectWork = on;
    Detail::t_mainThread = true;
}
void FastAlters::setObjectWorkVerifying(bool verify) { Detail::s_objectWorkVerify = verify; }
void FastAlters::setCounting(bool counting) { Detail::s_counting = counting; }
uint64_t FastAlters::getWorkCount(WorkCounter counter) { return counter >= 0 && counter < WC_count ? Detail::s_workCounts[counter] : 0; }

void FastAlters::noteCensus(const char *className, int resultKind)
{
    if (resultKind < 0 || resultKind > 3)
        return;
    ++s_censusWindow[className ? className : "?"].kinds[resultKind];
}

void FastAlters::noteVerify(bool agreed, const char *what)
{
    ++s_verifyChecks;
    if (agreed)
        return;
    ++s_verifyMismatches;
    if (s_verifyMismatches <= 20)
        Log::write("verify: the fast path disagrees with the v1.0 path: %s", what ? what : "?");
}

uint64_t FastAlters::getVerifyChecks() { return s_verifyChecks; }
uint64_t FastAlters::getVerifyMismatches() { return s_verifyMismatches; }

void FastAlters::resetVerifyCounts()
{
    s_verifyChecks = 0;
    s_verifyMismatches = 0;
}

void FastAlters::installMeasurementFromEnvironment()
{
    Measurement &m = measurement();
    if (environmentIsOne("SWG_W34_01_VERIFY"))
    {
        Detail::s_verify = true;
        Log::write("verification on (SWG_W34_01_VERIFY): every fast alter path also computes the v1.0 answer");
    }
    // the verification of fastObjectWork's paths and the work counters
    if (environmentIsOne("SWG_W35_01_VERIFY"))
    {
        Detail::s_objectWorkVerify = true;
        Log::write("verification on (SWG_W35_01_VERIFY): every reused ground height is computed again and compared, every inline DPVS matrix check "
                   "is compared with the v1.0 check");
    }
    if (environmentIsOne("SWG_W35_01_COUNTS"))
        Detail::s_counting = true;
    const char *const stats = std::getenv("SWG_W34_01_STATS");
    if (!stats)
        return;
    const double seconds = std::atof(stats);
    if (!(seconds > 0.0))
        return;
    m.windowSeconds = seconds;
    // The A/B windows switch the improvement only when its key is on (as the other improvements' measurements do); with fastAlters=0 or
    // enabled=0 every window runs the v1.0 path, so a measurement variable never overrides the configuration
    const bool alternateAsked = environmentIsOne("SWG_W34_01_ALTERNATE");
    m.alternate = alternateAsked && Detail::s_on;
    if (alternateAsked && !m.alternate)
        Log::write("SWG_W34_01_ALTERNATE ignored: fastAlters is off in the configuration, every window runs the v1.0 path");
    Detail::s_census = environmentIsOne("SWG_W34_01_CENSUS");
    QueryPerformanceFrequency(&m.frequency);
    Detail::s_measuring = true;
    m.started = false;
    if (m.alternate)
    {
        Detail::s_on = false;   // the first window runs the v1.0 path
        Detail::t_mainThread = true;
    }
    // SWG_W35_01_ALTERNATE flips fastObjectWork the same way, only when it is on in the configuration
    const bool alternateWorkAsked = environmentIsOne("SWG_W35_01_ALTERNATE");
    m.alternateObjectWork = alternateWorkAsked && Detail::s_objectWork;
    if (alternateWorkAsked && !m.alternateObjectWork)
        Log::write("SWG_W35_01_ALTERNATE ignored: fastObjectWork is off in the configuration, every window runs the v1.0 path");
    if (m.alternateObjectWork)
    {
        Detail::s_objectWork = false;   // the first window runs the v1.0 path
        Detail::t_mainThread = true;
    }
    Log::write("statistics every %.2f s (SWG_W34_01_STATS)%s%s%s", seconds,
               m.alternate ? ", fastAlters flips at every window, off first (SWG_W34_01_ALTERNATE)" : "",
               m.alternateObjectWork ? ", fastObjectWork flips at every window, off first (SWG_W35_01_ALTERNATE)" : "",
               Detail::s_counting ? ", the work counters (SWG_W35_01_COUNTS)" : "");
}

void FastAlters::beginAlterPass()
{
    if (!Detail::s_measuring)
        return;
    QueryPerformanceCounter(&measurement().passStart);
}

void FastAlters::endAlterPass()
{
    if (!Detail::s_measuring)
        return;
    Measurement &m = measurement();
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    m.alterTicks += now.QuadPart - m.passStart.QuadPart;
}

void FastAlters::endFrame()
{
    if (!Detail::s_measuring)
        return;
    Measurement &m = measurement();
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    if (!m.started)
    {
        startWindow(m, now);
        return;
    }
    ++m.frames;
    const double seconds = static_cast<double>(now.QuadPart - m.windowStart.QuadPart) / static_cast<double>(m.frequency.QuadPart);
    if (seconds < m.windowSeconds)
        return;
    const double frames = m.frames > 0 ? static_cast<double>(m.frames) : 1.0;
    const double cpuMs = static_cast<double>(threadCpu() - m.threadCpuAtWindowStart) / 10000.0;
    const double alterMs = 1000.0 * static_cast<double>(m.alterTicks) / static_cast<double>(m.frequency.QuadPart);
    Log::write("statistics: %u frames in %.3f s, fastAlters %d, per frame: frame %.3f ms, main thread cpu %.3f ms, alter pass %.3f ms, objects altered %.1f "
               "| verify %llu checks, %llu mismatches, fastObjectWork %d",
               m.frames, seconds, Detail::s_on ? 1 : 0, 1000.0 * seconds / frames, cpuMs / frames, alterMs / frames,
               static_cast<double>(Detail::s_objectsAltered - m.objectsAtWindowStart) / frames,
               static_cast<unsigned long long>(s_verifyChecks - m.checksAtWindowStart), static_cast<unsigned long long>(s_verifyMismatches - m.mismatchesAtWindowStart),
               Detail::s_objectWork ? 1 : 0);
    if (Detail::s_counting)
    {
        // the work counters of the window, per frame
        std::string text;
        for (int i = 0; i < WC_count; ++i)
        {
            char item[96];
            std::snprintf(item, sizeof(item), "%s%s %.1f", i ? ", " : "", s_workCounterNames[i],
                          static_cast<double>(Detail::s_workCounts[i] - m.workAtWindowStart[i]) / frames);
            text += item;
        }
        Log::write("work per frame: %s", text.c_str());
    }
    if (Detail::s_census && !s_censusWindow.empty())
    {
        std::vector<std::pair<uint64_t, std::string> > classes;
        for (std::map<std::string, CensusEntry>::const_iterator i = s_censusWindow.begin(); i != s_censusWindow.end(); ++i)
            classes.push_back(std::make_pair(i->second.kinds[0] + i->second.kinds[1] + i->second.kinds[2] + i->second.kinds[3], i->first));
        std::sort(classes.rbegin(), classes.rend());
        std::string text;
        for (size_t i = 0; i < classes.size() && i < 12; ++i)
        {
            const CensusEntry &entry = s_censusWindow[classes[i].second];
            char item[256];
            std::snprintf(item, sizeof(item), "%s%s %.1f (next frame %.1f, later %.1f, keep %.1f, kill %.1f)", i ? ", " : "", classes[i].second.c_str(),
                          static_cast<double>(classes[i].first) / frames, static_cast<double>(entry.kinds[0]) / frames, static_cast<double>(entry.kinds[1]) / frames,
                          static_cast<double>(entry.kinds[2]) / frames, static_cast<double>(entry.kinds[3]) / frames);
            text += item;
        }
        Log::write("census per frame: %s", text.c_str());
        s_censusWindow.clear();
    }
    if (m.alternate)
        Detail::s_on = !Detail::s_on;   // takes effect at the next alter pass (AlterScheduler reads it when a pass begins)
    if (m.alternateObjectWork)
        Detail::s_objectWork = !Detail::s_objectWork;   // between frames (the next alter pass runs with it)
    startWindow(m, now);
}
