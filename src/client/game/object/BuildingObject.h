// BuildingObject.h -- a building (player house, city hall, a portal layout building).  A TangibleObject whose cells are separate CellObjects; it adds the terrain
// modification layer of its template, the portal notification and the creatures-leave-the-cells handling when it is removed from the world.
//
#ifndef SWG_CLIENT_GAME_OBJECT_BUILDINGOBJECT_H
#define SWG_CLIENT_GAME_OBJECT_BUILDINGOBJECT_H

#include "TangibleObject.h"

class BuildingObject : public TangibleObject
{
public:
    explicit BuildingObject(const SharedObjectTemplate *newTemplate);
    virtual ~BuildingObject();

    virtual void addToWorld();
    virtual void removeFromWorld();
    virtual const void *getInteriorLayout() const;

private:
    BuildingObject(const BuildingObject &);
    BuildingObject &operator=(const BuildingObject &);
};

#endif
