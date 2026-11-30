// SwgCuiShipManagementHost.cpp -- see SwgCuiShipManagementHost.h.
#include "SwgCuiShipManagementHost.h"

#include "ClientCommandQueue.h"
#include "CreatureObject.h"
#include "CuiActionManager.h"
#include "CuiMediator.h"
#include "CuiMediatorFactory.h"
#include "CuiMediatorHost.h"
#include "CuiMessageBox.h"
#include "CuiSystemMessageManager.h"
#include "Game.h"
#include "PlayerObject.h"
#include "ShipObject.h"
#include "SwgCuiTicketPurchase.h"
#include "TangibleObject.h"

#include <set>
#include <vector>

namespace
{
    SwgCuiShipManagementHost *s_host = nullptr;
    std::set<std::string> s_logged;

    SwgCuiShipManagementHost &defaultHost()
    {
        static SwgCuiShipManagementHost host;
        return host;
    }

    // the accepted members of the space group launch window and the launch UI counter: the default host keeps the values the screens write (the production host forwards
    // to the group launch code in space/radarGroup instead); reading them back is all the ship view does with them
    std::set<NetworkId> &acceptedMembers()
    {
        static std::set<NetworkId> s_members;
        return s_members;
    }
    int s_launchUiOpenCount = 0;
}

void SwgCuiShipManagementHost::unimplemented(const char *what)
{
    const std::string text(what ? what : "");
    if (s_logged.insert(text).second)
        CuiMediatorHost::reportUnimplemented(text.c_str());
}

bool SwgCuiShipManagementHost::wasUnimplementedLogged(const char *what) { return s_logged.count(std::string(what ? what : "")) != 0; }
void SwgCuiShipManagementHost::resetUnimplementedForTests() { s_logged.clear(); acceptedMembers().clear(); s_launchUiOpenCount = 0; }

void SwgCuiShipManagementHost::setHost(SwgCuiShipManagementHost *host) { s_host = host; }
SwgCuiShipManagementHost &SwgCuiShipManagementHost::get() { return s_host ? *s_host : defaultHost(); }

CreatureObject *SwgCuiShipManagementHost::getPlayerCreature() { return Game::getPlayerCreature(); }
Object *SwgCuiShipManagementHost::getPlayer() { return Game::getPlayer(); }
ShipObject *SwgCuiShipManagementHost::getPlayerPilotedShip() { return ShipObject::getPlayerPilotedShip(); }
const std::string &SwgCuiShipManagementHost::getSceneId() { return Game::getSceneId(); }
bool SwgCuiShipManagementHost::isAdmin() { return PlayerObject::getHasAdminCommand(); }

bool SwgCuiShipManagementHost::getValidateShipParkingLocation()
{
    return validateShipParkingLocationSource ? validateShipParkingLocationSource() : true;
}

// a player object in god mode may use everything, every other creature needs every certification the template requires
bool SwgCuiShipManagementHost::hasCertificationsForItem(const TangibleObject &item)
{
    const CreatureObject *const player = getPlayerCreature();
    if (!player)
        return false;
    const PlayerObject *const playerObject = player->getPlayerObject();
    if (!playerObject || !isAdmin())
    {
        std::vector<std::string> certifications;
        item.getRequiredCertifications(certifications);
        for (size_t i = 0; i < certifications.size(); ++i)
            if (!player->hasCommand(certifications[i]))
                return false;
    }
    return true;
}

void SwgCuiShipManagementHost::enqueueCommand(const std::string &commandName, const NetworkId &target, const Unicode::String &params)
{
    ClientCommandQueue::enqueueCommand(commandName, target, params);
}

bool SwgCuiShipManagementHost::performAction(const std::string &action, const Unicode::String &params)
{
    return CuiActionManager::performAction(action, params);
}

void SwgCuiShipManagementHost::createInfoBox(const Unicode::String &text) { CuiMessageBox::createInfoBox(text); }
void SwgCuiShipManagementHost::sendFakeSystemMessage(const Unicode::String &text) { CuiSystemMessageManager::sendFakeSystemMessage(text, false); }

void SwgCuiShipManagementHost::resetAcceptedLaunchMembers()
{
    unimplemented("SwgCuiSpaceGroupLaunch::resetAcceptedMembers: the space group launch window is not reconstructed yet");
    acceptedMembers().clear();
}

const std::set<NetworkId> &SwgCuiShipManagementHost::getAcceptedLaunchMembers() { return acceptedMembers(); }

void SwgCuiShipManagementHost::openedLaunchIntoSpaceUI()
{
    unimplemented("GroupManager::openedLaunchIntoSpaceUI: the launch invitation bookkeeping of the group manager is not reconstructed yet");
    ++s_launchUiOpenCount;
}

void SwgCuiShipManagementHost::closedLaunchIntoSpaceUI()
{
    unimplemented("GroupManager::closedLaunchIntoSpaceUI: the launch invitation bookkeeping of the group manager is not reconstructed yet");
    --s_launchUiOpenCount;
}

// the travel button of the ship view
void SwgCuiShipManagementHost::openTicketPurchaseForShip(bool shipPresent, const NetworkId &terminal, bool shipHasContainer, const NetworkId &shipControlDevice)
{
    CuiMediator *const mediator = CuiMediatorFactory::activateInWorkspace("WS_TicketPurchase", false, true);
    SwgCuiTicketPurchase *const purchase = dynamic_cast<SwgCuiTicketPurchase *>(mediator);
    if (!purchase || !shipPresent)
        return;
    purchase->setTravelType(SwgCuiTicketPurchase::TT_personalShip);
    purchase->setData(getSceneId(), std::string());
    purchase->setTerminalId(terminal);
    if (shipHasContainer)
        purchase->setShipControlDeviceId(shipControlDevice);
}
