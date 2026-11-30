// MemoryBlockManagedObject.cpp -- see MemoryBlockManagedObject.h.
#include "MemoryBlockManagedObject.h"

#include "ExitChain.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"

namespace
{
    MemoryBlockManager *s_memoryBlockManager;
}

void MemoryBlockManagedObject::install()
{
    s_memoryBlockManager = new MemoryBlockManager("MemoryBlockManagedObject memoryBlockManager", true, memoryBlockElementSize<MemoryBlockManagedObject>(0xa0), 0, 0, 0);
    ExitChain::add(&MemoryBlockManagedObject::remove, "MemoryBlockManagedObject::remove", 0, false);
}

void MemoryBlockManagedObject::remove()
{
    delete s_memoryBlockManager;
    s_memoryBlockManager = nullptr;
}

bool MemoryBlockManagedObject::isInstalled() { return s_memoryBlockManager != nullptr; }

void *MemoryBlockManagedObject::operator new(size_t)
{
    if (!s_memoryBlockManager)
        Fatal("MemoryBlockManagedObject::operator new: not installed");
    return s_memoryBlockManager->allocate(false);
}

void *MemoryBlockManagedObject::operator new(size_t, void *place) { return place; }

void MemoryBlockManagedObject::operator delete(void *pointer)
{
    if (pointer)
        s_memoryBlockManager->free(pointer);
}

void MemoryBlockManagedObject::operator delete(void *, void *) {}

MemoryBlockManagedObject::MemoryBlockManagedObject() : Object() {}

MemoryBlockManagedObject::~MemoryBlockManagedObject() {}
