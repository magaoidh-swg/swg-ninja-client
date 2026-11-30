// w22_01_template_race_test.cpp -- the reference count of a MeshGeneratorTemplate while the asynchronous loader's worker thread pins it.
//
// A Debug run once crashed in ~GroundScene: ~LodMeshGeneratorTemplate released a sub-template that was already freed (access violation reading
// 0xDDDDDDE1 = the freed CrcString's vtable + 4 in MeshGeneratorTemplateList::stopTracking).  The worker thread of the asynchronous loader (threadRoutine) calls
// the bound fetch function of every file record of a request -- for ".mgn" MeshGeneratorTemplateList::asynchronousLoaderFetchNoCreate(name, false):
// under the list's critical section the template is looked up and its count incremented -- and the main thread releases it later (processCallbacks
// -> release).  Meanwhile the main thread fetches and releases the same templates WITHOUT the critical section: fetch is an inline `inc` and
// release is `mov edx, [esi+0x14]; dec edx; mov [esi+0x14], edx` followed by stopTracking.  Two failures follow from that, in the original as well:
//   A  a lost update: the worker's increment and the main thread's unlocked increment / decrement of the same count interleave and one is lost; the count ends one too
//      low (a holder's reference is not counted: the template is freed while the holder -- a LodMeshGeneratorTemplate -- still points at it) or one too high (a leak);
//   B  a resurrection: release drops the count to 0 and, before stopTracking takes the critical section, the worker finds the template in the map and counts its
//      reference; release then erases and deletes it, and the worker's request holds a freed template.
// This test runs the real list code with the real worker-side function (bound through assignAsynchronousLoaderFunctions, the function the loader's worker calls)
// on a second thread, against the main thread's fetch / release, and checks that no update is lost (A) and no template is deleted with a reference held (B).
#include "MeshGeneratorTemplate.h"
#include "CrcStrings.h"
#include "PerThreadData.h"
#include "Tag.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <set>
#include <thread>
#include <vector>

