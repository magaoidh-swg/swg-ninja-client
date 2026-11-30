// ClientNoBuildNotification.h -- the NoBuildNotification of the client: the no-build radius comes from the shared object template of the notified object, and the
// notified objects are listed (the _DEBUG "renderNoBuildRadii" overlay walks that list; the overlay itself does not exist in the release client).
//
#ifndef SWG_CLIENT_GAME_STRUCTURE_CLIENTNOBUILDNOTIFICATION_H
#define SWG_CLIENT_GAME_STRUCTURE_CLIENTNOBUILDNOTIFICATION_H

#include "NoBuildNotification.h"

class ObjectList;

class ClientNoBuildNotification : public NoBuildNotification
{
public:
    static void install();
    static ClientNoBuildNotification &getInstance();
    static const ObjectList &getObjectList();

    ClientNoBuildNotification();
    virtual ~ClientNoBuildNotification();

    virtual void addToWorld(Object &object) const;
    virtual void removeFromWorld(Object &object) const;

private:
    ClientNoBuildNotification(const ClientNoBuildNotification &);
    ClientNoBuildNotification &operator=(const ClientNoBuildNotification &);
};

#endif
