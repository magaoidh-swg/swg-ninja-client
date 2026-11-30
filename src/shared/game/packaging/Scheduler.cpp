// Scheduler.cpp -- see Scheduler.h.
#include "Scheduler.h"

Scheduler::Scheduler() : m_deferred(), m_heap(), m_currentCount(0), m_updating(false)
{
}

Scheduler::~Scheduler()
{
    // every queued entry is popped and freed without being invoked, then the deferred ones
    while (!m_heap.empty())
    {
        deleteEntry(m_heap.front());
        popHeap(m_heap);
    }
    for (size_t i = 0; i < m_deferred.size(); ++i)
        deleteEntry(m_deferred[i]);
    m_deferred.clear();
}

void Scheduler::deleteEntry(Entry *entry)                                                     // clears the entry, then frees it
{
    if (entry)
    {
        entry->callback = nullptr;
        entry->context = nullptr;
        delete entry;
    }
}

void Scheduler::setCallback(Callback callback, const void *context, unsigned long delay)
{
    Entry *const entry = new Entry;                                                           // MemoryBlockManager block + ctor
    entry->expireCount = m_currentCount + delay;
    entry->callback = callback;
    entry->context = context;
    addEntry(entry);
}

void Scheduler::addEntry(Entry *entry)
{
    if (m_updating)
    {
        m_deferred.push_back(entry);
        return;
    }

    // push_back + STLport push_heap with the "greater" comparison on the expire counts (min-heap)
    m_heap.push_back(entry);
    Entry **const first = &m_heap[0];
    Entry *const value = entry;
    int hole = static_cast<int>(m_heap.size()) - 1;
    int parent = (hole - 1) / 2;
    while (hole > 0)
    {
        Entry *const p = first[parent];
        if (p->expireCount <= value->expireCount)
            break;
        first[hole] = p;
        hole = parent;
        parent = (hole - 1) / 2;
    }
    first[hole] = value;
}

void Scheduler::popHeap(std::vector<Entry *> &heap)                                           // the vector's pop_back
{
    Entry **const first = &heap[0];
    const int len = static_cast<int>(heap.size()) - 1;                                        // elements that stay in the heap
    Entry *const value = heap.back();
    first[len] = first[0];                                                                    // the root moves to the freed last place

    int secondChild = 2;
    int hole = 0;
    if (len > secondChild)
    {
        do
        {
            // the right child is taken unless its expire count is strictly greater than the left child's
            int child = secondChild;
            if (first[secondChild]->expireCount > first[secondChild - 1]->expireCount)
                child = secondChild - 1;
            first[hole] = first[child];
            hole = child;
            secondChild = child * 2 + 2;
        } while (secondChild < len);
    }
    if (secondChild == len)
    {
        first[hole] = first[secondChild - 1];
        hole = secondChild - 1;
    }

    if (hole > 0)
    {
        int parent = (hole - 1) / 2;
        for (;;)
        {
            Entry *const p = first[parent];
            if (p->expireCount <= value->expireCount)
                break;
            first[hole] = p;
            hole = parent;
            parent = (hole - 1) / 2;
            if (hole <= 0)
                break;
        }
    }
    first[hole] = value;
    heap.pop_back();
}

void Scheduler::update(unsigned long newCount)
{
    if (m_updating)
        return;

    m_currentCount = newCount;
    m_updating = true;
    while (!m_heap.empty())
    {
        Entry *const top = m_heap.front();
        if (m_currentCount < top->expireCount)
            break;
        if (top->callback)
            top->callback(top->context);
        deleteEntry(top);
        popHeap(m_heap);
    }
    m_updating = false;

    // entries scheduled by callbacks while updating go into the heap now
    for (size_t i = 0; i < m_deferred.size(); ++i)
        addEntry(m_deferred[i]);
    m_deferred.clear();
}
