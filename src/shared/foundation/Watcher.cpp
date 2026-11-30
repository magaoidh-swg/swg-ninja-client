// Watcher.cpp -- WatchedByList and its vector pool. See Watcher.h.
#include "Watcher.h"
#include "ExitChain.h"

#include <mutex>

namespace
{
    // 60: begin/end/cap of a vector<vector*> acting as a pool; limit 0x100 retained vectors.
    std::vector<std::vector<BaseWatcher *> *> &pool()
    {
        static std::vector<std::vector<BaseWatcher *> *> *p = new std::vector<std::vector<BaseWatcher *> *>;
        return *p;
    }
    const size_t kPoolRetainLimit = 0x100;   // pool kept while size <= 0xff
    const int kPoolRefill = 0x100;           // 0x100 vectors created when the pool runs dry

    std::vector<BaseWatcher *> *acquire()
    {
        std::vector<std::vector<BaseWatcher *> *> &p = pool();
        if (p.empty())
        {
            for (int i = 0; i < kPoolRefill; ++i)
                p.push_back(new std::vector<BaseWatcher *>);
        }
        std::vector<BaseWatcher *> *list = p.back();
        p.pop_back();
        return list;
    }

    void release(std::vector<BaseWatcher *> *list)
    {
        std::vector<std::vector<BaseWatcher *> *> &p = pool();
        if (p.size() >= kPoolRetainLimit)
        {
            delete list;
            return;
        }
        list->clear();
        p.push_back(list);
    }
}

void WatchedByList::install()
{
    ExitChain::add(&WatchedByList::remove, "WatchedByListNamespace::remove", 0, false);
}

void WatchedByList::remove()
{
    std::vector<std::vector<BaseWatcher *> *> &p = pool();
    for (size_t i = 0; i < p.size(); ++i)
        delete p[i];
    p.clear();
}

int WatchedByList::getPooledVectorCount() { return static_cast<int>(pool().size()); }

WatchedByList::WatchedByList() : m_list(nullptr) {}

WatchedByList::~WatchedByList()
{
    clear();
    if (m_list)
    {
        release(m_list);
        m_list = nullptr;
    }
}

void WatchedByList::clear()
{
    if (!m_list)
        return;
    for (size_t i = 0; i < m_list->size(); ++i)
        (*m_list)[i]->clearTarget();
    m_list->clear();
}

void WatchedByList::add(BaseWatcher &watcher)
{
    if (!m_list)
        m_list = acquire();
    m_list->push_back(&watcher);
}

// find, overwrite with the last element, shrink by one.
// (The original does not guard against "not found" -- it then overwrites end() and shrinks; here a miss is a no-op.)
void WatchedByList::remove(BaseWatcher &watcher)
{
    if (!m_list)
        return;
    for (size_t i = 0; i < m_list->size(); ++i)
    {
        if ((*m_list)[i] == &watcher)
        {
            (*m_list)[i] = m_list->back();
            m_list->pop_back();
            return;
        }
    }
}

int WatchedByList::getCount() const { return m_list ? static_cast<int>(m_list->size()) : 0; }

BaseWatcher *WatchedByList::getWatcherForTesting(int index) const
{
    return (m_list && index >= 0 && static_cast<size_t>(index) < m_list->size()) ? (*m_list)[static_cast<size_t>(index)] : nullptr;
}
