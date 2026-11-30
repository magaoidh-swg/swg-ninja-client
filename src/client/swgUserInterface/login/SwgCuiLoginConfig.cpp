// SwgCuiLoginConfig.cpp -- see SwgCuiLoginConfig.h.
#include "SwgCuiLoginConfig.h"

#include "ConfigFile.h"

#include <cstdio>

SwgCuiLoginConfig::SwgCuiLoginConfig()
: loginServerAddress("localhost"),
  loginServerPort(0xada5),
  autoConnectToLoginServer(false),
  autoConnectToCentralServer(false),
  autoConnectToGameServer(false),
  nextAutoConnectToGameServer(false),
  centralServerName("devCluster"),
  launcherClusterId(0),
  maxPlayersPerCluster(3000),
  connectionTimeout(600.0f),
  connectionServerPingPeriodMs(1000),
  connectionServerPingWindow(20),
  splashTimeoutSeconds(5),
  displayLoadingBoxes(false)
{
}

SwgCuiLoginConfig &SwgCuiLoginConfig::get()
{
    static SwgCuiLoginConfig s_config;
    return s_config;
}

void SwgCuiLoginConfig::load(const ConfigFile &c)
{
    static const char *const section = "ClientGame";
    loginServerAddress = c.getKeyString(section, "loginServerAddress", 0, "localhost");
    loginServerPort = static_cast<unsigned short>(c.getKeyInt(section, "loginServerPort", 0, 0xada5));
    loginClientId = c.getKeyString(section, "loginClientID", 0, "");
    autoConnectToLoginServer = c.getKeyBool(section, "autoConnectToLoginServer", 0, false);
    autoConnectToCentralServer = c.getKeyBool(section, "autoConnectToCentralServer", 0, false);
    autoConnectToGameServer = c.getKeyBool(section, "autoConnectToGameServer", 0, false);
    nextAutoConnectToGameServer = c.getKeyBool(section, "nextAutoConnectToGameServer", 0, false);
    avatarName = c.getKeyString(section, "avatarName", 0, "");
    centralServerName = c.getKeyString(section, "centralServerName", 0, "devCluster");
    launcherAvatarName = c.getKeyString(section, "launcherAvatarName", 0, "");
    launcherClusterId = c.getKeyInt(section, "launcherClusterId", 0, 0);
    maxPlayersPerCluster = c.getKeyInt(section, "maxPlayersPerCluster", 0, 3000);
    connectionTimeout = c.getKeyFloat(section, "connectionTimeout", 0, 600.0f);
    avatarSelection = c.getKeyString(section, "avatarSelection", 0, "");
    sessionId = c.getKeyString("Station", "sessionId", 0, "");                      // ConfigFile::getKeyString("Station", "sessionId", 0, null)
    static const char *const uiSection = "ClientUserInterface";
    connectionServerPingPeriodMs = c.getKeyInt(uiSection, "connectionServerPingPeriodMs", 0, 1000);
    connectionServerPingWindow = c.getKeyInt(uiSection, "connectionServerPingWindow", 0, 20);
    splashTimeoutSeconds = c.getKeyInt(uiSection, "splashTimeoutSeconds", 0, 5);
    displayLoadingBoxes = c.getKeyBool(uiSection, "displayLoadingBoxes", 0, false);
    loadLoginServers(c);
}

void SwgCuiLoginConfig::loadLoginServers(const ConfigFile &c)                       // the loop of SwgCuiLoginScreen
{
    loginServers.clear();
    static const char *const section = "ClientGame";
    for (int i = 0;; ++i)
    {
        char key[128];
        std::snprintf(key, sizeof(key), "loginServerAddress%i", i);
        if (c.getKeyCount(section, key) <= 0)
            break;
        const std::string address = c.getKeyString(section, key, 0, "");
        std::snprintf(key, sizeof(key), "loginServerPort%i", i);
        const unsigned short port = static_cast<unsigned short>(c.getKeyInt(section, key, 0, 0));
        if (port != 0)
            loginServers.push_back(std::make_pair(address, port));
    }
}
