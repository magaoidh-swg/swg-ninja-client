// ObjectSocialHost.cpp -- the production bindings of the social object seams: the six ObjectSocialExternals hooks that WaypointScreenHost.cpp
// (the five mission waypoint hooks) leaves on their defaults, so that the GroupObject member messages and the ClientMissionObject bag handling work in the live client:
//   getPlayerGroupInfo / sendGroupMemberProse  GroupObject::membersOnInsert / membersOnErase (the "other_joined_prose" / "other_left_prose" system message)
//   getPlayerContainingShipId  GroupObject::getMembersInShipsList (Game::getPlayerContainingShip)
//   getMissionBagId  ClientMissionObject::containedByModified / WaypointChange / applyDeferredMissionObjectProcessing
//   getContainerId  ClientMissionObject::Callbacks::WaypointChange (ContainedByProperty::getContainedBy)
//   setMissionAppearance  ClientMissionObject::Callbacks::TypeChange (the mission type icon)
// On the defaults getPlayerGroupInfo answers "no player" (the join / leave lines of other members are never shown), getMissionBagId answers "the player is not set up yet"
// (every mission that arrives is deferred for good, so no mission waypoint object is made when a mission leaves the bag) and the mission objects keep no icon.
#include "ScreenHostsInternal.h"

#include "AppearanceTemplateList.h"
#include "CachedNetworkId.h"
#include "ClientMissionObject.h"
#include "ContainedByProperty.h"
#include "CreatureObject.h"
#include "CuiStringVariablesManager.h"
#include "CuiSystemMessageManager.h"
#include "Game.h"
#include "ObjectSocialExternals.h"
#include "ShipObject.h"
#include "SlotIdManager.h"
#include "SlottedContainer.h"
#include "StringId.h"
#include "UnicodeUtils.h"

#include <string>

namespace
{
    bool s_installed = false;
    ObjectSocialExternals::Hooks s_saved;       // the hooks as they were before the install (restored by the remove: WaypointScreenHost.cpp owns the other five)

    // CreatureObject::getGroup (+0x7b8, a CachedNetworkId); false without a player creature
    bool getPlayerGroupInfo(NetworkId &groupId, NetworkId &playerId)
    {
        const CreatureObject *const player = Game::getPlayerCreature();
        if (!player)
            return false;
        groupId = player->getGroup().getNetworkId();
        playerId = player->getNetworkId();
        return true;
    }

    // Game::getPlayerCreature followed by (the ship that contains the creature); the invalid id when there is none
    NetworkId getPlayerContainingShipId()
    {
        const ShipObject *const ship = ShipObject::getPlayerContainingShip();
        return ship ? ship->getNetworkId() : NetworkId::cms_invalid;
    }

    // CuiStringVariablesManager::process(StringId("group", "other_joined_prose" / "other_left_prose"), StringId::decodeString(<member name>), "", "", text)
    // shown by CuiSystemMessageManager::sendFakeSystemMessage(text, false)
    void sendGroupMemberProse(bool joined, const std::string &memberName)
    {
        Unicode::String text;
        const Unicode::String name = StringId::decodeString(Unicode::narrowToWide(memberName));
        CuiStringVariablesManager::process(StringId("group", joined ? "other_joined_prose" : "other_left_prose"), name, Unicode::String(), Unicode::String(), text);
        CuiSystemMessageManager::sendFakeSystemMessage(text, false);
    }

    // Game::getPlayer -> its SlottedContainer property -> the id in the "mission_bag" slot.
    // The invalid id when there is no player (the original dereferences it unchecked) or no such slot: the player is not set up yet.
    NetworkId getMissionBagId()
    {
        Object *const player = Game::getPlayer();
        if (!player)
            return NetworkId::cms_invalid;
        SlottedContainer *const container = static_cast<SlottedContainer *>(player->getSlottedContainerProperty());
        if (!container)
            return NetworkId::cms_invalid;
        const SlotId missionBagSlot = SlotIdManager::findSlotId(std::string("mission_bag"));
        if (missionBagSlot == SlotId::invalid)
            return NetworkId::cms_invalid;
        Container::ContainerErrorCode error = Container::CEC_Success;
        const CachedNetworkId item(container->getObjectInSlot(missionBagSlot, error));
        return item.getNetworkId();
    }

    // the container (an Object) the mission is in; the original compares the OBJECT with the object of the bag, so a mission contained by nothing has "no container"
    NetworkId getContainerId(const ClientMissionObject &mission)
    {
        const ContainedByProperty *const property = mission.getContainedByProperty();
        const Object *const containedBy = property ? property->getContainedBy() : nullptr;
        return containedBy ? containedBy->getNetworkId() : NetworkId::cms_invalid;
    }

    // Object::setAppearance(AppearanceTemplateList::createAppearance(<icon path>))
    void setMissionAppearance(ClientMissionObject &mission, const std::string &appearancePath)
    {
        if (Appearance *const appearance = AppearanceTemplateList::createAppearance(appearancePath.c_str()))
            mission.setAppearance(appearance);
    }
}

void ScreenHostsInternal::installObjectSocialHost()
{
    if (s_installed)
        return;
    s_installed = true;
    ObjectSocialExternals::Hooks &h = ObjectSocialExternals::hooks();
    s_saved = h;
    h.getPlayerGroupInfo = &getPlayerGroupInfo;
    h.getPlayerContainingShipId = &getPlayerContainingShipId;
    h.sendGroupMemberProse = &sendGroupMemberProse;
    h.getMissionBagId = &getMissionBagId;
    h.getContainerId = &getContainerId;
    h.setMissionAppearance = &setMissionAppearance;
}

void ScreenHostsInternal::removeObjectSocialHost()
{
    if (!s_installed)
        return;
    s_installed = false;
    ObjectSocialExternals::Hooks &h = ObjectSocialExternals::hooks();
    h.getPlayerGroupInfo = s_saved.getPlayerGroupInfo;
    h.getPlayerContainingShipId = s_saved.getPlayerContainingShipId;
    h.sendGroupMemberProse = s_saved.sendGroupMemberProse;
    h.getMissionBagId = s_saved.getMissionBagId;
    h.getContainerId = s_saved.getContainerId;
    h.setMissionAppearance = s_saved.setMissionAppearance;
}

bool ScreenHostsInternal::isObjectSocialHostInstalled() { return s_installed; }
