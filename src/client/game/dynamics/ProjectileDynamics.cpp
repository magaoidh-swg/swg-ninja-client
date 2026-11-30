// ProjectileDynamics.cpp -- see ProjectileDynamics.h.
#include "ProjectileDynamics.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"

namespace
{
    MemoryBlockManager *s_memoryBlockManager;
}

void ProjectileDynamics::install()
{
    s_memoryBlockManager = new MemoryBlockManager("ProjectileDynamics memoryBlockManager", true, memoryBlockElementSize<ProjectileDynamics>(0x18), 0, 0, 0);
    ExitChain::add(&ProjectileDynamics::remove, "ProjectileDynamics::remove", 0, false);
}

void ProjectileDynamics::remove()
{
    delete s_memoryBlockManager;
    s_memoryBlockManager = nullptr;
}

bool ProjectileDynamics::isInstalled() { return s_memoryBlockManager != nullptr; }

void *ProjectileDynamics::operator new(size_t)
{
    if (!s_memoryBlockManager)
        Fatal("ProjectileDynamics::operator new: not installed");
    return s_memoryBlockManager->allocate(false);
}

void *ProjectileDynamics::operator new(size_t, void *place) { return place; }

void ProjectileDynamics::operator delete(void *pointer)
{
    if (!pointer)
        return;
    if (!s_memoryBlockManager)
        Fatal("ProjectileDynamics::operator delete: not installed");
    else
        s_memoryBlockManager->free(pointer);
}

void ProjectileDynamics::operator delete(void *, void *) {}

ProjectileDynamics::ProjectileDynamics(Object *owner) : SimpleDynamics(owner) {}

ProjectileDynamics::~ProjectileDynamics() {}
