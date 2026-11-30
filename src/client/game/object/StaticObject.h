// StaticObject.h -- a client object with an appearance that never changes (decoration, buildout objects).
//
#ifndef SWG_CLIENT_GAME_OBJECT_STATICOBJECT_H
#define SWG_CLIENT_GAME_OBJECT_STATICOBJECT_H

#include "ClientObject.h"

class StaticObject : public ClientObject
{
public:
    explicit StaticObject(const SharedObjectTemplate *newTemplate);
    virtual ~StaticObject();

    virtual StaticObject *asStaticObject();
    virtual const StaticObject *asStaticObject() const;
    virtual void endBaselines();

private:
    StaticObject(const StaticObject &);
    StaticObject &operator=(const StaticObject &);
};

#endif
