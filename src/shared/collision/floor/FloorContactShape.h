// FloorContactShape.h -- the payload of a footprint / floor MultiList link: one FloorLocator contact point.
#ifndef SWG_SHARED_COLLISION_FLOOR_FLOORCONTACTSHAPE_H
#define SWG_SHARED_COLLISION_FLOOR_FLOORCONTACTSHAPE_H

#include "BaseClass.h"
#include "FloorLocator.h"

class FloorContactShape : public BaseClass
{
public:
    FloorContactShape() : BaseClass(), m_contact(), m_backupContact() {}
    virtual ~FloorContactShape() {}

    FloorLocator m_contact;
    FloorLocator m_backupContact;
};

static_assert(sizeof(void *) != 4 || sizeof(FloorContactShape) == 0x84, "FloorContactShape layout recovered");

#endif
