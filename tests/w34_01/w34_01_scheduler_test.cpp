// w34_01_scheduler_test -- [ClientImprovements] fastAlters: the AlterScheduler's next frame list against the v1.0 schedule map.
//
// A seeded random program submits, removes, scripts and alters a pool of objects (the same kind of program as tests/object/object_alter_scheduler_test, whose
// list model checks the v1.0 rules).  The program runs four times per seed:
//   v1        FastAlters off (the v1.0 code)
//   fast      FastAlters on
//   verify    FastAlters on with the verification (the scheduler compares every pass's order with a copy of the v1.0 multimap: no disagreement allowed)
//   flipping  the switch flips before every pass (an A/B run of the measurement: the next frame list is left by a fast pass and taken by a v1.0 pass)
// Each run records after every step: the alter / conclude / delete calls with the exact elapsed times, the post alter hook, the scheduler clock, the time since
// the last frame, the whole schedule in order (getScheduleMapSize / getNextScheduleEntry: time and object), the list membership of every live object
// (findObject, findObjectInScheduleTimeMap) and removeObject's answers.  The fast, verify and flipping records must equal the v1.0 record exactly.  The fast runs
// must have used the next frame list (getNextFrameListSizeForTesting), and the v1.0 runs must not.
// The alter results cover the next frame (0 and 0.0004 s, both 0 ticks), delays, keepNoAlter, kill and a negative result (a key before the current time); every
// second object alters again every frame once its script is used up (as the creatures of a crowd do), so the next frame list holds many objects.
#include "TestHarness.h"

#include "AlterResult.h"
#include "AlterScheduler.h"
#include "ConfigSharedObject.h"
#include "FastAlters.h"
#include "MemoryBlockManager.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "PerThreadData.h"
#include "ScheduleData.h"
#include "Transform.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <string>
#include <vector>

namespace
{
    struct Rng
    {
        uint32_t s;
        explicit Rng(uint32_t seed) : s(seed ? seed : 1) {}
        uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
        int below(int n) { return n <= 0 ? 0 : static_cast<int>(next() % static_cast<uint32_t>(n)); }
    };

    std::vector<std::string> *g_record = nullptr;
    std::vector<bool> g_alive;

    void record(const std::string &line)
    {
        if (g_record)
            g_record->push_back(line);
    }

    std::string bitsOf(float value)
    {
        uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        char text[16];
        std::snprintf(text, sizeof(text), "%08x", bits);
        return text;
    }

    class Scripted : public Object
    {
    public:
        // every second object alters again every frame once its script is used up (a creature of a crowd); the others then rest (keepNoAlter)
        explicit Scripted(int tag) : m_tag(tag), m_removeOther(nullptr), m_resubmit(false), m_default((tag % 2) == 0 ? 0.0f : AlterResult::cms_keepNoAlter) {}
        virtual ~Scripted()
        {
            record("d" + std::to_string(m_tag));
            if (m_tag >= 0 && static_cast<size_t>(m_tag) < g_alive.size())
                g_alive[static_cast<size_t>(m_tag)] = false;
        }
        virtual float alter(float elapsed)
        {
            record("a" + std::to_string(m_tag) + ":" + bitsOf(elapsed));
            if (m_removeOther)
            {
                record(std::string("r") + (AlterScheduler::removeObject(*m_removeOther) ? "1" : "0"));
                m_removeOther = nullptr;
            }
            if (m_resubmit)
            {
                AlterScheduler::submitForAlter(*this);
                m_resubmit = false;
            }
            const float result = m_results.empty() ? m_default : m_results.front();
            if (!m_results.empty())
                m_results.pop_front();
            return result;
        }
        virtual void conclude() { record("c" + std::to_string(m_tag)); }

        int m_tag;
        std::deque<float> m_results;
        Object *m_removeOther;
        bool m_resubmit;
        float m_default;
    };

    void hook(float elapsed) { record("h" + bitsOf(elapsed)); }

    enum Mode { M_v1 = 0, M_fast = 1, M_verify = 2, M_flipping = 3 };
    const char *const kModeNames[] = { "v1", "fast", "verify", "flipping" };

    struct RunResult
    {
        std::vector<std::string> lines;
        unsigned largestNextFrameList = 0;
        uint64_t verifyChecks = 0;
        uint64_t verifyMismatches = 0;
    };

    // the scheduler's clock runs on across the runs of a process: every time is recorded relative to the run's start
    AlterScheduler::ScheduleTime g_base = 0;

