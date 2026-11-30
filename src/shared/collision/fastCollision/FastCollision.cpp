// FastCollision.cpp -- see FastCollision.h.
#include "FastCollision.h"

#include "ClientImprovements.h"
#include "ConfigFile.h"
#include "Log.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace FastCollision
{
    namespace Detail
    {
        bool s_on = false;
        bool s_verify = false;
        bool s_measuring = false;
        bool s_census = false;
        bool s_recording = false;
        thread_local bool t_mainThread = false;
    }
}

namespace
{
    std::atomic<size_t> s_treeMemory(0);
    uint64_t s_treesBuilt = 0;
    uint64_t s_treeTriangles = 0;
    uint64_t s_treeAlwaysTested = 0;
    double s_buildMilliseconds = 0.0;
    double s_longestBuildMilliseconds = 0.0;
    bool s_budgetLogged = false;

    uint64_t s_verifyChecks = 0;
    uint64_t s_verifyMismatches = 0;

    // the census of a statistics window: one entry per primitive
    struct CensusEntry
    {
        std::string label;
        int triangles = 0;
        uint64_t calls = 0;
        uint64_t looped = 0;
        uint64_t tested = 0;
        uint64_t hits = 0;
    };
    std::map<const void *, CensusEntry> s_census;

    // the measurement window
    struct Measurement
    {
        double windowSeconds = 1.0;
        bool alternate = false;
        LARGE_INTEGER frequency = {};
        LARGE_INTEGER windowStart = {};
        LARGE_INTEGER collideStart = {};
        int depth = 0;
        long long collideTicks = 0;
        unsigned frames = 0;
        uint64_t worldCollides = 0;
        uint64_t primitiveCollides = 0;
        uint64_t looped = 0;
        uint64_t tested = 0;
        uint64_t hits = 0;
        uint64_t threadCpuAtWindowStart = 0;   // 100 ns units
        uint64_t checksAtWindowStart = 0;
        uint64_t mismatchesAtWindowStart = 0;
        bool started = false;
    };

    Measurement &measurement()
    {
        static Measurement m;
        return m;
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
        m.collideTicks = 0;
        m.frames = 0;
        m.worldCollides = 0;
        m.primitiveCollides = 0;
        m.looped = 0;
        m.tested = 0;
        m.hits = 0;
        m.threadCpuAtWindowStart = threadCpu();
        m.checksAtWindowStart = s_verifyChecks;
        m.mismatchesAtWindowStart = s_verifyMismatches;
        m.started = true;
    }

    // ---- recording ----
    FILE *s_recordFile = nullptr;
    uint64_t s_recorded = 0;

    void closeRecording()
    {
        if (s_recordFile)
        {
            std::fflush(s_recordFile);
            std::fclose(s_recordFile);
            s_recordFile = nullptr;
        }
        FastCollision::Detail::s_recording = false;
    }

    uint32_t bitsOf(float value)
    {
        uint32_t bits;
        std::memcpy(&bits, &value, sizeof bits);
        return bits;
    }
}

bool FastCollision::readSetting(const ConfigFile &config)
{
    return ClientImprovements::isOn(config, "fastCollision");
}

void FastCollision::configure(const ConfigFile &config)
{
    const bool on = readSetting(config);
    setOn(on);
    Log::write("fastCollision %s ([ClientImprovements] fastCollision): the mesh collision tests %s", on ? "on" : "off",
               on ? "skip the triangles a bounding volume tree rules out (the same results, bit for bit)" : "run the v1.0 triangle loops");
    installMeasurementFromEnvironment();
}

void FastCollision::setOn(bool on)
{
    Detail::s_on = on;
    Detail::t_mainThread = true;
}

// (the trees are built on the collision thread, but a mesh template may be destroyed on another one: the total is atomic)
bool FastCollision::reserveTreeMemory(size_t bytes)
{
    size_t current = s_treeMemory.load();
    do
    {
        if (current + bytes > cms_memoryBudget)
        {
            if (!s_budgetLogged)
            {
                s_budgetLogged = true;
                Log::write("the collision trees reached their memory budget (%u KB in %llu trees): further meshes keep the v1.0 loops",
                           static_cast<unsigned>(current / 1024u), static_cast<unsigned long long>(s_treesBuilt));
            }
            return false;
        }
    } while (!s_treeMemory.compare_exchange_weak(current, current + bytes));
    return true;
}

void FastCollision::releaseTreeMemory(size_t bytes)
{
    size_t current = s_treeMemory.load();
    while (!s_treeMemory.compare_exchange_weak(current, bytes <= current ? current - bytes : 0))
    {
    }
}

