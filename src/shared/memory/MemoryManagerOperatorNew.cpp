// the global operator new / delete of the client feed the MemoryManager counters
// MemoryManagerOperatorNew.cpp
//
//
// This file is the object library swg_shared_memory_operator_new: replacement global operators must be in an object file of the executable itself (from a static
// library the linker could take the CRT's), so a target links it with target_link_libraries(<exe> PRIVATE swg_shared_memory_operator_new).
// Like the CRT's own operators: a failing allocation calls the new handler until it succeeds or there is none (then std::bad_alloc / nullptr for the nothrow forms).
// Not replaced: the aligned forms (std::align_val_t), which keep the CRT's _aligned_malloc and are not counted.
#include "MemoryManager.h"

#include <cstdlib>
#include <malloc.h>
#include <new>

namespace
{
    void *allocateCounted(size_t size)
    {
        for (;;)
        {
            void *const p = std::malloc(size ? size : 1);
            if (p)
            {
                MemoryManager::noteAllocate(size);
                return p;
            }
            const std::new_handler handler = std::get_new_handler();
            if (!handler)
                return nullptr;
            handler();
        }
    }

    // the static initialiser of this object file: MemoryManager::isCounting() says the counters are fed
    struct CountingInstalled
    {
        CountingInstalled() { MemoryManager::noteCountingInstalled(); }
    } s_countingInstalled;

    void freeCounted(void *p)
    {
        if (!p)
            return;                                           // the original's operator delete ignores a null pointer too
        MemoryManager::noteFree(_msize(p));
        std::free(p);
    }
}

void *operator new(size_t size)
{
    void *const p = allocateCounted(size);
    if (!p)
        throw std::bad_alloc();
    return p;
}

void *operator new[](size_t size)
{
    void *const p = allocateCounted(size);
    if (!p)
        throw std::bad_alloc();
    return p;
}

void *operator new(size_t size, const std::nothrow_t &) noexcept
{
    try
    {
        return allocateCounted(size);
    }
    catch (...)
    {
        return nullptr;                                       // a throwing new handler
    }
}

void *operator new[](size_t size, const std::nothrow_t &) noexcept
{
    try
    {
        return allocateCounted(size);
    }
    catch (...)
    {
        return nullptr;
    }
}

void operator delete(void *p) noexcept { freeCounted(p); }
void operator delete[](void *p) noexcept { freeCounted(p); }
void operator delete(void *p, size_t) noexcept { freeCounted(p); }
void operator delete[](void *p, size_t) noexcept { freeCounted(p); }
void operator delete(void *p, const std::nothrow_t &) noexcept { freeCounted(p); }
void operator delete[](void *p, const std::nothrow_t &) noexcept { freeCounted(p); }
