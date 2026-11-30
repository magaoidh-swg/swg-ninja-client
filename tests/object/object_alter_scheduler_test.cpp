// object_alter_scheduler_test -- AlterScheduler (hermetic).
//
// A seeded random program submits, removes and alters a pool of scripted objects.  The expectations come from an independent list based model of the
// scheduling rules:
//   submitForAlter puts the object at the FRONT of its phase's "now" list; a pass moves the schedule map entries that are due to the now lists, moves each phase
//   list to the FRONT of the work list (so the order reverses twice), alters the work list from its head (an object that was already altered this tick by its
//   parent is skipped but stays listed), a kill removes and deletes the object and restarts from the head, an object that did not re-submit itself gets scheduled
//   at now + result * 1000 ticks (keepNoAlter = never, unless the SharedObject config asks for a delay), CS_all concludes everything altered in the pass.
// Compared after every pass: the sequence of alter calls with the exact elapsed times handed to Object::alter, conclude calls, the schedule map content, list
// membership of every object (AlterScheduler::findObject), deletions, the post alter hook and the scheduler clock.
#include "TestHarness.h"

#include "AlterResult.h"
#include "AlterScheduler.h"
#include "ConfigSharedObject.h"
#include "MemoryBlockManager.h"
#include "Object.h"
#include "ObjectExternals.h"
#include "ScheduleData.h"
#include "PerThreadData.h"
#include "Transform.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <list>
#include <map>
#include <set>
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

    struct Event { int tag; char kind; float value; };   // 'a' alter(elapsed), 'c' conclude, 'd' deleted
    std::vector<Event> g_events;
    std::vector<float> g_hookCalls;

    class Scripted : public Object
    {
    public:
        explicit Scripted(int tag) : m_tag(tag), m_removeOther(nullptr), m_resubmit(false) {}
        virtual ~Scripted() { g_events.push_back({ m_tag, 'd', 0.0f }); }
        virtual float alter(float elapsed)
        {
           
            g_events.push_back({ m_tag, 'a', elapsed });
            if (m_removeOther) { AlterScheduler::removeObject(*m_removeOther); m_removeOther = nullptr; }
            if (m_resubmit) { AlterScheduler::submitForAlter(*this); m_resubmit = false; }
            float r = m_results.empty() ? AlterResult::cms_keepNoAlter : m_results.front();
            if (!m_results.empty()) m_results.pop_front();
            return r;
        }
        virtual void conclude() { g_events.push_back({ m_tag, 'c', 0.0f }); }
        int m_tag;
        std::deque<float> m_results;
        Object *m_removeOther;
        bool m_resubmit;
    };

    // ---- model ------------------------------------------------------------------------------------------------------------------------------------
    struct MObj
    {
        Scripted *obj;
        int tag;
        int phase;
        uint64_t mostRecent;
        bool alive;
        bool known;       // has schedule data
        bool inWork, inConclude;
        int inNow;        // phase list index or -1
        bool inMap;
        // script mirrored by the model
        std::deque<float> results;
        int removeOther;  // index or -1
        bool resubmit;
    };

    struct Model
    {
        std::vector<MObj> objs;
        std::list<int> now[2];
        std::list<int> work;
        std::list<int> conclude;
        std::multimap<uint64_t, int> map;
        std::multimap<uint64_t, int>::iterator iter(int) { return map.end(); }
        uint64_t time = 0;
        float elapsed = 0.0f;
        std::vector<Event> expect;
        int noAlterDelay = 0;

        void eraseMap(int i)
        {
            if (!objs[size_t(i)].inMap) return;
            for (auto it = map.begin(); it != map.end(); ++it) if (it->second == i) { map.erase(it); break; }
            objs[size_t(i)].inMap = false;
        }
        void eraseNow(int i)
        {
            for (int p = 0; p < 2; ++p) now[p].remove(i);
            objs[size_t(i)].inNow = -1;
        }
        void addNow(int i)
        {
            eraseMap(i);
            if (objs[size_t(i)].inNow == -1)
            {
                now[objs[size_t(i)].phase].push_front(i);
                objs[size_t(i)].inNow = objs[size_t(i)].phase;
            }
        }
        void addWork(int i)
        {
            if (objs[size_t(i)].inNow != -1) eraseNow(i);
            eraseMap(i);
            if (!objs[size_t(i)].inWork) { work.push_front(i); objs[size_t(i)].inWork = true; }
        }
        void submit(int i)
        {
            MObj &o = objs[size_t(i)];
            if (!o.known) { o.known = true; o.mostRecent = time; }
            addNow(i);
        }
        bool remove(int i)
        {
            MObj &o = objs[size_t(i)];
            if (!o.known) return false;
            bool r = false;
            if (o.inWork) { work.remove(i); o.inWork = false; r = true; }
            if (o.inNow != -1) { eraseNow(i); r = true; }
            if (o.inConclude) { conclude.remove(i); o.inConclude = false; r = true; }
            if (o.inMap) { eraseMap(i); r = true; }
            return r;
        }

        // style: 0 none, 1 one, 2 all
        void pass(float dt, int style, int concludeOne)
        {
            elapsed = dt;
            const uint64_t before = time;
            // the original multiplies in an x87 register (exact product) and truncates with __ftol2: 0.033f * 1000 = 32.9999998 -> 32 ticks
            time += uint64_t(int64_t(double(dt) * 1000.0));
            if (time == before) ++time;
            // due map entries
            while (!map.empty() && map.begin()->first <= time)
            {
                const int i = map.begin()->second;
                addNow(i);
            }
            for (int phase = 0; phase < 2; ++phase)
            {
                std::vector<int> moving(now[phase].begin(), now[phase].end());
                for (size_t k = 0; k < moving.size(); ++k) addWork(moving[k]);
                auto it = work.begin();
                while (it != work.end())
                {
                    const int i = *it;
                    MObj &o = objs[size_t(i)];
                    const float el = 0.001f * static_cast<float>(time - o.mostRecent);
                    const bool already = o.mostRecent == time;
                    float result = 0.0f;
                    if (!already)
                    {
                        o.mostRecent = time;
                        expect.push_back({ o.tag, 'a', el });
                        if (o.removeOther >= 0) { remove(o.removeOther); o.removeOther = -1; }
                        if (o.resubmit) { submit(i); o.resubmit = false; }
                        result = o.results.empty() ? AlterResult::cms_keepNoAlter : o.results.front();
                        if (!o.results.empty()) o.results.pop_front();
                    }
                    // the successor in the work list as it is now
                    auto pos = std::find(work.begin(), work.end(), i);
                    auto nextIt = pos == work.end() ? work.end() : std::next(pos);
                    if (already) { it = nextIt; continue; }
                    if (result == AlterResult::cms_kill)
                    {
                        expect.push_back({ o.tag, 'd', 0.0f });
                        remove(i);
                        o.alive = false;
                        it = work.begin();
                        continue;
                    }
                    work.erase(pos);
                    o.inWork = false;
                    if (style == 2) { conclude.push_front(i); o.inConclude = true; }
                    if (o.inNow == -1)
                    {
                        double eff = result;
                        if (result == AlterResult::cms_keepNoAlter && noAlterDelay > 0) eff = double(noAlterDelay);
                        if (eff != double(AlterResult::cms_keepNoAlter))
                        {
                            eraseMap(i);
                            map.insert({ time + uint64_t(int64_t(eff * 1000.0)), i });
                            o.inMap = true;
                        }
                    }
                    // continue with the element that followed the object when it was altered
                    it = nextIt;
                }
            }
            if (style == 2)
            {
                while (!conclude.empty())
                {
                    const int i = conclude.front();
                    conclude.pop_front();
                    objs[size_t(i)].inConclude = false;
                    expect.push_back({ objs[size_t(i)].tag, 'c', 0.0f });
                }
            }
            else if (style == 1 && concludeOne >= 0 && objs[size_t(concludeOne)].alive)
                expect.push_back({ objs[size_t(concludeOne)].tag, 'c', 0.0f });
        }
    };

    void hook(float elapsed) { g_hookCalls.push_back(elapsed); }

    void runProgram(uint32_t seed, bool withDelay)
    {
        Rng rng(seed);
        g_events.clear();
        g_hookCalls.clear();
        Model m;
        m.noAlterDelay = withDelay ? 2 : 0;
        // the config value is read through ConfigSharedObject; install defaults, then patch via a private accessor is not available: use the real default (0)
        const int count = 10;
        for (int i = 0; i < count; ++i)
        {
            MObj mo;
            mo.obj = new Scripted(i);
            mo.tag = i;
            mo.phase = 0;   // a new ScheduleData starts in phase 0
            mo.mostRecent = 0;
            mo.alive = true;
            mo.known = false;
            mo.inWork = mo.inConclude = mo.inMap = false;
            mo.inNow = -1;
            mo.removeOther = -1;
            mo.resubmit = false;
            m.objs.push_back(mo);
        }
        AlterScheduler::install();
        AlterScheduler::setPostAlterHookFunction(&hook);
        m.time = AlterScheduler::getCurrentTime();

        std::set<int> deleted;
        for (int step = 0; step < 40; ++step)
        {
            const int op = rng.below(10);
            const int i = rng.below(count);
           
            MObj &mo = m.objs[size_t(i)];
            if (!mo.alive) continue;
            if (op < 3)
            {
                // phase must be set before the first submit when the object has no schedule data yet
                if (rng.below(3) == 0)
                {
                    const int p = rng.below(2);
                    AlterScheduler::setObjectSchedulePhase(*mo.obj, p);
                    if (!mo.known) { mo.known = true; mo.mostRecent = m.time; }
                    mo.phase = p;
                }
                AlterScheduler::submitForAlter(*mo.obj);
                m.submit(i);
            }
            else if (op == 3)
            {
                const bool got = AlterScheduler::removeObject(*mo.obj);
                const bool want = m.remove(i);
                CHECK_EQ(got, want);
            }
            else if (op == 4)
            {
                // script the next alter calls of the object
                mo.results.clear();
                mo.obj->m_results.clear();
                const int n = 1 + rng.below(3);
                for (int k = 0; k < n; ++k)
                {
                    const int kind = rng.below(7);
                    float r = AlterResult::cms_keepNoAlter;
                    if (kind == 0) r = AlterResult::cms_kill;
                    else if (kind == 1) r = 0.0f;
                    else if (kind == 2) r = 0.004f;
                    else if (kind == 3) r = 0.5f;
                    else if (kind == 4) r = 1.5f;
                    else if (kind == 5) r = 0.7f;   // 699.99998 ticks: truncated to 699 (a float product would round to 700)
                    mo.results.push_back(r);
                    mo.obj->m_results.push_back(r);
                }
                // nobody may keep a pointer to an object that is about to be killed
                bool killsInScript = false;
                for (size_t q = 0; q < mo.results.size(); ++q) if (mo.results[q] == AlterResult::cms_kill) killsInScript = true;
                if (killsInScript)
                    for (int q = 0; q < count; ++q)
                        if (m.objs[size_t(q)].removeOther == i) { m.objs[size_t(q)].removeOther = -1; m.objs[size_t(q)].obj->m_removeOther = nullptr; }
                mo.resubmit = rng.below(5) == 0;
                mo.obj->m_resubmit = mo.resubmit;
                mo.removeOther = -1;
                mo.obj->m_removeOther = nullptr;
                if (rng.below(5) == 0)
                {
                    const int other = rng.below(count);
                    bool otherKills = false;
                    for (size_t q = 0; q < m.objs[size_t(other)].results.size(); ++q) if (m.objs[size_t(other)].results[q] == AlterResult::cms_kill) otherKills = true;
                    if (other != i && m.objs[size_t(other)].alive && !otherKills)
                    {
                        mo.removeOther = other;
                        mo.obj->m_removeOther = m.objs[size_t(other)].obj;
                    }
                }
            }
            else
            {
                // a pass
                static const float dts[] = { 0.0f, 0.0004f, 0.016f, 0.1f, 0.6f, 2.0f, 0.033f };   // 0.033f: 32.9999998 ticks, truncated to 32
                const float dt = dts[rng.below(7)];
                const int style = rng.below(3);
                int concludeOne = -1;
                if (style == 1)
                {
                    concludeOne = rng.below(count);
                    if (!m.objs[size_t(concludeOne)].alive) concludeOne = -1;
                    // the API is handed a raw pointer: it must not be one the pass is about to delete
                    if (concludeOne >= 0)
                        for (size_t q = 0; q < m.objs[size_t(concludeOne)].results.size(); ++q)
                        {
                            if (m.objs[size_t(concludeOne)].results[q] == AlterResult::cms_kill) { concludeOne = -1; break; }
                        }
                }
                g_events.clear();
                m.expect.clear();
                g_hookCalls.clear();
               
                if (style == 0) AlterScheduler::alter(dt);
                else if (style == 1) AlterScheduler::alterAllAndConcludeOne(dt, concludeOne >= 0 ? m.objs[size_t(concludeOne)].obj : nullptr);
                else AlterScheduler::alterAndConclude(dt);
               
                m.pass(dt, style, concludeOne);
               

                // deletions: the model marks killed objects not alive; objects must not be used afterwards
                {
                    static bool dumped = false;
                    bool same = g_events.size() == m.expect.size();
                    for (size_t k = 0; same && k < g_events.size(); ++k)
                        same = g_events[k].tag == m.expect[k].tag && g_events[k].kind == m.expect[k].kind && (g_events[k].kind != 'a' || g_events[k].value == m.expect[k].value);
                    if (!same && !dumped)
                    {
                        dumped = true;
                        std::printf("seed %u step %d style %d dt %g\n  real:", seed, step, style, dt);
                        for (size_t k = 0; k < g_events.size(); ++k) std::printf(" %c%d(%g)", g_events[k].kind, g_events[k].tag, g_events[k].value);
                        std::printf("\n  want:");
                        for (size_t k = 0; k < m.expect.size(); ++k) std::printf(" %c%d(%g)", m.expect[k].kind, m.expect[k].tag, m.expect[k].value);
                        std::printf("\n");
                    }
                }
                CHECK_EQ(g_events.size(), m.expect.size());
                for (size_t k = 0; k < std::min(g_events.size(), m.expect.size()); ++k)
                {
                    CHECK_EQ(g_events[k].tag, m.expect[k].tag);
                    CHECK_EQ(g_events[k].kind, m.expect[k].kind);
                    if (g_events[k].kind == 'a')
                        CHECK(g_events[k].value == m.expect[k].value);
                }
                CHECK_EQ(g_hookCalls.size(), size_t(1));
                if (!g_hookCalls.empty())
                    CHECK(g_hookCalls[0] == dt);
                CHECK(AlterScheduler::getCurrentTime() == m.time);
                CHECK(AlterScheduler::getTimeSinceLastFrame() == dt);
            }

            // map content and list membership
            CHECK_EQ(AlterScheduler::getScheduleMapSize(), unsigned(m.map.size()));
            {
                std::vector<std::pair<uint64_t, int>> got, want;
                for (unsigned k = 0; k < AlterScheduler::getScheduleMapSize(); ++k)
                {
                    uint64_t t; Object *o;
                    AlterScheduler::getNextScheduleEntry(t, o, k);
                    got.push_back({ t, static_cast<Scripted *>(o)->m_tag });
                }
                for (auto it = m.map.begin(); it != m.map.end(); ++it) want.push_back({ it->first, m.objs[size_t(it->second)].tag });
                CHECK(got == want);
            }
            for (int k = 0; k < count; ++k)
            {
                if (!m.objs[size_t(k)].alive) continue;
                const MObj &o = m.objs[size_t(k)];
                unsigned want = (o.inWork ? 1u : 0u) | (o.inNow != -1 ? 2u : 0u) | (o.inMap ? 4u : 0u);
                CHECK_EQ(AlterScheduler::findObject(o.obj), want);
            }
        }

        // clean up: take every live object out of the scheduler, then delete
        for (int i = 0; i < count; ++i)
            if (m.objs[size_t(i)].alive)
            {
                AlterScheduler::removeObject(*m.objs[size_t(i)].obj);
                delete m.objs[size_t(i)].obj;
            }
        AlterScheduler::setPostAlterHookFunction(nullptr);
        AlterScheduler::remove();
    }
}


int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    Transform::install();
    Transform::useSseMultiply(false);
    MemoryBlockManager::install(false);
    ConfigSharedObject::installDefaults();
    Object::install(true);
    ScheduleData::install();
    if (const char *only = std::getenv("OBJ_SEED"))
    {
        runProgram(static_cast<uint32_t>(std::strtoul(only, nullptr, 10)), false);
        std::printf("done\n");
        return 0;
    }
    for (uint32_t seed = 1; seed <= 400; ++seed)
        runProgram(seed * 2654435761u + 17u, false);
    std::printf("object_alter_scheduler_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
    return TestHarness::failures() == 0 ? 0 : 1;
}
