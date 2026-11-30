// ShipScreenHost.cpp -- the production bindings of the ship management screens: the config key of the ship parking check, the ship parking answer of the server and the
// profile file of the weapon groups.
#include "ControllerPayloads.h"
#include "ControllerWirePayload.h"
#include "Game.h"
#include "GroupSpaceLaunch.h"
#include "PlayerMessageExternals.h"
#include "ScreenHostsInternal.h"
#include "SpaceManagersExternals.h"
#include "SwgCuiShipChoose.h"
#include "SwgCuiShipManagementHost.h"
#include "SwgCuiSpaceGroupLaunch.h"
#include "Transceiver.h"
#include "ConfigFile.h"

#include <string>

namespace
{
    bool s_installed = false;
    void (*s_previousSpaceMessage)(int message, const MessageQueue::Data *data) = nullptr;
    bool (*s_previousGetPlayerPath)(std::string &, std::string &, Unicode::String &, NetworkId &) = nullptr;

    // the launch into space ends of the ship view are the space group launch window and GroupManager's launch invitation
    class ProductionShipManagementHost : public SwgCuiShipManagementHost
    {
    public:
        virtual void resetAcceptedLaunchMembers() { SwgCuiSpaceGroupLaunch::resetAcceptedMembers(); }
        virtual const std::set<NetworkId> &getAcceptedLaunchMembers() { return SwgCuiSpaceGroupLaunch::getAcceptedMembers(); }
        virtual void openedLaunchIntoSpaceUI() { GroupSpaceLaunch::openedLaunchIntoSpaceUI(); }
        virtual void closedLaunchIntoSpaceUI() { GroupSpaceLaunch::closedLaunchIntoSpaceUI(); }
    };
    ProductionShipManagementHost s_host;

    bool configuredValidateShipParkingLocation()                                                    // [ClientGame] validateShipParkingLocation (default true)
    {
        const ConfigFile *const config = ScreenHostsInternal::getConfig();
        return config ? config->getKeyBool("ClientGame", "validateShipParkingLocation", 0, true) : true;
    }

    // SpaceTerminalResponse -> the Transceiver of ShipParkingDataReceived; every other space message goes on to the previous handler
    void shipSpaceMessage(int message, const MessageQueue::Data *data)
    {
        if (message == 0x41d)
        {
            const NetworkIdStringListData *const list = MessageQueueWirePayload::payloadOf<NetworkIdStringListData>(data);
            if (list)
            {
                SwgCuiShipChoose::ShipParkingDataReceived::Payload payload;
                for (size_t i = 0; i < list->items.size(); ++i)
                    payload.push_back(std::make_pair(NetworkId(list->items[i].first), list->items[i].second));
                MessageDispatch::Transceiver<const SwgCuiShipChoose::ShipParkingDataReceived::Payload &, SwgCuiShipChoose::ShipParkingDataReceived> emitter;
                emitter.emitMessage(payload);
            }
            return;
        }
        if (s_previousSpaceMessage)
            s_previousSpaceMessage(message, data);
    }

    bool shipGetPlayerPath(std::string &loginId, std::string &clusterName, Unicode::String &playerName, NetworkId &id)
    {
        return Game::getPlayerPath(loginId, clusterName, playerName, id);
    }
}

void ScreenHostsInternal::installShipScreenHost()
{
    if (s_installed)
        return;
    s_installed = true;

    s_host.validateShipParkingLocationSource = &configuredValidateShipParkingLocation;
    SwgCuiShipManagementHost::setHost(&s_host);

    PlayerMessageExternals::Hooks &messageHooks = PlayerMessageExternals::hooks();
    s_previousSpaceMessage = messageHooks.spaceMessage;
    messageHooks.spaceMessage = &shipSpaceMessage;

    SpaceManagersExternals::Hooks &spaceHooks = SpaceManagersExternals::hooks();
    s_previousGetPlayerPath = spaceHooks.getPlayerPath;
    spaceHooks.getPlayerPath = &shipGetPlayerPath;
}

void ScreenHostsInternal::removeShipScreenHost()
{
    if (!s_installed)
        return;
    s_installed = false;
    SwgCuiShipManagementHost::setHost(nullptr);
    PlayerMessageExternals::hooks().spaceMessage = s_previousSpaceMessage;
    SpaceManagersExternals::hooks().getPlayerPath = s_previousGetPlayerPath;
    s_previousSpaceMessage = nullptr;
    s_previousGetPlayerPath = nullptr;
}

bool ScreenHostsInternal::isShipScreenHostInstalled() { return s_installed; }
