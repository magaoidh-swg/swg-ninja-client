// SetupSharedNetwork.h -- install entry point of the sharedNetwork library.
//
#ifndef SWG_NETWORK_CONNECTION_SETUPSHAREDNETWORK_H
#define SWG_NETWORK_CONNECTION_SETUPSHAREDNETWORK_H

class ConfigFile;

class SetupSharedNetwork
{
public:
    struct SetupData
    {
        int m_clockSyncDelay;
    };

public:
    static void getDefaultClientSetupData(SetupData &data);
    static void getDefaultServerSetupData(SetupData &data);

    static void install(const ConfigFile &config, SetupData &setupData);
    static bool isInstalled();
    static void remove();
};

#endif
