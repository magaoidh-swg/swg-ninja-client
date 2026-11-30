// Scheduler.h -- a priority queue of (expire count, callback, context) entries that fires the entries whose count has been reached.
//
#ifndef SWG_SHARED_GAME_PACKAGING_SCHEDULER_H
#define SWG_SHARED_GAME_PACKAGING_SCHEDULER_H

#include <vector>

class Scheduler
{
public:
    typedef void (*Callback)(const void *);

    Scheduler();
    ~Scheduler();

    void setCallback(Callback callback, const void *context, unsigned long delay);
    void update(unsigned long newCount);
    unsigned long getCurrentCount() const { return m_currentCount; }                // field +8 (read inline by GameScheduler::alter)

private:
    struct Entry
    {
        unsigned long expireCount;                                                  // +0
        Callback      callback;                                                     // +4
        const void *  context;                                                      // +8
    };

    void addEntry(Entry *entry);
    static void popHeap(std::vector<Entry *> &heap);                                // applied to the whole heap
    static void deleteEntry(Entry *entry);

    Scheduler(const Scheduler &);
    Scheduler &operator=(const Scheduler &);

    std::vector<Entry *> m_deferred;                                                // +0
    std::vector<Entry *> m_heap;                                                    // +4 (queue storage)
    unsigned long        m_currentCount;                                            // +8
    bool                 m_updating;                                                // +0xC
};

#endif
