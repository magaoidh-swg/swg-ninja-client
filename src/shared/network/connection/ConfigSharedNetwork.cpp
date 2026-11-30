// ConfigSharedNetwork.cpp -- see ConfigSharedNetwork.h; storage, loading and getters come from the settings table there.
#include "ConfigSharedNetwork.h"

#include "ConfigFile.h"
#include "ExitChain.h"
#include "Fatal.h"

#include <set>

namespace
{
    const char *const kSection = "SharedNetwork";

    // the block of settings of the original
    struct NetworkSettings
    {
#define SWG_CSN_FIELD(type, Getter, key, fallback, address) type Getter = type();
        SWG_SHARED_NETWORK_SETTINGS(SWG_CSN_FIELD, SWG_CSN_FIELD, )
#undef SWG_CSN_FIELD
        std::set<unsigned short> reservedPorts;   // std::set header
        int clockSyncDelay = 0;
        bool installed = false;
    };

    NetworkSettings g_settings;
    bool g_onExitChain = false;

    void dropInstalledFlag()
    {
        g_settings.installed = false;
        g_onExitChain = false;
    }

    bool readSetting(const ConfigFile &config, const char *key, bool fallback)
    {
        return config.getKeyBool(kSection, key, 0, fallback);
    }

    int readSetting(const ConfigFile &config, const char *key, int fallback)
    {
        return config.getKeyInt(kSection, key, 0, fallback);
    }

    // reservedPort[0], reservedPort[1], ... up to the first value that is not positive (a negative one is still stored)
    void readReservedPorts(const ConfigFile &config)
    {
        g_settings.reservedPorts.clear();
        int index = 0;
        int port = 0;
        do
        {
            port = config.getKeyInt(kSection, "reservedPort", index++, 0);
            if (port == 0)
                break;
            g_settings.reservedPorts.insert(static_cast<unsigned short>(port));
        } while (port > 0);
    }
}

void ConfigSharedNetwork::install(const ConfigFile &config, int clockSyncDelay)
{
#define SWG_CSN_LOAD(type, Getter, key, fallback, address) g_settings.Getter = readSetting(config, key, static_cast<type>(fallback));
    SWG_SHARED_NETWORK_SETTINGS(SWG_CSN_LOAD, SWG_CSN_LOAD, readReservedPorts(config);)
#undef SWG_CSN_LOAD

    g_settings.clockSyncDelay = clockSyncDelay;
    g_settings.installed = true;
    if (!g_onExitChain)
    {
        ExitChain::add(dropInstalledFlag, "ConfigSharedNetwork", 0, false);
        g_onExitChain = true;
    }
}

void ConfigSharedNetwork::installDefaults(int clockSyncDelay)
{
    ConfigFile nothing;
    install(nothing, clockSyncDelay);
}

void ConfigSharedNetwork::remove()
{
    if (g_onExitChain)
        ExitChain::remove(dropInstalledFlag);
    dropInstalledFlag();
}

bool ConfigSharedNetwork::isInstalled()
{
    return g_settings.installed;
}

int ConfigSharedNetwork::getClockSyncDelay()
{
    return g_settings.clockSyncDelay;
}

bool ConfigSharedNetwork::getIsPortReserved(unsigned short port)
{
    return g_settings.reservedPorts.count(port) != 0;
}

// the network thread cannot be combined with TCP; the first query after such a configuration says so and turns it off
bool ConfigSharedNetwork::getUseNetworkThread()
{
    if (g_settings.UseNetworkThread && g_settings.UseTcp)
    {
        Warning("useNetworkThread is unsupported when useTcp is enabled.  useNetworkThread has been disabled.");
        g_settings.UseNetworkThread = false;
    }
    return g_settings.UseNetworkThread;
}

#define SWG_CSN_GETTER(type, Getter, key, fallback, address) \
    type ConfigSharedNetwork::get##Getter() { return g_settings.Getter; }
#define SWG_CSN_NO_GETTER(type, Getter, key, fallback, address)
SWG_SHARED_NETWORK_SETTINGS(SWG_CSN_GETTER, SWG_CSN_NO_GETTER, )
#undef SWG_CSN_NO_GETTER
#undef SWG_CSN_GETTER