namespace
{
    int s_failures = 0;
#define CHECK(cond, ...)                                                                                     \
    do                                                                                                       \
    {                                                                                                        \
        if (!(cond))                                                                                         \
        {                                                                                                    \
            ++s_failures;                                                                                    \
            std::printf("FAIL %s:%d: %s -- ", __FILE__, __LINE__, #cond);                                    \
            std::printf(__VA_ARGS__);                                                                        \
            std::printf("\n");                                                                               \
            std::fflush(stdout);                                                                             \
        }                                                                                                    \
    } while (0)

    const Tag TAG_RACE = TAG(R, A, C, E);

    std::atomic<int> s_live(0);
    std::atomic<int> s_deletedWithReference(0);
    std::mutex s_deadLock;
    std::set<const void *> s_dead;                            // templates destroyed while a reference was still counted (never released again: that would be a use after free)

    class RaceTemplate : public MeshGeneratorTemplate
    {
    public:
        explicit RaceTemplate(const CrcString &name) : MeshGeneratorTemplate(name)
        {
            ++s_live;
            std::lock_guard<std::mutex> lock(s_deadLock);
            s_dead.erase(this);                               // a new template at the address of a dead one
        }
        int getDetailCount() const override { return 1; }
        const BasicMeshGeneratorTemplate *fetchBasicMeshGeneratorTemplate(int) const override { return nullptr; }
        void preloadAssets() const override {}
        void garbageCollect() const override {}

    protected:
        ~RaceTemplate() override
        {
            if (getReferenceCount() != 0)
            {
                ++s_deletedWithReference;
                std::lock_guard<std::mutex> lock(s_deadLock);
                s_dead.insert(this);
            }
            --s_live;
        }
    };

    MeshGeneratorTemplate *createRaceTemplate(Iff *, const CrcString &name) { return new RaceTemplate(name); }

    bool yes() { return true; }
    MeshAsynchronousLoader::FetchNoCreate s_workerFetch = nullptr;
    MeshAsynchronousLoader::Release s_workerRelease = nullptr;
    void captureBinding(const char *extension, MeshAsynchronousLoader::FetchNoCreate fetch, MeshAsynchronousLoader::Release release)
    {
        if (std::strcmp(extension, "mgn") == 0)
        {
            s_workerFetch = fetch;
            s_workerRelease = release;
        }
    }

    bool isDead(const void *p)
    {
        std::lock_guard<std::mutex> lock(s_deadLock);
        return s_dead.count(p) != 0;
    }

    // A: the worker pins the template `pins` times (as the loader's worker does for every request naming it) while the main thread fetches and releases it without
    // end; the count must then be exactly the main thread's baseline reference plus the pins.
    void testLostUpdates(int run, int pins)
    {
        char fileName[64];
        std::snprintf(fileName, sizeof(fileName), "appearance/mesh/w22_01_race_a%d.race", run);   // a template of its own per run
        const TemporaryCrcString name(fileName, true);
        const MeshGeneratorTemplate *const baseline = MeshGeneratorTemplateList::fetch(name);   // created (asynchronous path: no file), count 1
        CHECK(baseline != nullptr, "the template was not created");
        if (!baseline)
            return;
        std::vector<const void *> held;
        held.reserve(static_cast<size_t>(pins));
        std::atomic<bool> done(false);
        std::thread worker([&]() {
            PerThreadData::threadInstall();                                                   // as the loader's thread does (Thread::threadFunc)
            for (int i = 0; i < pins; ++i)
                held.push_back(s_workerFetch(fileName));                                    // on the worker thread
            done = true;
            PerThreadData::threadRemove();
        });
        long long mainPairs = 0;
        while (!done.load())
        {
            baseline->fetch();                                                                // the inline increment (MeshGenerator's constructor, fetchBasic...)
            baseline->release();
            const MeshGeneratorTemplate *const again = MeshGeneratorTemplateList::fetch(name);
            again->release();
            ++mainPairs;
        }
        worker.join();
        int nonNull = 0;
        for (size_t i = 0; i < held.size(); ++i)
            nonNull += held[i] == baseline ? 1 : 0;
        const int count = baseline->getReferenceCount();
        std::printf("A: %d worker pins, %lld main thread fetch / release pairs meanwhile; count %d (expected %d)\n", nonNull, mainPairs, count, 1 + nonNull);
        std::fflush(stdout);
        CHECK(nonNull == pins, "the worker found the template %d times of %d", nonNull, pins);
        CHECK(count == 1 + nonNull, "lost updates: the count is %d, the holders are %d", count, 1 + nonNull);
        if (count == 1 + nonNull)
        {
            for (size_t i = 0; i < held.size(); ++i)
                if (held[i])
                    s_workerRelease(held[i]);                                                 // processCallbacks: on the main thread
            CHECK(baseline->getReferenceCount() == 1, "count after the worker's references went: %d", baseline->getReferenceCount());
            baseline->release();
            CHECK(MeshGeneratorTemplateList::fetchNoCreate(fileName) == nullptr, "the template is still tracked after its last release");
        }
        else
            std::printf("A: the template is leaked on purpose (its count is wrong: releasing every holder would free it under a holder or never)\n");
    }

    // B: the main thread creates the template and releases its only reference, over and over; the worker pins it whenever it finds it and hands its reference to the
    // main thread, which releases it (the loader's order).  No template may be destroyed with a reference counted.
    void testResurrection(int rounds)
    {
        const TemporaryCrcString name("appearance/mesh/w22_01_race_b.race", true);
        std::mutex queueLock;
        std::deque<const void *> handedOver;
        std::atomic<bool> done(false);
        std::atomic<long long> pins(0);
        std::thread worker([&]() {
            PerThreadData::threadInstall();
            while (!done.load())
            {
                {
                    // the hand-over is bounded, as the loader's request queue is: without the bound the worker's pins outrun the main thread's releases in a slow
                    // (Debug) build, and the queue grows until the address space is gone
                    std::unique_lock<std::mutex> lock(queueLock);
                    if (handedOver.size() >= 4096)
                    {
                        lock.unlock();
                        std::this_thread::yield();
                        continue;
                    }
                }
                if (const void *const p = s_workerFetch("appearance/mesh/w22_01_race_b.race"))
                {
                    ++pins;
                    std::lock_guard<std::mutex> lock(queueLock);
                    handedOver.push_back(p);
                }
#if defined(_DEBUG)
                // (x64 Debug) the Debug runtime's mutex starves the main thread against this spinning worker (minutes instead of seconds); the yield keeps the race
                // not the starvation.  (W64E final) x86 Debug too: under load the starved main thread drains the hand-over queue so rarely that the worker's pins
                // (likely) exhaust the 32-bit Debug heap -- std::terminate, exit code 3 (seen in the integrated tree's Debug runs, alone as well).
                std::this_thread::yield();
#endif
            }
            PerThreadData::threadRemove();
        });
        int deadPins = 0;
        const auto drain = [&]() {
            std::deque<const void *> mine;
            {
                std::lock_guard<std::mutex> lock(queueLock);
                mine.swap(handedOver);
            }
            for (size_t i = 0; i < mine.size(); ++i)
            {
                if (isDead(mine[i]))
                    ++deadPins;                                                               // destroyed under the worker's reference: never touched again
                else
                    s_workerRelease(mine[i]);
            }
        };
        for (int round = 0; round < rounds; ++round)
        {
            const MeshGeneratorTemplate *const t = MeshGeneratorTemplateList::fetch(name);
            if (t)
                t->release();
            if ((round & 63) == 0)
                drain();
        }
        done = true;
        worker.join();
        drain();
        std::printf("B: %d create / release rounds, %lld worker pins; %d templates destroyed with a reference counted (%d of the worker's references dangled)\n", rounds,
                    pins.load(), s_deletedWithReference.load(), deadPins);
        std::fflush(stdout);
        CHECK(s_deletedWithReference.load() == 0, "%d templates were deleted while the worker held a reference", s_deletedWithReference.load());
        CHECK(MeshGeneratorTemplateList::fetchNoCreate("appearance/mesh/w22_01_race_b.race") == nullptr, "the template is still tracked after the last release");
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();                                                                 // ExitChain and the CRC strings use the thread data
    // the real list, with the hooks of the asynchronous loader bound the way AsynchronousLoaderBindings::bindHooks binds them (installed and enabled: a template of a
    // registered asynchronous extension is created without data and never reads a file)
    MeshGeneratorTemplateList::install();
    const TemporaryCrcString extension("race", false);
    CHECK(MeshGeneratorTemplateList::registerMeshGeneratorTemplate(TAG_RACE, &createRaceTemplate, true, extension), "register");
    MeshAsynchronousLoader::isInstalled = &yes;
    MeshAsynchronousLoader::isEnabled = &yes;
    MeshAsynchronousLoader::bindFetchReleaseFunctions = &captureBinding;
    MeshGeneratorTemplateList::assignAsynchronousLoaderFunctions();
    CHECK(s_workerFetch != nullptr && s_workerRelease != nullptr, "assignAsynchronousLoaderFunctions bound nothing");
    if (!s_workerFetch || !s_workerRelease)
        return 1;

    const auto start = std::chrono::steady_clock::now();
    for (int run = 0; run < 3; ++run)
        testLostUpdates(run, 1500000);
    testResurrection(3000000);
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    std::printf("live templates at the end: %d; %.1f s\n", s_live.load(), seconds);
    if (s_failures == 0)
        CHECK(s_live.load() == 0, "%d templates were never freed", s_live.load());
    std::printf("%s (%d failures)\n", s_failures ? "FAILED" : "PASSED", s_failures);
    return s_failures ? 1 : 0;
}
