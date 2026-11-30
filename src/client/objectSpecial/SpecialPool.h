// SpecialPool.h -- the MemoryBlockManager pattern every class of this library repeats (the original writes it out per class with the MEMORY_BLOCK_MANAGER macros):
//   install:  m_manager = new MemoryBlockManager(<name>, true, <element size>, 0, 0, 0);  then ExitChain::add(<remove function>, <name>, 0, false)
//   new:      m_manager->allocate(false)        delete: if (pointer) m_manager->free(pointer)
// The original dereferences the (NULL) manager when a class is used before its install; the reconstruction reports a fatal error instead.
#ifndef SWG_CLIENT_OBJECTSPECIAL_SPECIALPOOL_H
#define SWG_CLIENT_OBJECTSPECIAL_SPECIALPOOL_H

#include "ExitChain.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"

class SpecialPool
{
public:
    SpecialPool() : m_manager(nullptr) {}

    void install(const char *managerName, int elementSize, bool shared = true, int elementsPerBlock = 0, int minimumBlockCount = 0, int maximumBlockCount = 0)
    {
        m_manager = new MemoryBlockManager(managerName, shared, elementSize, elementsPerBlock, minimumBlockCount, maximumBlockCount);
    }
    void remove()
    {
        delete m_manager;
        m_manager = nullptr;
    }
    bool isInstalled() const { return m_manager != nullptr; }
    void *allocate(const char *what) const
    {
        if (!m_manager)
            Fatal("%s::operator new: not installed", what);
        return m_manager->allocate(false);
    }
    void free(void *pointer) const
    {
        if (pointer && m_manager)
            m_manager->free(pointer);
    }
    const MemoryBlockManager *get() const { return m_manager; }

private:
    MemoryBlockManager *m_manager;
};

#endif
