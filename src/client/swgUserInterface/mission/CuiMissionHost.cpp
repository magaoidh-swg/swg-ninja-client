// CuiMissionHost.cpp -- see CuiMissionHost.h.  The default host reports every use of a missing neighbour as UNIMPLEMENTED once and answers neutrally.
#include "CuiMissionHost.h"

#include "CuiManagersHost.h"
#include "CuiMediatorHost.h"
#include "MissionMessages.h"
#include "Object.h"

#include <cstdio>
#include <set>

namespace
{
    CuiMissionHost *s_host = nullptr;
}

void CuiMissionHost::unimplemented(const char *what)
{
    static std::set<std::string> reported;
    if (reported.insert(what ? what : "").second)
        std::fprintf(stderr, "UNIMPLEMENTED: %s\n", what ? what : "");
}

void CuiMissionHost::setHost(CuiMissionHost *host) { s_host = host; }

CuiMissionHost &CuiMissionHost::get()
{
    static CuiMissionHost defaultHost;
    return s_host ? *s_host : defaultHost;
}

bool CuiMissionHost::hasPlayerController()
{
    CuiManagersHost &host = CuiManagersHost::get();
    return host.hasPlayer() && host.playerHasController();
}

// Game::getClientPlayer->getController->appendMessage(message, 0, data, flags): the controller's conclude turns the queued message into an ObjController
// message of the player and hands it to GameNetwork::send, reliable when flags & 2.  The default does that in one step.
bool CuiMissionHost::appendPlayerMessage(int message, MessageQueue::Data *data, uint32_t flags)
{
    CuiManagersHost &host = CuiManagersHost::get();
    bool queued = false;
    if (hasPlayerController())
    {
        const std::unique_ptr<ObjControllerMessage> wire = MissionWire::buildRequest(host.getPlayerNetworkId().getValue(), message, data);
        if (wire)
        {
            host.sendNetworkMessage(*wire, (flags & 2u) != 0);
            queued = true;
        }
        else
            unimplemented("CuiMissionHost::appendPlayerMessage: the controller message has no wire form");
    }
    delete data;
    return queued;
}

bool CuiMissionHost::getPlayerPosition(Vector &out)
{
    Object *const player = CuiMediatorHost::services().getPlayer ? CuiMediatorHost::services().getPlayer() : nullptr;   // Game::getPlayer
    if (!player)
        return false;
    out = player->getTransform_o2w().getPosition_p();
    return true;
}

std::string CuiMissionHost::getSceneId()
{
    unimplemented("CuiMissionHost::getSceneId (Game::getSceneId)");
    return std::string();
}

StringId CuiMissionHost::getRegionAtPoint(const std::string &, const Vector &)
{
    unimplemented("CuiMissionHost::getRegionAtPoint (ClientRegionManager::getRegionAtPoint)");
    return StringId();
}

CuiMissionHost::BoxHandle CuiMissionHost::createWaitBox(const Unicode::String &)
{
    unimplemented("CuiMissionHost::createWaitBox (CuiMessageBox::createMessageBox + setRunner)");
    return nullptr;
}

CuiMissionHost::BoxHandle CuiMissionHost::createConfirmBox(const Unicode::String &)
{
    unimplemented("CuiMissionHost::createConfirmBox (CuiMessageBox::createOkCancelBox)");
    return nullptr;
}

void CuiMissionHost::closeBox(BoxHandle) { unimplemented("CuiMissionHost::closeBox (CuiMessageBox::closeMessageBox)"); }
void CuiMissionHost::connectBox(BoxHandle, MessageDispatch::Receiver &) { unimplemented("CuiMissionHost::connectBox (CuiMessageBox::connectToMessages)"); }

void CuiMissionHost::createInfoBox(const Unicode::String &text)
{
    // CuiMessageBox::createInfoBox(text, 0, 1): the info boxes of the other libraries go through CuiManagersHost
    CuiManagersHost::get().createInfoBox(text);
}

bool CuiMissionHost::decodeBoxMessage(const MessageDispatch::MessageBase &, BoxMessage &out)
{
    out = BoxMessage();
    unimplemented("CuiMissionHost::decodeBoxMessage (CuiMessageBox::BoxMessage / CompletedMessage)");
    return false;
}

CuiMissionViewer &CuiMissionHost::getViewer(UIWidget &)
{
    unimplemented("CuiMissionHost::getViewer (CuiWidget3dObjectListViewer)");
    static CuiMissionViewer nullViewer;
    return nullViewer;
}

Object *CuiMissionHost::createTargetObject(uint32_t)
{
    unimplemented("CuiMissionHost::createTargetObject (ObjectTemplateList::lookUp / createObject)");
    return nullptr;
}

void CuiMissionHost::destroyTargetObject(Object *) {}

ClientWaypointObject *CuiMissionHost::findMissionWaypoint(const ClientMissionObject &)
{
    unimplemented("CuiMissionHost::findMissionWaypoint (ContainerInterface::getContainer of the mission)");
    return nullptr;
}

bool CuiMissionHost::isMissionInPlayerDatapad(const ClientMissionObject &)
{
    unimplemented("CuiMissionHost::isMissionInPlayerDatapad (ContainerInterface::getContainedByProperty, CuiInventoryManager::getPlayerDatapad)");
    return false;
}

bool CuiMissionHost::missionHasContainer(const ClientMissionObject &)
{
    unimplemented("CuiMissionHost::missionHasContainer (ContainerInterface::getContainer)");
    return false;
}

void CuiMissionHost::setWaypointActive(ClientWaypointObject &, bool)
{
    unimplemented("CuiMissionHost::setWaypointActive (ClientWaypointObject::setWaypointActive: the active waypoint list and the world waypoint object)");
}
