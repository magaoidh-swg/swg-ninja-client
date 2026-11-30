// BattlefieldMarkerObject.h -- the marker object of a battlefield (the center / boundary stake the server creates for a PvP battlefield).  It is a tangible
// object without behaviour of its own on the client.
//
#ifndef SWG_CLIENT_GAME_STRUCTURE_BATTLEFIELDMARKEROBJECT_H
#define SWG_CLIENT_GAME_STRUCTURE_BATTLEFIELDMARKEROBJECT_H

#include "TangibleObject.h"

class SharedBattlefieldMarkerObjectTemplate;

class BattlefieldMarkerObject : public TangibleObject
{
public:
    explicit BattlefieldMarkerObject(const SharedBattlefieldMarkerObjectTemplate *newTemplate);
    virtual ~BattlefieldMarkerObject();

private:
    BattlefieldMarkerObject();
    BattlefieldMarkerObject(const BattlefieldMarkerObject &);
    BattlefieldMarkerObject &operator=(const BattlefieldMarkerObject &);
};

#endif
