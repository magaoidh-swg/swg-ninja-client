// w35_03_work_unit_test.cpp -- shorter ground loads: the shared workers of [ClientImprovements] fastGroundLoad (GroundLoadWork) and
// CollisionBuckets::build's improved path, in-process, without the install.
//
//   1. GroundLoadWork::parallelFor runs every item exactly once, on the workers and the calling thread; a job inside an item, and a job of a second thread while
//      one runs, run on their calling thread alone; an exception of an item is rethrown once every item has finished;
//   2. the workers run a job's items with the calling thread's x87 control word and SSE control register (24 / 53 / 64 bit precision, the four rounding modes,
//      flush to zero): every item reads back the caller's state, and the worker's own state is restored afterwards;
//   3. CollisionBuckets::build with the switch off (the v1.0 loop) and on (the workers) on synthetic meshes -- random triangle soups, long thin meshes, a mesh
//      on the bucket boundaries, a degenerate mesh -- at the client's 24 bit precision and at 53 bits: the same grid, the same buckets, the same boxes and the
//      same indices in the same order; the improved path is taken (statistics) only for meshes of at least cms_minimumParallelTests tests;
//   4. a mesh with an index outside its vertices: both paths throw std::out_of_range (the improved one falls back to the v1.0 loop);
//   5. the time of the two paths on the largest synthetic mesh (printed).
#include "X87Precision.h"   // the x64 control word
#include "CollisionBuckets.h"
#include "GroundLoadWork.h"
#include "IndexedTriangleList.h"
#include "Vector.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <float.h>
#include <xmmintrin.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace
{
    int g_checks = 0;
    int g_failures = 0;

    void check(bool ok, const std::string &what)
    {
        ++g_checks;
        if (!ok)
        {
            ++g_failures;
            if (g_failures <= 40)
                std::printf("FAIL: %s\n", what.c_str());
        }
    }

    // a deterministic generator (the test must not depend on the CRT's rand)
    struct Random
    {
        uint32_t state;
        explicit Random(uint32_t seed) : state(seed ? seed : 1u) {}
        uint32_t next()
        {
            state ^= state << 13;
            state ^= state >> 17;
            state ^= state << 5;
            return state;
        }
        float uniform(float low, float high) { return low + (high - low) * static_cast<float>(next() & 0xffffffu) / 16777216.0f; }
    };

    struct Mesh
    {
        std::string name;
        std::vector<Vector> vertices;
        std::vector<int32_t> indices;
    };

    Mesh soup(const char *name, uint32_t seed, int triangles, const Vector &low, const Vector &high, float size)
    {
        Mesh m;
        m.name = name;
        Random r(seed);
        for (int t = 0; t < triangles; ++t)
        {
            const Vector c(r.uniform(low.x, high.x), r.uniform(low.y, high.y), r.uniform(low.z, high.z));
            for (int k = 0; k < 3; ++k)
            {
                m.vertices.push_back(Vector(c.x + r.uniform(-size, size), c.y + r.uniform(-size, size), c.z + r.uniform(-size, size)));
                m.indices.push_back(static_cast<int32_t>(m.vertices.size() - 1));
            }
        }
        return m;
    }

    // a grid of quads whose corners lie exactly on the buckets' boundaries (span 40 -> 5 buckets of 8 along each axis)
    Mesh boundaries()
    {
        Mesh m;
        m.name = "bucket boundaries";
        for (int i = 0; i <= 5; ++i)
            for (int j = 0; j <= 5; ++j)
                m.vertices.push_back(Vector(8.0f * static_cast<float>(i), 8.0f * static_cast<float>(j), 4.0f * static_cast<float>((i + j) % 3)));
        for (int i = 0; i < 5; ++i)
            for (int j = 0; j < 5; ++j)
            {
                const int a = i * 6 + j, b = a + 1, c = a + 6, d = c + 1;
                const int quad[6] = { a, b, c, b, d, c };
                for (int k = 0; k < 6; ++k)
                    m.indices.push_back(quad[k]);
            }
        // repeat the sheet so that the mesh needs enough tests for the workers
        const size_t base = m.indices.size();
        for (int copy = 0; copy < 40; ++copy)
            for (size_t k = 0; k < base; ++k)
                m.indices.push_back(m.indices[k]);
        return m;
    }

    struct Snapshot
    {
        bool built = false;
        unsigned x = 0, y = 0, z = 0;
        Vector sizeOfNode;
        std::vector<uint32_t> words;   // every bucket: present, its box (bits) and its indices
    };

    uint32_t bitsOf(float value)
    {
        uint32_t u;
        std::memcpy(&u, &value, 4);
        return u;
    }

    Snapshot snapshotOf(const CollisionBuckets &b)
    {
        Snapshot s;
        s.built = b.isBuilt();
        s.x = b.getBucketsAlongX();
        s.y = b.getBucketsAlongY();
        s.z = b.getBucketsAlongZ();
        s.sizeOfNode = b.getSizeOfNode();
        for (unsigned i = 0; i < s.x; ++i)
            for (unsigned j = 0; j < s.y; ++j)
                for (unsigned k = 0; k < s.z; ++k)
                {
                    AxialBox box;
                    const std::vector<int> *list = b.getBucket(i, j, k, &box);
                    s.words.push_back(list ? 1u : 0u);
                    if (!list)
                        continue;
                    s.words.push_back(bitsOf(box.getMin().x));
                    s.words.push_back(bitsOf(box.getMin().y));
                    s.words.push_back(bitsOf(box.getMin().z));
                    s.words.push_back(bitsOf(box.getMax().x));
                    s.words.push_back(bitsOf(box.getMax().y));
                    s.words.push_back(bitsOf(box.getMax().z));
                    s.words.push_back(static_cast<uint32_t>(list->size()));
                    for (size_t n = 0; n < list->size(); ++n)
                        s.words.push_back(static_cast<uint32_t>((*list)[n]));
                }
        return s;
    }

    bool same(const Snapshot &a, const Snapshot &b)
    {
        return a.built == b.built && a.x == b.x && a.y == b.y && a.z == b.z && bitsOf(a.sizeOfNode.x) == bitsOf(b.sizeOfNode.x) &&
               bitsOf(a.sizeOfNode.y) == bitsOf(b.sizeOfNode.y) && bitsOf(a.sizeOfNode.z) == bitsOf(b.sizeOfNode.z) && a.words == b.words;
    }

    void boundsOf(const Mesh &m, Vector &low, Vector &high)
    {
        low = high = m.vertices.empty() ? Vector(0.0f, 0.0f, 0.0f) : m.vertices[0];
        for (size_t i = 0; i < m.vertices.size(); ++i)
        {
            const Vector &v = m.vertices[i];
            low = Vector(std::min(low.x, v.x), std::min(low.y, v.y), std::min(low.z, v.z));
            high = Vector(std::max(high.x, v.x), std::max(high.y, v.y), std::max(high.z, v.z));
        }
    }

    // build the buckets of `m` with the switch as given; the time of the build in *ms
    Snapshot build(const Mesh &m, bool on, double *ms = nullptr)
    {
        IndexedTriangleList list;
        list.getVertices() = m.vertices;
        list.getIndices() = m.indices;
        Vector low, high;
        boundsOf(m, low, high);
        GroundLoadWork::setOn(on);
        CollisionBuckets buckets(&list);
        const auto start = std::chrono::steady_clock::now();
        buckets.build(low, high);
        if (ms)
            *ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        GroundLoadWork::setOn(false);
        return snapshotOf(buckets);
    }

    __declspec(noinline) unsigned short x87Word()
    {
#if defined(_M_X64)
        return X87::hardwareControlWord();   // the software word of the x64 build
#else
        unsigned short w = 0;
        __asm { fnstcw w }
        return w;
#endif
    }

    __declspec(noinline) void setX87Word(unsigned short w)
    {
#if defined(_M_X64)
        X87::setControlWord(w);
#else
        __asm { fldcw w }
#endif
    }

    void testParallelFor()
    {
        std::printf("-- 1. parallelFor\n");
        const int workers = GroundLoadWork::getNumberOfWorkers();
        std::printf("workers: %d\n", workers);
        check(workers >= 1, "the pool has at least one worker on this machine");
        for (int count : { 1, 2, 7, 64, 1000, 10007 })
        {
            std::vector<std::atomic<int> > runs(static_cast<size_t>(count));
            for (auto &r : runs)
                r.store(0);
            std::mutex threadsLock;
            std::set<DWORD> threads;
            GroundLoadWork::parallelFor(count, [&](int i) {
                runs[static_cast<size_t>(i)].fetch_add(1);
                {
                    std::lock_guard<std::mutex> lock(threadsLock);
                    threads.insert(GetCurrentThreadId());
                }
                // about 20 microseconds of work, so that the workers wake up while the caller still has items
                volatile double v = 1.0;
                for (int k = 0; k < 4000; ++k)
                    v = v * 1.0000001 + 1e-9;
            });
            bool once = true;
            for (auto &r : runs)
                once = once && r.load() == 1;
            check(once, "every item of a job of " + std::to_string(count) + " runs exactly once");
            if (count >= 1000)
                check(threads.size() >= 2, "a job of " + std::to_string(count) + " items runs on more than one thread (" + std::to_string(threads.size()) + ")");
        }
        // a job inside an item runs on the item's thread alone
        {
            std::atomic<int> inner{0};
            std::atomic<int> wrongThread{0};
            GroundLoadWork::parallelFor(8, [&](int) {
                const DWORD outer = GetCurrentThreadId();
                GroundLoadWork::parallelFor(10, [&](int) {
                    inner.fetch_add(1);
                    if (GetCurrentThreadId() != outer)
                        wrongThread.fetch_add(1);
                });
            });
            check(inner.load() == 80 && wrongThread.load() == 0, "a job inside an item runs its items on the item's thread");
        }
        // two threads begin jobs at the same time: both complete, every item once
        {
            std::atomic<int> a{0}, b{0};
            std::thread other([&]() {
                for (int round = 0; round < 50; ++round)
                    GroundLoadWork::parallelFor(200, [&](int) { b.fetch_add(1); });
            });
            for (int round = 0; round < 50; ++round)
                GroundLoadWork::parallelFor(200, [&](int) { a.fetch_add(1); });
            other.join();
            check(a.load() == 10000 && b.load() == 10000, "jobs of two threads at once: every item once");
        }
        // an exception of an item is rethrown after every item ran
        {
            std::atomic<int> ran{0};
            bool thrown = false;
            try
            {
                GroundLoadWork::parallelFor(500, [&](int i) {
                    ran.fetch_add(1);
                    if (i == 123)
                        throw std::out_of_range("item 123");
                });
            }
            catch (const std::out_of_range &e)
            {
                thrown = std::strcmp(e.what(), "item 123") == 0;
            }
            check(thrown, "the item's exception is rethrown by parallelFor");
            check(ran.load() == 500, "every item ran before the rethrow");
        }
    }

    void testFpuState()
    {
        std::printf("-- 2. the workers run with the caller's x87 / SSE state\n");
        const unsigned short savedWord = x87Word();
        const unsigned int savedCsr = _mm_getcsr();
        const unsigned short words[] = {
            static_cast<unsigned short>((savedWord & 0xf0ffu) | 0x003fu),          // 24 bit, nearest (the client's FloatingPointUnit::install)
            static_cast<unsigned short>((savedWord & 0xf0ffu) | 0x023fu),          // 53 bit
            static_cast<unsigned short>((savedWord & 0xf0ffu) | 0x033fu),          // 64 bit
            static_cast<unsigned short>((savedWord & 0xf0ffu) | 0x043fu),          // 24 bit, round down
            static_cast<unsigned short>((savedWord & 0xf0ffu) | 0x0e3fu),          // 53 bit, round toward zero
        };
        const unsigned int csrs[] = { savedCsr, (savedCsr & ~0x6000u) | 0x2000u, savedCsr | 0x8040u };   // nearest; round down; flush to zero + denormals are zero
        int combinations = 0;
        for (unsigned short word : words)
            for (unsigned int csr : csrs)
            {
                setX87Word(word);
                _mm_setcsr(csr);
                std::atomic<int> wrong{0};
                std::atomic<int> onOtherThreads{0};
                const DWORD caller = GetCurrentThreadId();
                GroundLoadWork::parallelFor(400, [&](int) {
                    if (x87Word() != word || _mm_getcsr() != csr)
                        wrong.fetch_add(1);
                    if (GetCurrentThreadId() != caller)
                        onOtherThreads.fetch_add(1);
                    // a little work, so that the workers take items too
                    volatile double v = 1.0;
                    for (int k = 0; k < 2000; ++k)
                        v = v * 1.0000001 + 1e-9;
                });
                setX87Word(savedWord);
                _mm_setcsr(savedCsr);
                char what[160];
                std::snprintf(what, sizeof(what), "x87 word %04x, mxcsr %08x: every item ran with the caller's state (%d wrong, %d items on workers)", word, csr,
                              wrong.load(), onOtherThreads.load());
                check(wrong.load() == 0, what);
                ++combinations;
            }
        check(combinations == 15, "15 x87 / SSE combinations");
        check(GroundLoadWork::getStatistics().fpuMismatches == 0, "no worker failed to take the job's x87 / SSE state");
        // the workers' own state is restored after a job: a job at the default state reads the default state
        {
            std::atomic<int> wrong{0};
            GroundLoadWork::parallelFor(200, [&](int) {
                if (x87Word() != savedWord || _mm_getcsr() != savedCsr)
                    wrong.fetch_add(1);
            });
            check(wrong.load() == 0, "a job after those runs with the caller's (default) state again");
        }
        std::printf("captureFpuState: x87 %04x mxcsr %08x\n", GroundLoadWork::captureFpuState().x87ControlWord, GroundLoadWork::captureFpuState().mxcsr);
    }

    void testBuckets()
    {
        std::printf("-- 3. CollisionBuckets::build, the v1.0 loop against the workers\n");
        std::vector<Mesh> meshes;
        meshes.push_back(soup("small soup (v1.0 loop on both)", 7, 40, Vector(0, 0, 0), Vector(30, 30, 30), 3.0f));
        meshes.push_back(soup("room", 11, 2500, Vector(-40, 0, -40), Vector(40, 12, 40), 2.5f));
        meshes.push_back(soup("station", 13, 9000, Vector(-600, -300, -600), Vector(600, 300, 600), 30.0f));
        meshes.push_back(soup("long thin", 17, 3000, Vector(0, 0, 0), Vector(900, 2, 3), 1.5f));
        meshes.push_back(soup("big triangles", 19, 600, Vector(-90, -90, -90), Vector(90, 90, 90), 60.0f));
        meshes.push_back(boundaries());
        {
            Mesh flat;
            flat.name = "degenerate (zero area triangles)";
            Random r(23);
            for (int t = 0; t < 2000; ++t)
            {
                const Vector p(r.uniform(0, 80), r.uniform(0, 80), r.uniform(0, 80));
                flat.vertices.push_back(p);
                flat.vertices.push_back(p);
                flat.vertices.push_back(Vector(p.x + 1.0f, p.y, p.z));
                for (int k = 0; k < 3; ++k)
                    flat.indices.push_back(static_cast<int32_t>(flat.vertices.size() - 3 + static_cast<size_t>(k)));
            }
            meshes.push_back(flat);
        }
        const unsigned short savedWord = x87Word();
        const unsigned short precisions[2] = { static_cast<unsigned short>((savedWord & 0xfcffu)), static_cast<unsigned short>((savedWord & 0xfcffu) | 0x0200u) };
        const char *const precisionNames[2] = { "24 bit", "53 bit" };
        for (int p = 0; p < 2; ++p)
        {
            setX87Word(precisions[p]);
            for (const Mesh &m : meshes)
            {
                const CollisionBuckets::BuildStatistics before = CollisionBuckets::getBuildStatistics();
                const Snapshot off = build(m, false);
                const CollisionBuckets::BuildStatistics middle = CollisionBuckets::getBuildStatistics();
                const Snapshot on = build(m, true);
                const CollisionBuckets::BuildStatistics after = CollisionBuckets::getBuildStatistics();
                const unsigned long long tests = static_cast<unsigned long long>(m.indices.size() / 3) * off.x * off.y * off.z;
                size_t filled = 0, indices = 0;
                for (size_t w = 0; w < off.words.size();)
                {
                    if (!off.words[w++])
                        continue;
                    ++filled;
                    w += 6;
                    const uint32_t n = off.words[w++];
                    indices += n;
                    w += n;
                }
                std::printf("%-6s %-34s %5zu faces, %u x %u x %u buckets (%zu filled, %zu indices), %llu tests\n", precisionNames[p], m.name.c_str(), m.indices.size() / 3, off.x,
                            off.y, off.z, filled, indices, tests);
                check(same(off, on), std::string(precisionNames[p]) + " " + m.name + ": the same buckets on both paths");
                check(middle.parallelBuilds == before.parallelBuilds, m.name + ": the switch off never uses the workers");
                const bool expectWorkers = tests >= CollisionBuckets::cms_minimumParallelTests && off.x * off.y * off.z >= 2;
                check((after.parallelBuilds - middle.parallelBuilds == 1) == expectWorkers,
                      m.name + (expectWorkers ? ": the switch on uses the workers" : ": a small mesh stays on the v1.0 loop"));
            }
        }
        setX87Word(savedWord);
    }

    void testBadIndex()
    {
        std::printf("-- 4. an index outside the vertices\n");
        Mesh m = soup("bad index", 29, 3000, Vector(0, 0, 0), Vector(200, 50, 200), 4.0f);
        m.indices[m.indices.size() / 2] = static_cast<int32_t>(m.vertices.size() + 5);
        for (int on = 0; on < 2; ++on)
        {
            bool thrown = false;
            try
            {
                build(m, on != 0);
            }
            catch (const std::out_of_range &)
            {
                thrown = true;
            }
            check(thrown, std::string("std::out_of_range with the switch ") + (on ? "on" : "off"));
        }
    }

    void testTime()
    {
        std::printf("-- 5. time\n");
        const Mesh m = soup("station (timing)", 31, 12000, Vector(-700, -300, -700), Vector(700, 300, 700), 35.0f);
        double offMs[3] = {}, onMs[3] = {};
        for (int round = 0; round < 3; ++round)
        {
            build(m, false, &offMs[round]);
            build(m, true, &onMs[round]);
        }
        const double off = std::min(offMs[0], std::min(offMs[1], offMs[2]));
        const double on = std::min(onMs[0], std::min(onMs[1], onMs[2]));
        std::printf("RESULT CollisionBuckets::build of 12,000 faces: v1.0 loop %.1f / %.1f / %.1f ms, workers %.1f / %.1f / %.1f ms (best %.1f -> %.1f ms, %.2fx)\n", offMs[0],
                    offMs[1], offMs[2], onMs[0], onMs[1], onMs[2], off, on, off / std::max(on, 0.001));
        check(on < off, "the workers build the large mesh faster than the v1.0 loop");
    }
}

int main()
{
    testParallelFor();
    testFpuState();
    testBuckets();
    testBadIndex();
    testTime();
    std::printf("w35_03_work_unit_test: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
