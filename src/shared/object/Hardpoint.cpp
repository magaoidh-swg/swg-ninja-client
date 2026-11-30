// Hardpoint.cpp -- see Hardpoint.h.
#include "Hardpoint.h"

#include <cstddef>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

Hardpoint::Hardpoint(const char *newName, const Transform &newTransform)
: m_name(newName, false),
  m_transform(newTransform)
{
    SWG_ORIGINAL_LAYOUT(offsetof(Hardpoint, m_transform) == 0x10, "Hardpoint layout recovered");
}
