// LoadingWorkerPool.h -- the worker threads of the faster loading (improvement; no original counterpart).
//
// Two queues: urgent tasks (inflating a file the asynchronous loader has read and a callback of the main thread will open soon) run first; background tasks
// (reading ahead the files of the incoming scene) run only while the bytes read ahead and not yet used stay below the budget.  A task runs on one of the
// pool's threads, "LoadingWorker" (THREAD_PRIORITY_NORMAL, as the terrain's chunk worker: a lower priority would let the main thread wait for a task a busy machine never schedules).
// The pool does only stateless work: reading, inflating and scanning bytes.  No task touches a game object, a resource list or the graphics device.
#ifndef SWG_FILE_PARALLELLOADING_LOADINGWORKERPOOL_H
#define SWG_FILE_PARALLELLOADING_LOADINGWORKERPOOL_H

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

class LoadingWorkerPool
{
public:
    typedef std::function<void()> Task;

    LoadingWorkerPool(int threads, int64_t backgroundBudgetBytes);
    ~LoadingWorkerPool();   // drops the queued background tasks, runs the queued urgent ones, joins the threads
    LoadingWorkerPool(const LoadingWorkerPool &) = delete;
    LoadingWorkerPool &operator=(const LoadingWorkerPool &) = delete;

    void submitUrgent(Task task);
    // first: ahead of the queued background tasks (the files a file just read refers to are read next, depth first, as the loaders open them)
    void submitBackground(Task task, bool first = false);
    // drops every queued background task (they are never run)
    void clearBackground();

    // the bytes that background tasks hold (added when a task keeps its result, subtracted when the result is used or dropped)
    void addHeldBytes(int64_t bytes);
    int64_t getHeldBytes() const { return m_heldBytes.load(); }
    int64_t getBudgetBytes() const { return m_budgetBytes; }

    int getNumberOfThreads() const { return static_cast<int>(m_threads.size()); }
    size_t getNumberOfQueuedBackgroundTasks() const;
    uint64_t getNumberOfTasksRun() const { return m_tasksRun.load(); }
    static bool isWorkerThread();

private:
    void run();

    mutable std::mutex m_lock;
    std::condition_variable m_wake;
    std::deque<Task> m_urgent;
    std::deque<Task> m_background;
    std::vector<std::thread> m_threads;
    std::atomic<int64_t> m_heldBytes;
    const int64_t m_budgetBytes;
    std::atomic<uint64_t> m_tasksRun;
    bool m_stopping;
};

#endif
