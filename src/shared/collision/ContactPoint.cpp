// ContactPoint.cpp -- see ContactPoint.h.
#include "ContactPoint.h"

#include "CollisionIff.h"

void ContactPoint::read_0000(Iff &iff)
{
    m_position = CollisionIff::readFloatVector(iff);
    m_offset = iff.read_float();
    m_surface = nullptr;
    m_hitId = iff.read_int32();
}

void ContactPoint::write(Iff &) const
{
    Warning("UNIMPLEMENTED: ContactPoint::write: Iff writing is not part of the reconstruction");
}
