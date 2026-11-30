// ExitChain.cpp -- see ExitChain.h for the entry layout and ordering rules.
#include "ExitChain.h"
#include "PerThreadData.h"
#include "Fatal.h"

// Entry layout from (size 0x14).
struct PerThreadData::ExitChainEntry
{
    ExitChainEntry *m_next;        // +0x00
    ExitChain::Function m_function;// +0x04
    const char *m_name;            // +0x08
    int         m_priority;        // +0x0c
    bool        m_always;          // +0x10
};

namespace
{
    PerThreadData *data()
    {
        PerThreadData *d = PerThreadData::getData();
        if (!d)
            Fatal("ExitChain: PerThreadData is not installed for this thread");
        return d;
    }
}

void ExitChain::add(Function function, const char *debugName, int priority, bool always)
{
    PerThreadData *d = data();
    if (!d)
        return;
    PerThreadData::ExitChainEntry *entry = new PerThreadData::ExitChainEntry;
    entry->m_function = function;
    entry->m_name = debugName;
    entry->m_priority = priority;
    entry->m_always = always;

    PerThreadData::ExitChainEntry *previous = nullptr;
    PerThreadData::ExitChainEntry *scan = d->m_exitChainFirstEntry;
    while (scan && priority < scan->m_priority)
    {
        previous = scan;
        scan = scan->m_next;
    }
    entry->m_next = scan;
    if (previous)
        previous->m_next = entry;
    else
        d->m_exitChainFirstEntry = entry;
}

void ExitChain::remove(Function function)
{
    if (!function)
        return;
    PerThreadData *d = data();
    if (!d)
        return;
    PerThreadData::ExitChainEntry *previous = nullptr;
    for (PerThreadData::ExitChainEntry *scan = d->m_exitChainFirstEntry; scan; previous = scan, scan = scan->m_next)
    {
        if (scan->m_function == function)
        {
            if (previous)
                previous->m_next = scan->m_next;
            else
                d->m_exitChainFirstEntry = scan->m_next;
            delete scan;
            return;
        }
    }
}

bool ExitChain::isRunning()
{
    PerThreadData *d = PerThreadData::getData();
    return d && d->m_exitChainRunning;
}

bool ExitChain::isFataling()
{
    PerThreadData *d = PerThreadData::getData();
    return d && d->m_exitChainFataling;
}

void ExitChain::run()
{
    if (isRunning())
        return;
    PerThreadData *d = data();
    if (!d)
        return;
    d->m_exitChainRunning = true;
    for (;;)
    {
        PerThreadData::ExitChainEntry *entry = d->m_exitChainFirstEntry;
        if (!entry)
            break;
        d->m_exitChainFirstEntry = entry->m_next;
        if (entry->m_always || !isFataling())
            entry->m_function();
        if (!isFataling())
            delete entry;
    }
}

void ExitChain::quit()
{
    run();
}

void ExitChain::fatal()
{
    if (PerThreadData *d = PerThreadData::getData())
    {
        d->m_exitChainFataling = true;
        run();
    }
}
