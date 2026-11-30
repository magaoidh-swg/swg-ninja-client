// ObjectSocialInstall.h -- binds GroupObject, GuildObject and ClientMissionObject into the object factory, and the group level of CreatureObject::getLevel.
//
#ifndef SWG_CLIENT_GAME_OBJECTSOCIAL_OBJECTSOCIALINSTALL_H
#define SWG_CLIENT_GAME_OBJECTSOCIAL_OBJECTSOCIALINSTALL_H

#include "ClientMissionObject.h"
#include "ClientObjectFactory.h"
#include "CreatureBuildingExternals.h"
#include "GroupObject.h"
#include "GuildObject.h"

namespace ObjectSocialInstall
{
    inline Object *createGroup(const SharedObjectTemplate *t) { return new GroupObject(t); }
    inline Object *createGuild(const SharedObjectTemplate *t) { return new GuildObject(t); }
    inline Object *createMission(const SharedObjectTemplate *t) { return new ClientMissionObject(t); }

    // CreatureObject::getLevel: a grouped creature answers the level of its group object, the short at group + 0x328 (the value of GroupObject's m_groupLevel
    // AutoDeltaVariable<int16_t> at +0x31c), with no type check.  The group id only ever names a GroupObject; anything else keeps the creature's own level.
    inline bool getGroupLevel(const Object &group, int &level)
    {
        const GroupObject *const groupObject = dynamic_cast<const GroupObject *>(&group);
        if (!groupObject)
            return false;
        level = groupObject->getGroupLevel();
        return true;
    }

    inline void installObjectSocial()
    {
        ClientObjectFactory::setCreateFunction(ClientObjectFactory::K_Group, &createGroup);
        ClientObjectFactory::setCreateFunction(ClientObjectFactory::K_Guild, &createGuild);
        ClientObjectFactory::setCreateFunction(ClientObjectFactory::K_Mission, &createMission);
        CreatureBuildingExternals::hooks().getGroupLevel = &getGroupLevel;        // without it the UNIMPLEMENTED default answers while grouped
    }
}

#endif
