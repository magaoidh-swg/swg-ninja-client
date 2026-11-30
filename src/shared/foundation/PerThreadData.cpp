// PerThreadData.cpp -- see PerThreadData.h for the layout.
#include "PerThreadData.h"
#include "Fatal.h"

#include <mutex>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace
{
    DWORD s_tlsSlot = TLS_OUT_OF_INDEXES;
    std::recursive_mutex s_lock;                     // critical section (is its pointer)
    std::vector<PerThreadData *> s_allData;          // vector of all per-thread blocks
}

Gate::Gate(bool openInitially)
    : m_event(CreateEventA(nullptr, TRUE, openInitially ? TRUE : FALSE, nullptr))
{
}

Gate::~Gate()
{
    if (m_event)
        CloseHandle(m_event);
}

// SetEvent / ResetEvent, Fatal("SetEvent failed" / "ResetEvent failed") when the call fails
void Gate::open()
{
    if (!SetEvent(m_event))
        Fatal("SetEvent failed");
}
void Gate::close()
{
    if (!ResetEvent(m_event))
        Fatal("ResetEvent failed");
}
bool Gate::isOpen() const { return WaitForSingleObject(m_event, 0) == WAIT_OBJECT_0; }

// WaitForSingleObject(event, INFINITE) until it returns WAIT_OBJECT_0; the third failed retry is fatal ("WaitForSingleObject failed multiple times"
void Gate::wait()
{
    int failures = 0;
    while (WaitForSingleObject(m_event, INFINITE) != WAIT_OBJECT_0)
    {
        if (2 < ++failures)
            Fatal("WaitForSingleObject failed multiple times");
    }
}

PerThreadData *PerThreadData::getData()
{
    if (s_tlsSlot == TLS_OUT_OF_INDEXES)
        return nullptr;
    return static_cast<PerThreadData *>(TlsGetValue(s_tlsSlot));
}

bool PerThreadData::isThreadInstalled() { return getData() != nullptr; }

void PerThreadData::threadInstall()
{
    PerThreadData *data = new PerThreadData;
    data->m_exitChainRunning = false;
    data->m_exitChainFataling = false;
    data->m_exitChainFirstEntry = nullptr;
    data->m_reserved = 0;
    data->m_gate = new Gate(false);
    TlsSetValue(s_tlsSlot, data);

    std::lock_guard<std::recursive_mutex> guard(s_lock);
    s_allData.push_back(data);
}

namespace
{
    // closes the gate, deletes the block and nulls its slot in the global list.
    void freeThreadData(PerThreadData *data)
    {
        if (data->m_gate)
            delete data->m_gate;
        for (size_t i = 0; i < s_allData.size(); ++i)
            if (s_allData[i] == data)
                s_allData[i] = nullptr;
        delete data;
    }
}

void PerThreadData::threadRemove()
{
    std::lock_guard<std::recursive_mutex> guard(s_lock);
    if (PerThreadData *data = getData())
        freeThreadData(data);
    TlsSetValue(s_tlsSlot, nullptr);
}

void PerThreadData::install()
{
    s_tlsSlot = TlsAlloc();
    if (s_tlsSlot == TLS_OUT_OF_INDEXES)
        Fatal("TlsAlloc failed");
    {
        std::lock_guard<std::recursive_mutex> guard(s_lock);
        s_allData.clear();
    }
    threadInstall();
}

void PerThreadData::remove()
{
    {
        std::lock_guard<std::recursive_mutex> guard(s_lock);
        if (getData())
            threadRemove();
        // other threads' blocks that were never removed
        for (size_t i = 0; i < s_allData.size(); ++i)
            if (s_allData[i])
                freeThreadData(s_allData[i]);
        s_allData.clear();
    }
    if (!TlsFree(s_tlsSlot))
        Fatal("TlsFree failed");
    s_tlsSlot = TLS_OUT_OF_INDEXES;
}