    void snapshot(std::vector<Scripted *> &objects, RunResult &result)
    {
        std::string line = "t" + std::to_string(AlterScheduler::getCurrentTime() - g_base) + " map";
        const unsigned size = AlterScheduler::getScheduleMapSize();
        for (unsigned k = 0; k < size; ++k)
        {
            AlterScheduler::ScheduleTime time = 0;
            Object *object = nullptr;
            if (!AlterScheduler::getNextScheduleEntry(time, object, k))
            {
                line += " MISSING";
                break;
            }
            line += " " + std::to_string(static_cast<int64_t>(time - g_base)) + ":" + std::to_string(static_cast<Scripted *>(object)->m_tag);
        }
        AlterScheduler::ScheduleTime time = 0;
        Object *object = nullptr;
        line += AlterScheduler::getNextScheduleEntry(time, object, size) ? " BEYOND" : "";
        line += " lists";
        for (size_t i = 0; i < objects.size(); ++i)
            if (g_alive[i])
                line += " " + std::to_string(AlterScheduler::findObject(objects[i])) + (AlterScheduler::findObjectInScheduleTimeMap(objects[i]) ? "m" : "-");
        record(line);
        const unsigned listed = AlterScheduler::getNextFrameListSizeForTesting();
        if (listed > result.largestNextFrameList)
            result.largestNextFrameList = listed;
    }

    RunResult runProgram(uint32_t seed, Mode mode)
    {
        RunResult result;
        g_record = &result.lines;
        Rng rng(seed);
        const int count = 32;
        g_alive.assign(static_cast<size_t>(count), true);
        std::vector<Scripted *> objects;
        for (int i = 0; i < count; ++i)
            objects.push_back(new Scripted(i));
        std::vector<std::deque<float> > scripts(static_cast<size_t>(count));   // what each object's script holds (for the kill hazards)

        FastAlters::setOn(mode != M_v1);
        FastAlters::setVerifying(mode == M_verify);
        FastAlters::resetVerifyCounts();
        AlterScheduler::install();
        AlterScheduler::setPostAlterHookFunction(&hook);
        g_base = AlterScheduler::getCurrentTime();

        for (int step = 0; step < 90; ++step)
        {
            const int op = rng.below(12);
            const int i = rng.below(count);
            if (!g_alive[static_cast<size_t>(i)])
                continue;
            Scripted &object = *objects[static_cast<size_t>(i)];
            if (op < 3)
            {
                if (rng.below(3) == 0)
                    AlterScheduler::setObjectSchedulePhase(object, rng.below(2));
                AlterScheduler::submitForAlter(object);
                record("s" + std::to_string(i));
            }
            else if (op == 3)
                record(std::string("R") + (AlterScheduler::removeObject(object) ? "1" : "0"));
            else if (op < 6)
            {
                // script the next alter calls: mostly "again next frame", as in a crowded scene
                object.m_results.clear();
                const int n = 1 + rng.below(6);
                for (int k = 0; k < n; ++k)
                {
                    const int kind = rng.below(12);
                    float r = 0.0f;
                    if (kind == 0) r = AlterResult::cms_kill;
                    else if (kind == 1) r = AlterResult::cms_keepNoAlter;
                    else if (kind == 2) r = 0.0004f;    // 0.4 ticks: the key is the current time as for 0
                    else if (kind == 3) r = 0.004f;
                    else if (kind == 4) r = 0.5f;
                    else if (kind == 5) r = 0.7f;
                    else if (kind == 6) r = -0.25f;     // a key before the current time (the unsigned sum wraps)
                    object.m_results.push_back(r);
                }
                scripts[static_cast<size_t>(i)] = object.m_results;
                bool kills = false;
                for (size_t q = 0; q < object.m_results.size(); ++q)
                    kills = kills || object.m_results[q] == AlterResult::cms_kill;
                if (kills)
                    for (int q = 0; q < count; ++q)
                        if (objects[static_cast<size_t>(q)]->m_removeOther == &object)
                            objects[static_cast<size_t>(q)]->m_removeOther = nullptr;
                object.m_resubmit = rng.below(6) == 0;
                object.m_removeOther = nullptr;
                if (rng.below(6) == 0)
                {
                    const int other = rng.below(count);
                    bool otherKills = false;
                    for (size_t q = 0; q < scripts[static_cast<size_t>(other)].size(); ++q)
                        otherKills = otherKills || scripts[static_cast<size_t>(other)][q] == AlterResult::cms_kill;
                    if (other != i && g_alive[static_cast<size_t>(other)] && !otherKills)
                        object.m_removeOther = objects[static_cast<size_t>(other)];
                }
            }
            else
            {
                static const float dts[] = { 0.0f, 0.0004f, 0.016f, 0.1f, 0.6f, 2.0f, 0.033f, 0.007f };
                const float dt = dts[rng.below(8)];
                const int style = rng.below(3);
                Object *concludeOne = nullptr;
                if (style == 1)
                {
                    const int c = rng.below(count);
                    bool kills = false;
                    for (size_t q = 0; q < scripts[static_cast<size_t>(c)].size(); ++q)
                        kills = kills || scripts[static_cast<size_t>(c)][q] == AlterResult::cms_kill;
                    if (g_alive[static_cast<size_t>(c)] && !kills)
                        concludeOne = objects[static_cast<size_t>(c)];
                }
                if (mode == M_flipping)
                    FastAlters::setOn(!FastAlters::isOn());
                record("pass " + std::to_string(style) + " " + bitsOf(dt));
                if (style == 0)
                    AlterScheduler::alter(dt);
                else if (style == 1)
                    AlterScheduler::alterAllAndConcludeOne(dt, concludeOne);
                else
                    AlterScheduler::alterAndConclude(dt);
                record("e" + bitsOf(AlterScheduler::getTimeSinceLastFrame()));
                // the scripts the pass used up: the objects' own queues are the truth
                for (int q = 0; q < count; ++q)
                    if (g_alive[static_cast<size_t>(q)])
                        scripts[static_cast<size_t>(q)] = objects[static_cast<size_t>(q)]->m_results;
            }
            snapshot(objects, result);
        }

        for (int i = 0; i < count; ++i)
            if (g_alive[static_cast<size_t>(i)])
            {
                AlterScheduler::removeObject(*objects[static_cast<size_t>(i)]);
                delete objects[static_cast<size_t>(i)];
            }
        AlterScheduler::setPostAlterHookFunction(nullptr);
        AlterScheduler::remove();
        result.verifyChecks = FastAlters::getVerifyChecks();
        result.verifyMismatches = FastAlters::getVerifyMismatches();
        FastAlters::setVerifying(false);
        FastAlters::setOn(false);
        g_record = nullptr;
        return result;
    }

