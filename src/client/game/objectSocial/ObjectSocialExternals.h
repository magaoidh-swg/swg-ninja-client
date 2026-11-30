// ObjectSocialExternals.h -- the seams between the social object classes (GroupObject, GuildObject, ClientMissionObject) and the neighbouring packages that are
// NOT part of this one (clientGame Game / CreatureObject group state, the user interface prose / system message, the player containers, ClientWaypointObject
// creation, the appearance template list).
//
#ifndef SWG_CLIENT_GAME_OBJECTSOCIAL_OBJECTSOCIALEXTERNALS_H
#define SWG_CLIENT_GAME_OBJECTSOCIAL_OBJECTSOCIALEXTERNALS_H

#include "NetworkId.h"
#include "Unicode.h"

#include <string>

class Appearance;
class ClientMissionObject;
class ClientWaypointObject;
class Waypoint;

namespace ObjectSocialExternals
{
    struct Hooks
    {
        // ---- GroupObject -----------------------------------------------------------------------------------------------------------
        // The group id of the local player (Game::getPlayerCreature -> CreatureObject::getGroup, the CachedNetworkId at +0x7a8)
        // and the local player's own id.  Returns false when there is no local player creature.
        bool (*getPlayerGroupInfo)(NetworkId &groupId, NetworkId &playerId);
        // Game::getPlayerContainingShip: the network id of the ship the local player sits in; the invalid id when there is none
        // (used by GroupObject::getMembersInShipsList).
        NetworkId (*getPlayerContainingShipId)();
        // The fake system message: StringId("group", "other_joined_prose" / "other_left_prose") with the decoded member name
        // (StringId::decodeString of the narrow name) processed by CuiStringVariablesManager::process and shown by
        // CuiSystemMessageManager::sendFakeSystemMessage.  `memberName` is the raw member name as sent by the server.
        void (*sendGroupMemberProse)(bool joined, const std::string &memberName);

        // ---- ClientMissionObject ----------------------------------------------------------------------------------------------------
        // The id of the object in the "mission_bag" slot of the local player (Game::getPlayer -> SlottedContainer property, SlotIdManager::findSlotId
        // SlottedContainer::getObjectInSlot).  The invalid id when the
        // player is not yet set up (this is what defers the processing in ClientMissionObject::containedByModified).
        NetworkId (*getMissionBagId)();
        // ClientWaypointObject::createClientWaypoint: the client only waypoint object for a waypoint value; NULL when it cannot be created.
        ClientWaypointObject *(*createClientWaypoint)(const Waypoint &waypoint);
        // ClientWaypointObject::operator=(const Waypoint &)
        void (*assignWaypoint)(ClientWaypointObject &target, const Waypoint &waypoint);
        // ContainerInterface::getVolumeContainer + VolumeContainer::add: put the waypoint object into the mission's volume container.
        // Returns whether it was added.
        bool (*addToMissionContainer)(ClientMissionObject &mission, ClientWaypointObject &waypoint);
        // The ClientWaypointObject for a network id (dynamic_cast of NetworkIdManager::getObjectById); NULL when absent.
        ClientWaypointObject *(*findWaypointObject)(const NetworkId &id);
        // The container (ContainedByProperty::getContainedBy) the mission object is currently in; the invalid id when none (compares the
        // container OBJECT with the bag object, so "none" counts as "not the bag").
        NetworkId (*getContainerId)(const ClientMissionObject &mission);
        // AppearanceTemplateList::createAppearance for the mission type icon + Object::setAppearance
        void (*setMissionAppearance)(ClientMissionObject &mission, const std::string &appearancePath);
        // The local mission waypoint is removed from the AlterScheduler and deleted through its virtual destructor
        void (*destroyWaypointObject)(ClientWaypointObject *waypoint);
    };

    Hooks &hooks();
    void resetHooks();
    // log "UNIMPLEMENTED: <what>" once per distinct text (delegates to ClientObjectExternals::unimplemented)
    void unimplemented(const char *what);
}

#endif
