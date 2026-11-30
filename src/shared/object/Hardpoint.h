// Hardpoint.h -- a named attachment frame of an AppearanceTemplate.
//
#ifndef SWG_SHARED_OBJECT_HARDPOINT_H
#define SWG_SHARED_OBJECT_HARDPOINT_H

#include "CrcStrings.h"
#include "Transform.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Hardpoint
{
public:
    struct LessNameComparator
    {
        bool operator()(const Hardpoint *lhs, const Hardpoint *rhs) const { return lhs->getName() < rhs->getName(); }
        bool operator()(const CrcString &lhs, const Hardpoint *rhs) const { return lhs < rhs->getName(); }
        bool operator()(const Hardpoint *lhs, const CrcString &rhs) const { return lhs->getName() < rhs; }
    };

    Hardpoint(const char *newName, const Transform &newTransform);
    const CrcString &getName() const { return m_name; }
    const Transform &getTransform() const { return m_transform; }

private:
    Hardpoint();
    Hardpoint(const Hardpoint &);
    Hardpoint &operator=(const Hardpoint &);

    PersistentCrcString m_name;    // +0
    Transform m_transform;         // +0x10
};

SWG_ORIGINAL_LAYOUT(sizeof(Hardpoint) == 0x40, "Hardpoint is 0x40 bytes");

#endif
