// Callback.cpp -- see Callback.h.
#include "Callback.h"
#include "ExitChain.h"
#include "MemoryBlockManager.h"
#include "UtilityDiag.h"
#include <algorithm>

namespace
{
    MemoryBlockManager *s_memoryBlockManager = 0;

    void removeAtExit() { Callback::remove(); }
}

void Callback::install()
{
    // new MemoryBlockManager("Callback memoryBlockManager", true, 0x14, 0, 0, 0); ExitChain::add(remove, "Callback::remove")
    // element size 0x14 in the original == sizeof(Callback) in release builds (static_assert in Callback.h); sizeof keeps debug builds safe
    s_memoryBlockManager = new MemoryBlockManager("Callback memoryBlockManager", true, static_cast<int>(sizeof(Callback)), 0, 0, 0);
    ExitChain::add(&removeAtExit, "Callback::remove");
}

// if (manager) { ~MemoryBlockManager; operator delete(manager); } manager = 0
void Callback::remove()
{
    delete s_memoryBlockManager;
    s_memoryBlockManager = 0;
}

bool Callback::isInstalled() { return s_memoryBlockManager != 0; }
MemoryBlockManager *Callback::getMemoryBlockManager() { return s_memoryBlockManager; }

// MemoryBlockManager::allocate.  The original dereferences a null manager when
// Callback::install was not called; that is reported here instead of crashing.
void *Callback::operator new(size_t)
{
    if (!s_memoryBlockManager)
        UtilityDiag::fatal("Callback::operator new: Callback::install has not been called");
    return s_memoryBlockManager->allocate(false);
}

void *Callback::operator new(size_t, void *where)
{
    return where;
}

void Callback::operator delete(void *pointer)
{
    if (pointer)
        s_memoryBlockManager->free(pointer);
}

void Callback::operator delete(void *, void *)
{
}

Callback::Callback()
    : m_referenceCount(0), m_receivers(), m_inPerformCallback(false)
{
}

// receivers.end = receivers.begin; release the vector storage
Callback::~Callback()
{
    std::vector<CallbackReceiver *>().swap(m_receivers);
}

void Callback::attachReceiver(CallbackReceiver &receiver)
{
    m_receivers.push_back(&receiver);
}

// std::remove(begin, end, receiver) then erase the tail
void Callback::detachReceiver(CallbackReceiver &receiver)
{
    CallbackReceiver *const value = &receiver;
    m_receivers.erase(std::remove(m_receivers.begin(), m_receivers.end(), value), m_receivers.end());
}

void Callback::performCallback()
{
    m_inPerformCallback = true;
    const size_t count = m_receivers.size();
    for (size_t i = 0; i < count && i < m_receivers.size(); ++i)
    {
        if (m_receivers[i])
            m_receivers[i]->performCallback();
    }
    m_inPerformCallback = false;
}

void Callback::fetch()
{
    ++m_referenceCount;
}

void Callback::release()
{
    if (--m_referenceCount < 1)
    {
        this->~Callback();
        Callback::operator delete(this);
    }
}
