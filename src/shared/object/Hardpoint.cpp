// Hardpoint.cpp -- see Hardpoint.h.
#include "Hardpoint.h"

#include <cstddef>

Hardpoint::Hardpoint(const char *newName, const Transform &newTransform)
: m_name(newName, false),
  m_transform(newTransform)
{
    static_assert(offsetof(Hardpoint, m_transform) == 0x10, "Hardpoint layout recovered");
}
