// SetupSharedNetwork.cpp -- see SetupSharedNetwork.h.
#include "SetupSharedNetwork.h"

#include "ConfigSharedNetwork.h"
#include "ExitChain.h"

namespace
{
    bool s_installed = false;
    bool s_exitChainRegistered = false;

    void exitChainRemove()
    {
        s_installed = false;
        s_exitChainRegistered = false;
    }
}

void SetupSharedNetwork::getDefaultClientSetupData(SetupData &data)
{
    // It is extremely important to have this value set up correctly for the client and server: the client must not be able to change it since it
    // influences things like movement validation.
    data.m_clockSyncDelay = 45000;
}

void SetupSharedNetwork::getDefaultServerSetupData(SetupData &data)
{
    data.m_clockSyncDelay = 0;
}

void SetupSharedNetwork::install(const ConfigFile &config, SetupData &setupData)
{
    ConfigSharedNetwork::install(config, setupData.m_clockSyncDelay);
    s_installed = true;
    if (!s_exitChainRegistered)
    {
        ExitChain::add(exitChainRemove, "SetupSharedNetwork", 0, false);
        s_exitChainRegistered = true;
    }
}

bool SetupSharedNetwork::isInstalled()
{
    return s_installed;
}

void SetupSharedNetwork::remove()
{
    if (s_exitChainRegistered)
    {
        ExitChain::remove(exitChainRemove);
        s_exitChainRegistered = false;
    }
    s_installed = false;
}
