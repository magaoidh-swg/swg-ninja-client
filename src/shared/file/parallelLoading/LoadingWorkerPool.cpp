// LoadingWorkerPool.cpp -- see LoadingWorkerPool.h (improvement, no original counterpart).
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "LoadingWorkerPool.h"

namespace
{
    thread_local bool t_isWorker = false;

    void nameThisThread()
    {
        typedef HRESULT(WINAPI * SetThreadDescriptionFunction)(HANDLE, PCWSTR);
        const SetThreadDescriptionFunction setDescription =
            reinterpret_cast<SetThreadDescriptionFunction>(reinterpret_cast<void *>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "SetThreadDescription")));
        if (setDescription)
            setDescription(GetCurrentThread(), L"LoadingWorker");
    }
}

LoadingWorkerPool::LoadingWorkerPool(int threads, int64_t backgroundBudgetBytes)
: m_heldBytes(0), m_budgetBytes(backgroundBudgetBytes), m_tasksRun(0), m_stopping(false)
{
    if (threads < 1)
        threads = 1;
    for (int i = 0; i < threads; ++i)
        m_threads.emplace_back([this]() { run(); });
}

LoadingWorkerPool::~LoadingWorkerPool()
{
    {
        std::lock_guard<std::mutex> lock(m_lock);
        m_stopping = true;
        m_background.clear();
    }
    m_wake.notify_all();
    for (size_t i = 0; i < m_threads.size(); ++i)
        m_threads[i].join();
}

bool LoadingWorkerPool::isWorkerThread() { return t_isWorker; }

void LoadingWorkerPool::submitUrgent(Task task)
{
    {
        std::lock_guard<std::mutex> lock(m_lock);
        m_urgent.push_back(std::move(task));
    }
    m_wake.notify_one();
}

void LoadingWorkerPool::submitBackground(Task task, bool first)
{
    {
        std::lock_guard<std::mutex> lock(m_lock);
        if (m_stopping)
            return;
        if (first)
            m_background.push_front(std::move(task));
        else
            m_background.push_back(std::move(task));
    }
    m_wake.notify_one();
}

void LoadingWorkerPool::clearBackground()
{
    std::deque<Task> dropped;
    {
        std::lock_guard<std::mutex> lock(m_lock);
        dropped.swap(m_background);
    }
    // the tasks are destroyed outside the lock (they may hold the last reference of a job)
}

void LoadingWorkerPool::addHeldBytes(int64_t bytes)
{
    const int64_t before = m_heldBytes.fetch_add(bytes);
    if (bytes < 0 && before >= m_budgetBytes && before + bytes < m_budgetBytes)
    {
        // the budget opened again: wake the threads that wait for background work
        std::lock_guard<std::mutex> lock(m_lock);
        m_wake.notify_all();
    }
}

size_t LoadingWorkerPool::getNumberOfQueuedBackgroundTasks() const
{
    std::lock_guard<std::mutex> lock(m_lock);
    return m_background.size();
}

void LoadingWorkerPool::run()
{
    t_isWorker = true;
    nameThisThread();
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_NORMAL);
    for (;;)
    {
        Task task;
        {
            std::unique_lock<std::mutex> lock(m_lock);
            m_wake.wait(lock, [this]() {
                return !m_urgent.empty() || (m_stopping && m_urgent.empty()) || (!m_background.empty() && m_heldBytes.load() < m_budgetBytes);
            });
            if (!m_urgent.empty())
            {
                task = std::move(m_urgent.front());
                m_urgent.pop_front();
            }
            else if (m_stopping)
                return;
            else
            {
                task = std::move(m_background.front());
                m_background.pop_front();
            }
        }
        task();
        ++m_tasksRun;
    }
}
