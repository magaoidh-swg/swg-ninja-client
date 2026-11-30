// GameNetworkExternals.cpp -- default implementations of the GameNetwork seams (see GameNetworkExternals.h).  Every default that stands for behaviour logs
// "UNIMPLEMENTED: ..." once and returns the most conservative result.
#include "GameNetworkExternals.h"

#include "ClientObjectExternals.h"
#include "ConfigFile.h"
#include "CrashReportInformation.h"
#include "GameNetworkMessage.h"
#include "TaskConnection.h"

GameNetworkConfig GameNetworkConfig::fromConfigFile(const ConfigFile &config)
{
    static const char *const section = "ClientGame";
    GameNetworkConfig c;
    c.loginClientId = config.getKeyString(section, "loginClientID", 0, "");
    c.loginClientPassword = config.getKeyString(section, "loginClientPassword", 0, "");
    c.taskConnectionAddress = config.getKeyString(section, "taskConnectionAddress", 0, "");
    c.taskConnectionPort = static_cast<uint16_t>(config.getKeyInt(section, "taskConnectionPort", 0, 0));
    c.lagRequestDelay = config.getKeyInt(section, "lagRequestDelay", 0, 600000);
    c.lagReportThreshold = config.getKeyInt(section, "lagReportThreshold", 0, 10000);
    c.anonymousCrashReports = config.getKeyBool(section, "anonymousCrashReports", 0, true);
    c.allowCustomerContact = config.getKeyBool(section, "allowCustomerContact", 0, false);
    c.gameBitsToClear = config.getKeyInt(section, "gameBitsToClear", 0, 0);
    c.networkVersion = config.getKeyString("SharedNetworkMessages", "version", 0, "");
    return c;
}

namespace
{
    using GameNetworkExternals::unimplemented;

    int defaultGetConfiguredStationId() { return 0; }   // ConfigFile::getKeyInt("Station", "stationId", 0) without a configuration

    bool defaultLeaveGroundScene()
    {
        unimplemented("GameNetwork::startScene: the current GroundScene is not left (Game::getScene dynamic_cast, IoWin teardown)");
        return false;
    }
    bool defaultCreateGroundScene(const std::string &, const NetworkId &, const std::string &, const Vector &, float, bool)
    {
        unimplemented("GameNetwork::startScene: GroundScene constructor + Game::setScene (no scene is started)");
        return false;
    }
    MessageQueue::Data *defaultMakeControllerData(const ObjControllerMessage &)
    {
        unimplemented("GameNetwork::receiveObjControllerMessage: the ObjControllerMessage payload has no MessageQueue::Data form (the message is dropped)");
        return 0;
    }
    void defaultClearResourceTypes() { unimplemented("ResourceTypeManager::clear (connection server opened)"); }
    void defaultClearObjectAttributes() { unimplemented("ObjectAttributeManager::clear (connection server opened)"); }
    // the real CrashReportInformation lists (keep the POINTER of the status buffers, formats and copies)
    void defaultAddCrashDynamicText(const char *text) { CrashReportInformation::addDynamicText(text); }
    void defaultRemoveCrashDynamicText(const char *text) { CrashReportInformation::removeDynamicText(text); }
    void defaultAddCrashStaticText(const char *text) { CrashReportInformation::addStaticText("%s", text); }
    // TaskConnection is reconstructed in this library, so the defaults are the real thing
    void *defaultCreateTaskConnection(const std::string &address, uint16_t port) { return new TaskConnection(address, port); }
    void defaultDestroyTaskConnection(void *handle) { delete static_cast<TaskConnection *>(handle); }
    void defaultSendTaskCommand(void *handle, const GameNetworkMessage &command) { static_cast<TaskConnection *>(handle)->send(command); }

    GameNetworkExternals::Hooks makeDefaults()
    {
        GameNetworkExternals::Hooks h;
        h.getConfiguredStationId = &defaultGetConfiguredStationId;
        h.leaveGroundScene = &defaultLeaveGroundScene;
        h.createGroundScene = &defaultCreateGroundScene;
        h.makeControllerData = &defaultMakeControllerData;
        h.clearResourceTypes = &defaultClearResourceTypes;
        h.clearObjectAttributes = &defaultClearObjectAttributes;
        h.addCrashDynamicText = &defaultAddCrashDynamicText;
        h.removeCrashDynamicText = &defaultRemoveCrashDynamicText;
        h.addCrashStaticText = &defaultAddCrashStaticText;
        h.createTaskConnection = &defaultCreateTaskConnection;
        h.destroyTaskConnection = &defaultDestroyTaskConnection;
        h.sendTaskCommand = &defaultSendTaskCommand;
        return h;
    }

    GameNetworkExternals::Hooks &storage()
    {
        static GameNetworkExternals::Hooks hooks = makeDefaults();
        return hooks;
    }
}

namespace GameNetworkExternals
{
    Hooks &hooks() { return storage(); }
    void resetHooks() { storage() = makeDefaults(); }
    void unimplemented(const char *what) { ClientObjectExternals::unimplemented(what); }
}
