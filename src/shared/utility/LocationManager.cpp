// LocationManager.cpp -- see LocationManager.h.
#include "LocationManager.h"

#include "ExitChain.h"
#include "MemoryBlockManager.h"

namespace
{
    MemoryBlockManager *s_nodeMemoryBlockManager = nullptr;
}

void LocationManager::install()
{
    s_nodeMemoryBlockManager = new MemoryBlockManager("Node memoryBlockManager", true, 0x18, 0, 0, 0);
    ExitChain::add(&LocationManager::remove, "LocationManager::remove", 0, false);
}

// no location set can have been loaded (see the header), then deletes the block manager
void LocationManager::remove()
{
    delete s_nodeMemoryBlockManager;
    s_nodeMemoryBlockManager = nullptr;
}

bool LocationManager::isInstalled() { return s_nodeMemoryBlockManager != nullptr; }
MemoryBlockManager *LocationManager::getNodeMemoryBlockManager() { return s_nodeMemoryBlockManager; }
