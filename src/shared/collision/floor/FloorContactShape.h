// FloorContactShape.h -- the payload of a footprint / floor MultiList link: one FloorLocator contact point.
#ifndef SWG_SHARED_COLLISION_FLOOR_FLOORCONTACTSHAPE_H
#define SWG_SHARED_COLLISION_FLOOR_FLOORCONTACTSHAPE_H

#include "BaseClass.h"
#include "FloorLocator.h"
#include "../../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class FloorContactShape : public BaseClass
{
public:
    FloorContactShape() : BaseClass(), m_contact(), m_backupContact() {}
    virtual ~FloorContactShape() {}

    FloorLocator m_contact;
    FloorLocator m_backupContact;
};

SWG_ORIGINAL_LAYOUT(sizeof(FloorContactShape) == 0x84, "FloorContactShape layout recovered");

#endif
