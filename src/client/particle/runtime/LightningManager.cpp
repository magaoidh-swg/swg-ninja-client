// LightningManager.cpp -- see LightningManager.h.
#include "LightningManager.h"

#include "ExitChain.h"
#include "LightningBolt.h"

#include <vector>

namespace
{
    std::vector<LightningBolt *> *s_bolts = nullptr;
    bool s_installed = false;
    const int kBoltCount = 0x32;
}

void LightningManager::install()
{
    s_installed = true;
    s_bolts = new std::vector<LightningBolt *>;
    s_bolts->reserve(kBoltCount);
    for (int i = 0; i < kBoltCount; ++i)
        s_bolts->push_back(new LightningBolt);
    ExitChain::add(&LightningManager::remove, "LightningManager::remove");
}

void LightningManager::remove()
{
    if (s_bolts)
    {
        for (size_t i = 0; i < s_bolts->size(); ++i)
            delete (*s_bolts)[i];
        delete s_bolts;
        s_bolts = nullptr;
    }
    s_installed = false;
}

bool LightningManager::isInstalled() { return s_installed; }

void LightningManager::alter(float deltaTime)
{
    if (!s_bolts)
        return;
    for (size_t i = 0; i < s_bolts->size(); ++i)
        (*s_bolts)[i]->alter(deltaTime);
}

int LightningManager::getBoltCount() { return kBoltCount; }

const LightningBolt *LightningManager::getBolt(int index)
{
    if (index < 0)
        return (*s_bolts)[0];
    if (index > kBoltCount - 1)
        index = kBoltCount - 1;
    return (*s_bolts)[static_cast<size_t>(index)];
}