size_t FastCollision::getTreeMemory() { return s_treeMemory.load(); }

void FastCollision::noteTreeBuilt(int triangles, int alwaysTested)
{
    ++s_treesBuilt;
    s_treeTriangles += static_cast<uint64_t>(triangles > 0 ? triangles : 0);
    s_treeAlwaysTested += static_cast<uint64_t>(alwaysTested > 0 ? alwaysTested : 0);
}

uint64_t FastCollision::getTreesBuilt() { return s_treesBuilt; }

void FastCollision::noteTreeBuildTime(double milliseconds)
{
    s_buildMilliseconds += milliseconds;
    s_longestBuildMilliseconds = std::max(s_longestBuildMilliseconds, milliseconds);
}

void FastCollision::setVerifying(bool verify) { Detail::s_verify = verify; }

void FastCollision::noteVerify(bool agreed, const char *what)
{
    ++s_verifyChecks;
    if (agreed)
        return;
    ++s_verifyMismatches;
    if (s_verifyMismatches <= 20)
        Log::write("verify: the fast collision disagrees with the v1.0 loop: %s", what ? what : "?");
}

uint64_t FastCollision::getVerifyChecks() { return s_verifyChecks; }
uint64_t FastCollision::getVerifyMismatches() { return s_verifyMismatches; }

void FastCollision::resetVerifyCounts()
{
    s_verifyChecks = 0;
    s_verifyMismatches = 0;
}

void FastCollision::installMeasurementFromEnvironment()
{
    Measurement &m = measurement();
    if (const char *const verify = std::getenv("SWG_W35_02_VERIFY"))
        if (std::strcmp(verify, "1") == 0 && !Detail::s_verify)
        {
            Detail::s_verify = true;
            Log::write("verification on (SWG_W35_02_VERIFY): every fast collision also runs the v1.0 loop and keeps its result");
        }
    if (const char *const record = std::getenv("SWG_W35_02_RECORD"))
        if (record[0] && !s_recordFile)
        {
            s_recordFile = std::fopen(record, "w");
            if (s_recordFile)
            {
                std::setvbuf(s_recordFile, nullptr, _IOFBF, 1 << 16);
                std::fprintf(s_recordFile, "# w35-02 collide recording: mesh\tprimitive\tstart x y z\tend x y z (float bits)\tquality\ttype\tignoreParameters\n");
                Detail::s_recording = true;
                std::atexit(&closeRecording);
                Log::write("recording the mesh primitive collides to %s (SWG_W35_02_RECORD, at most %llu)", record,
                           static_cast<unsigned long long>(cms_recordLimit));
            }
            else
                Log::write("SWG_W35_02_RECORD: cannot write %s", record);
        }
    const char *const stats = std::getenv("SWG_W35_02_STATS");
    if (!stats || Detail::s_measuring)
        return;
    const double seconds = std::atof(stats);
    if (!(seconds > 0.0))
        return;
    m.windowSeconds = seconds;
    const char *const alternate = std::getenv("SWG_W35_02_ALTERNATE");
    // the A/B windows switch the improvement only when its key is on; with fastCollision=0 or enabled=0 every window runs the original path
    const bool alternateAsked = alternate && std::strcmp(alternate, "1") == 0;
    m.alternate = alternateAsked && Detail::s_on;
    if (alternateAsked && !m.alternate)
        Log::write("SWG_W35_02_ALTERNATE ignored: fastCollision is off in the configuration, every window runs the v1.0 path");
    const char *const census = std::getenv("SWG_W35_02_CENSUS");
    Detail::s_census = census && std::strcmp(census, "1") == 0;
    QueryPerformanceFrequency(&m.frequency);
    Detail::s_measuring = true;
    m.started = false;
    if (m.alternate)
        Detail::s_on = false;   // the first window runs the original path
    Log::write("statistics every %.2f s (SWG_W35_02_STATS)%s%s", seconds,
               m.alternate ? ", fastCollision flips at every window, off first (SWG_W35_02_ALTERNATE)" : "", Detail::s_census ? ", census on" : "");
}

void FastCollision::beginWorldCollide()
{
    if (!Detail::s_measuring)
        return;
    Measurement &m = measurement();
    if (m.depth++ == 0)
        QueryPerformanceCounter(&m.collideStart);
}