    bool compareRecords(uint32_t seed, const RunResult &v1, const RunResult &other, Mode mode)
    {
        const size_t n = v1.lines.size() < other.lines.size() ? v1.lines.size() : other.lines.size();
        for (size_t k = 0; k < n; ++k)
            if (v1.lines[k] != other.lines[k])
            {
                std::printf("seed %u, %s: line %u differs\n  v1:   %s\n  %s: %s\n", seed, kModeNames[mode], static_cast<unsigned>(k), v1.lines[k].c_str(),
                            kModeNames[mode], other.lines[k].c_str());
                return false;
            }
        if (v1.lines.size() != other.lines.size())
        {
            std::printf("seed %u, %s: %u lines, v1 %u\n", seed, kModeNames[mode], static_cast<unsigned>(other.lines.size()), static_cast<unsigned>(v1.lines.size()));
            return false;
        }
        return true;
    }
}

int main(int argc, char **argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    Transform::install();
    Transform::useSseMultiply(false);
    MemoryBlockManager::install(false);
    ConfigSharedObject::installDefaults();
    Object::install(true);
    ScheduleData::install();

    uint32_t seeds = 300;
    if (argc > 1)
        seeds = static_cast<uint32_t>(std::strtoul(argv[1], nullptr, 10));
    int reported = 0;
    unsigned largestFast = 0;
    uint64_t lines = 0;
    uint64_t verifyChecks = 0;
    for (uint32_t s = 1; s <= seeds; ++s)
    {
        const uint32_t seed = s * 2654435761u + 7u;
        const RunResult v1 = runProgram(seed, M_v1);
        lines += v1.lines.size();
        CHECK_EQ(v1.largestNextFrameList, 0u);   // the v1.0 path never makes the list
        for (int m = M_fast; m <= M_flipping; ++m)
        {
            const RunResult other = runProgram(seed, static_cast<Mode>(m));
            const bool same = compareRecords(seed, v1, other, static_cast<Mode>(m));
            CHECK(same);
            if (!same && ++reported > 5)
            {
                std::printf("w34_01_scheduler_test: too many differences, stopped\n");
                return 1;
            }
            if (m == M_fast && other.largestNextFrameList > largestFast)
                largestFast = other.largestNextFrameList;
            if (m == M_verify)
            {
                CHECK_EQ(other.verifyMismatches, uint64_t(0));
                verifyChecks += other.verifyChecks;
            }
        }
    }
    CHECK(largestFast > 0);      // the fast runs used the next frame list
    CHECK(verifyChecks > 0);     // the verification compared passes
    std::printf("w34_01_scheduler_test: %u seeds x 4 runs, %llu record lines each way, the largest next frame list %u, %llu verified passes; %d checks, %d failures\n",
                seeds, static_cast<unsigned long long>(lines), largestFast, static_cast<unsigned long long>(verifyChecks), TestHarness::checks(),
                TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
