// UniverseObject.h -- a client object that exists outside of the 3d world (groups, guilds, the universe object itself).
//
#ifndef SWG_CLIENT_GAME_OBJECT_UNIVERSEOBJECT_H
#define SWG_CLIENT_GAME_OBJECT_UNIVERSEOBJECT_H

#include "ClientObject.h"

class UniverseObject : public ClientObject
{
public:
    explicit UniverseObject(const SharedObjectTemplate *newTemplate);
    virtual ~UniverseObject();

protected:
    // GroupObject / GuildObject constructors pass their own notification
    UniverseObject(const SharedObjectTemplate *newTemplate, const ObjectNotification *notification);

private:
    UniverseObject(const UniverseObject &);
    UniverseObject &operator=(const UniverseObject &);
};

#endif
