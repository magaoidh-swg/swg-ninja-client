// HardpointObject.h -- an Object that follows a named hardpoint of the appearance of the object it is attached to.
//
//
// snapToPosition: when the hardpoint name is not empty, the object has a parent (the attached-to object at +0x34, no child-object check), the parent has an
// appearance that isLoaded() and findHardpoint(name) succeeds, and the hardpoint transform differs bitwise (12 dwords) from this object's
// object-to-parent transform, then the transform is replaced and positionAndRotationChanged(false, oldPosition) runs (Object::setTransform_o2p).
#ifndef SWG_CLIENT_OBJECT_HARDPOINTOBJECT_H
#define SWG_CLIENT_OBJECT_HARDPOINTOBJECT_H

#include "CrcStrings.h"
#include "Object.h"

#include <cstddef>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class HardpointObject : public Object
{
public:
    static void install();
    static void remove();
    static void *operator new(size_t size);
    static void operator delete(void *pointer);

    HardpointObject();
    explicit HardpointObject(const CrcString &hardpointName);
    virtual ~HardpointObject();

    virtual float alter(float elapsedTime);

    void snapToPosition();
    const CrcString &getHardpointName() const { return m_hardpointName; }
    void setHardpointName(const CrcString &hardpointName);

private:
    HardpointObject(const HardpointObject &);
    HardpointObject &operator=(const HardpointObject &);

    PersistentCrcString m_hardpointName;                    // +0xa0
};

SWG_ORIGINAL_LAYOUT(sizeof(HardpointObject) == 0xb0, "HardpointObject is 0xb0 bytes (MemoryBlockManager element size)");

#endif
