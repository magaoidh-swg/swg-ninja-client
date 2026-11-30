// SwgCuiLoginConfig.h -- the login / character-select subset of ConfigClientGame ([ClientGame]) that the SwgCui login screens read, plus the
// "Station.sessionId" key (CuiLoginManager) and the indexed server list of the login screen (SwgCuiLoginScreen).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_LOGIN_SWGCUILOGINCONFIG_H
#define SWG_CLIENT_SWGUSERINTERFACE_LOGIN_SWGCUILOGINCONFIG_H

#include <string>
#include <utility>
#include <vector>

class ConfigFile;

class SwgCuiLoginConfig
{
public:
    SwgCuiLoginConfig();

    // fills every value from `config` (the same keys, sections and defaults as ConfigClientGame::install)
    void load(const ConfigFile &config);

    // the process-wide record (the original keeps these in statics)
    static SwgCuiLoginConfig &get();

    std::string loginServerAddress;          // "loginServerAddress"  default "localhost"
    unsigned short loginServerPort;          // "loginServerPort"  default 0xada5
    std::string loginClientId;               // "loginClientID"  default ""  (the original stores the char* of the key)
    bool autoConnectToLoginServer;
    bool autoConnectToCentralServer;
    bool autoConnectToGameServer;
    bool nextAutoConnectToGameServer;
    std::string avatarName;                  // "avatarName"
    std::string centralServerName;           // "centralServerName"  default "devCluster"
    std::string launcherAvatarName;          // "launcherAvatarName"
    int launcherClusterId;                   // "launcherClusterId"
    int maxPlayersPerCluster;                // "maxPlayersPerCluster"  default 3000
    float connectionTimeout;                 // "connectionTimeout"  default 600.0 (seconds)
    std::string avatarSelection;             // "avatarSelection": the creature template the scene selection starts with, "" = the default
    std::string sessionId;                   // [Station] sessionId, "" when absent

    // ConfigClientUserInterface::install, section [ClientUserInterface] (the getters)
    int connectionServerPingPeriodMs;        // "connectionServerPingPeriodMs"  default 1000
    int connectionServerPingWindow;          // "connectionServerPingWindow"  default 20 (0x14)
    int splashTimeoutSeconds;                // "splashTimeoutSeconds"  default 5
    bool displayLoadingBoxes;                // "displayLoadingBoxes"  default false (show the five load-stage check boxes)

    // the login screen's server list: loginServerAddress0/loginServerPort0, 1, ... (SwgCuiLoginScreen); entries whose port is 0 are skipped but do
    // not end the scan, the scan ends at the first index whose address key is missing
    std::vector<std::pair<std::string, unsigned short> > loginServers;
    void loadLoginServers(const ConfigFile &config);

    bool hasSessionId() const { return !sessionId.empty(); }
};

#endif
