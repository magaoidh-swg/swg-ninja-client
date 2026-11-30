// GroundLoadWork.cpp -- see GroundLoadWork.h.
#include "GroundLoadWork.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <xmmintrin.h>

#include "../foundation/X87Precision.h"   // the software x87 control word of x64

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <exception>
#include <mutex>
#include <thread>
#include <vector>

namespace
{
    std::atomic<bool> s_on{false};
    std::atomic<int> s_requestedWorkers{0};

    std::atomic<uint64_t> s_jobs{0};
    std::atomic<uint64_t> s_serialJobs{0};
    std::atomic<uint64_t> s_items{0};
    std::atomic<uint64_t> s_itemsOnWorkers{0};
    std::atomic<uint64_t> s_fpuMismatches{0};

    thread_local bool t_inJob = false;      // this thread runs an item of a job (a pool thread, or the caller of parallelFor)


    struct Job
    {
        int count = 0;
        const std::function<void(int)> *body = nullptr;
        std::atomic<int> next{0};
        GroundLoadWork::FpuState fpu;
        std::mutex errorLock;
        std::exception_ptr error;
    };

    void runItems(Job &job, bool onWorker)
    {
        for (;;)
        {
            const int item = job.next.fetch_add(1);
            if (item >= job.count)
                return;
            try
            {
                (*job.body)(item);
            }
            catch (...)
            {
                std::lock_guard<std::mutex> lock(job.errorLock);
                if (!job.error)
                    job.error = std::current_exception();
            }
            if (onWorker)
                ++s_itemsOnWorkers;
        }
    }

    class Pool
    {
    public:
        explicit Pool(int workers)
        {
            for (int i = 0; i < workers; ++i)
            {
                try
                {
                    m_threads.emplace_back([this]() { run(); });
                }
                catch (...)
                {
                    break;
                }
            }
        }

        int size() const { return static_cast<int>(m_threads.size()); }

        // the caller holds the job lock (one job at a time)
        void runJob(Job &job)
        {
            {
                std::lock_guard<std::mutex> lock(m_lock);
                m_job = &job;
                ++m_generation;
            }
            m_wake.notify_all();
            runItems(job, false);
            std::unique_lock<std::mutex> lock(m_lock);
            m_job = nullptr;                                        // a worker that wakes up now finds no job
            m_done.wait(lock, [this]() { return m_activeWorkers == 0; });
        }

    private:
        void run()
        {
            typedef HRESULT(WINAPI * SetThreadDescriptionFunction)(HANDLE, PCWSTR);
            if (HMODULE kernel = GetModuleHandleW(L"kernel32.dll"))
                if (SetThreadDescriptionFunction describe = reinterpret_cast<SetThreadDescriptionFunction>(reinterpret_cast<void *>(GetProcAddress(kernel, "SetThreadDescription"))))
                    describe(GetCurrentThread(), L"GroundLoadWorker");
            uint64_t seen = 0;
            for (;;)
            {
                Job *job = nullptr;
                {
                    std::unique_lock<std::mutex> lock(m_lock);
                    m_wake.wait(lock, [this, seen]() { return m_job != nullptr && m_generation != seen; });
                    seen = m_generation;
                    job = m_job;
                    ++m_activeWorkers;
                }
                const GroundLoadWork::FpuState saved = GroundLoadWork::captureFpuState();
                GroundLoadWork::applyFpuState(job->fpu);
                const GroundLoadWork::FpuState applied = GroundLoadWork::captureFpuState();
                if (applied.x87ControlWord != job->fpu.x87ControlWord || applied.mxcsr != job->fpu.mxcsr)
                    ++s_fpuMismatches;
                t_inJob = true;
                runItems(*job, true);
                t_inJob = false;
                GroundLoadWork::applyFpuState(saved);
                {
                    std::lock_guard<std::mutex> lock(m_lock);
                    if (--m_activeWorkers == 0)
                        m_done.notify_all();
                }
            }
        }

        std::vector<std::thread> m_threads;
        std::mutex m_lock;
        std::condition_variable m_wake;
        std::condition_variable m_done;
        Job *m_job = nullptr;
        uint64_t m_generation = 0;
        int m_activeWorkers = 0;
    };

    std::mutex s_poolLock;
    Pool *s_pool = nullptr;                 // made at the first job, never destroyed (its threads wait for work until the process ends)
    std::mutex s_jobLock;                   // one job at a time

    int automaticWorkers()
    {
        const unsigned processors = std::thread::hardware_concurrency();
        if (processors <= 1)
            return 0;
        if (processors == 2)
            return 1;
        return static_cast<int>(std::min(4u, processors - 2u));
    }

    Pool *pool()
    {
        std::lock_guard<std::mutex> lock(s_poolLock);
        if (!s_pool)
        {
            const int requested = s_requestedWorkers.load();
            const int workers = requested > 0 ? std::min(requested, 16) : automaticWorkers();
            if (workers > 0)
                s_pool = new Pool(workers);
        }
        return s_pool && s_pool->size() > 0 ? s_pool : nullptr;
    }
}

void GroundLoadWork::setOn(bool on) { s_on.store(on); }
bool GroundLoadWork::isOn() { return s_on.load(); }

int GroundLoadWork::getNumberOfWorkers()
{
    Pool *const workerPool = pool();
    return workerPool ? workerPool->size() : 0;
}

void GroundLoadWork::setNumberOfWorkersForTesting(int workers) { s_requestedWorkers.store(workers); }

GroundLoadWork::FpuState GroundLoadWork::captureFpuState()
{
    FpuState state;
    // x64: the calling thread's x87 control word is the software word of X87Precision.h (what the x87 routines and X87::Rounder compute under); _controlfp_s
    // reports the SSE state there, in the C runtime's encoding, not an x87 word
    state.x87ControlWord = X87::controlWord();
    state.mxcsr = _mm_getcsr();
    return state;
}

void GroundLoadWork::applyFpuState(const FpuState &state)
{
    // x64: a worker computes under the job's software x87 word as an x86 worker does under the job's hardware word
    if (X87::controlWord() != state.x87ControlWord)
        X87::setControlWord(state.x87ControlWord);
    if (_mm_getcsr() != state.mxcsr)
        _mm_setcsr(state.mxcsr);
}

void GroundLoadWork::parallelFor(int count, const std::function<void(int)> &body)
{
    if (count <= 0)
        return;
    s_items += static_cast<uint64_t>(count);
    Pool *const workerPool = t_inJob ? nullptr : pool();
    std::unique_lock<std::mutex> jobLock(s_jobLock, std::defer_lock);
    const bool locked = workerPool && jobLock.try_lock();
    if (!locked)
    {
        ++s_serialJobs;
        for (int i = 0; i < count; ++i)
            body(i);
        return;
    }
    ++s_jobs;
    Job job;
    job.count = count;
    job.body = &body;
    job.fpu = captureFpuState();
    t_inJob = true;
    workerPool->runJob(job);
    t_inJob = false;
    if (job.error)
        std::rethrow_exception(job.error);
}

GroundLoadWork::Statistics GroundLoadWork::getStatistics()
{
    Statistics s;
    s.jobs = s_jobs.load();
    s.serialJobs = s_serialJobs.load();
    s.items = s_items.load();
    s.itemsOnWorkers = s_itemsOnWorkers.load();
    s.fpuMismatches = s_fpuMismatches.load();
    return s;
}
