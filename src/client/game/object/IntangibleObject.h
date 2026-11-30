// IntangibleObject.h -- a client object that exists in inventories only (data pad items, schematics, waypoints ...): it has an appearance for icons but no
// world presence.
//
#ifndef SWG_CLIENT_GAME_OBJECT_INTANGIBLEOBJECT_H
#define SWG_CLIENT_GAME_OBJECT_INTANGIBLEOBJECT_H

#include "ClientObject.h"

class IntangibleObject : public ClientObject
{
public:
    explicit IntangibleObject(const SharedObjectTemplate *newTemplate);
    virtual ~IntangibleObject();

    int getCount() const { return m_count.get(); }
    void setCount(int count);

    // IsFlattenedTheaterMessage with the flag set -- the object gets the terrain modification layer "terrain/poi_small.lay" (a circle that levels the
    // ground and clears the flora around a lair or a point of interest): TerrainModificationHelper::importLayer, then ClientObject::setLayer
    void makeFlattenedTheater();

private:
    IntangibleObject(const IntangibleObject &);
    IntangibleObject &operator=(const IntangibleObject &);

    Archive::AutoDeltaVariable<int> m_count;   // +0x288
};

#endif
