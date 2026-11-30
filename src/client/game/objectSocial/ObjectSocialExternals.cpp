// ObjectSocialExternals.cpp -- default implementations of the social object seams (see ObjectSocialExternals.h).  Every default that stands for behaviour logs
// "UNIMPLEMENTED: ..." once and returns the most conservative result.
#include "ObjectSocialExternals.h"

#include "ClientObjectExternals.h"

namespace
{
    using ObjectSocialExternals::unimplemented;

    bool defaultGetPlayerGroupInfo(NetworkId &, NetworkId &) { return false; }   // Game::getPlayerCreature() is NULL until a game installs one
    NetworkId defaultGetPlayerContainingShipId() { return NetworkId::cms_invalid; }
    void defaultSendGroupMemberProse(bool, const std::string &)
    {
        unimplemented("GroupObject other_joined_prose / other_left_prose system message (CuiStringVariablesManager::process, "
                      "CuiSystemMessageManager::sendFakeSystemMessage): not shown");
    }
    NetworkId defaultGetMissionBagId()
    {
        unimplemented("ClientMissionObject: the mission_bag slot of the player (SlottedContainer::getObjectInSlot): treated as not yet set up");
        return NetworkId::cms_invalid;
    }
    ClientWaypointObject *defaultCreateClientWaypoint(const Waypoint &)
    {
        unimplemented("ClientWaypointObject::createClientWaypoint: no client only waypoint object is created for a mission");
        return 0;
    }
    void defaultAssignWaypoint(ClientWaypointObject &, const Waypoint &)
    {
        unimplemented("ClientWaypointObject::operator=(Waypoint): the waypoint object is not updated");
    }
    bool defaultAddToMissionContainer(ClientMissionObject &, ClientWaypointObject &)
    {
        unimplemented("ContainerInterface::getVolumeContainer / VolumeContainer::add: the waypoint is not added to the mission");
        return false;
    }
    ClientWaypointObject *defaultFindWaypointObject(const NetworkId &)
    {
        unimplemented("NetworkIdManager::getObjectById for the mission waypoint: not found");
        return 0;
    }
    NetworkId defaultGetContainerId(const ClientMissionObject &) { return NetworkId::cms_invalid; }
    void defaultSetMissionAppearance(ClientMissionObject &, const std::string &)
    {
        unimplemented("AppearanceTemplateList::createAppearance for the mission type icon: the mission object keeps its appearance");
    }
    void defaultDestroyWaypointObject(ClientWaypointObject *)
    {
        unimplemented("AlterScheduler::removeObject + deleting destructor of the local mission waypoint: the waypoint object is not destroyed");
    }

    ObjectSocialExternals::Hooks makeDefaults()
    {
        ObjectSocialExternals::Hooks h;
        h.getPlayerGroupInfo = &defaultGetPlayerGroupInfo;
        h.getPlayerContainingShipId = &defaultGetPlayerContainingShipId;
        h.sendGroupMemberProse = &defaultSendGroupMemberProse;
        h.getMissionBagId = &defaultGetMissionBagId;
        h.createClientWaypoint = &defaultCreateClientWaypoint;
        h.assignWaypoint = &defaultAssignWaypoint;
        h.addToMissionContainer = &defaultAddToMissionContainer;
        h.findWaypointObject = &defaultFindWaypointObject;
        h.getContainerId = &defaultGetContainerId;
        h.setMissionAppearance = &defaultSetMissionAppearance;
        h.destroyWaypointObject = &defaultDestroyWaypointObject;
        return h;
    }

    ObjectSocialExternals::Hooks &storage()
    {
        static ObjectSocialExternals::Hooks hooks = makeDefaults();
        return hooks;
    }
}

namespace ObjectSocialExternals
{
    Hooks &hooks() { return storage(); }
    void resetHooks() { storage() = makeDefaults(); }
    void unimplemented(const char *what) { ClientObjectExternals::unimplemented(what); }
}