void FastCollision::endWorldCollide()
{
    if (!Detail::s_measuring)
        return;
    Measurement &m = measurement();
    if (m.depth <= 0 || --m.depth != 0)
        return;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    m.collideTicks += now.QuadPart - m.collideStart.QuadPart;
    ++m.worldCollides;
}

void FastCollision::notePrimitiveCollide(const void *primitive, const char *label, int triangles, uint64_t looped, uint64_t tested, bool hit)
{
    if (!Detail::s_measuring)
        return;
    Measurement &m = measurement();
    ++m.primitiveCollides;
    m.looped += looped;
    m.tested += tested;
    m.hits += hit ? 1u : 0u;
    if (Detail::s_census)
    {
        CensusEntry &entry = s_census[primitive];
        if (entry.label.empty())
            entry.label = label ? label : "?";
        entry.triangles = triangles;
        ++entry.calls;
        entry.looped += looped;
        entry.tested += tested;
        entry.hits += hit ? 1u : 0u;
    }
}

void FastCollision::endFrame()
{
    if (s_recordFile)
        std::fflush(s_recordFile);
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
    const double collideMs = 1000.0 * static_cast<double>(m.collideTicks) / static_cast<double>(m.frequency.QuadPart);
    Log::write("statistics: %u frames in %.3f s, fastCollision %d, per frame: frame %.3f ms, main thread cpu %.3f ms, world collide %.4f ms, world collides %.1f, "
               "primitive collides %.1f, triangles looped %.1f, triangles tested %.1f, hits %.2f | trees %llu (%u KB, %llu triangles, %llu always tested, built in %.3f ms, "
               "the longest %.3f ms) | verify %llu checks, %llu mismatches",
               m.frames, seconds, Detail::s_on ? 1 : 0, 1000.0 * seconds / frames, cpuMs / frames, collideMs / frames, static_cast<double>(m.worldCollides) / frames,
               static_cast<double>(m.primitiveCollides) / frames, static_cast<double>(m.looped) / frames, static_cast<double>(m.tested) / frames,
               static_cast<double>(m.hits) / frames, static_cast<unsigned long long>(s_treesBuilt), static_cast<unsigned>(s_treeMemory.load() / 1024u),
               static_cast<unsigned long long>(s_treeTriangles), static_cast<unsigned long long>(s_treeAlwaysTested), s_buildMilliseconds, s_longestBuildMilliseconds,
               static_cast<unsigned long long>(s_verifyChecks - m.checksAtWindowStart), static_cast<unsigned long long>(s_verifyMismatches - m.mismatchesAtWindowStart));
    if (Detail::s_census && !s_census.empty())
    {
        std::vector<std::pair<uint64_t, const void *> > order;
        for (std::map<const void *, CensusEntry>::const_iterator i = s_census.begin(); i != s_census.end(); ++i)
            order.push_back(std::make_pair(i->second.looped, i->first));
        std::sort(order.rbegin(), order.rend());
        std::string text;
        for (size_t i = 0; i < order.size() && i < 8; ++i)
        {
            const CensusEntry &entry = s_census[order[i].second];
            char item[512];
            std::snprintf(item, sizeof(item), "%s%s (%d triangles): calls %.1f, looped %.1f, tested %.1f, hits %.2f", i ? "; " : "", entry.label.c_str(), entry.triangles,
                          static_cast<double>(entry.calls) / frames, static_cast<double>(entry.looped) / frames, static_cast<double>(entry.tested) / frames,
                          static_cast<double>(entry.hits) / frames);
            text += item;
        }
        Log::write("census per frame (%u primitives): %s", static_cast<unsigned>(s_census.size()), text.c_str());
        s_census.clear();
    }
    if (m.alternate)
        Detail::s_on = !Detail::s_on;   // the next collide runs the other path
    startWindow(m, now);
}

void FastCollision::recordPrimitiveCollide(const char *meshName, int primitiveIndex, const float start[3], const float end[3], int quality, int type, bool ignoreParameters)
{
    if (!s_recordFile || s_recorded >= cms_recordLimit)
        return;
    ++s_recorded;
    std::fprintf(s_recordFile, "%s\t%d\t%08x %08x %08x\t%08x %08x %08x\t%d\t%d\t%d\n", meshName && meshName[0] ? meshName : "?", primitiveIndex, bitsOf(start[0]),
                 bitsOf(start[1]), bitsOf(start[2]), bitsOf(end[0]), bitsOf(end[1]), bitsOf(end[2]), quality, type, ignoreParameters ? 1 : 0);
}

uint64_t FastCollision::getRecordedCalls() { return s_recorded; }
