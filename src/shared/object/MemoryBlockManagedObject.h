// MemoryBlockManagedObject.h -- an Object whose instances are allocated from a MemoryBlockManager (client effects create many plain Objects).
//
#ifndef SWG_SHARED_OBJECT_MEMORYBLOCKMANAGEDOBJECT_H
#define SWG_SHARED_OBJECT_MEMORYBLOCKMANAGEDOBJECT_H

#include "Object.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class MemoryBlockManagedObject : public Object
{
public:
    static void install();
    static void remove();
    static bool isInstalled();
    static void *operator new(size_t size);
    static void *operator new(size_t size, void *place);
    static void operator delete(void *pointer);
    static void operator delete(void *pointer, void *place);

    MemoryBlockManagedObject();
    virtual ~MemoryBlockManagedObject();

private:
    MemoryBlockManagedObject(const MemoryBlockManagedObject &);
    MemoryBlockManagedObject &operator=(const MemoryBlockManagedObject &);
};

SWG_ORIGINAL_LAYOUT(sizeof(MemoryBlockManagedObject) == 0xa0, "MemoryBlockManagedObject adds no data to Object (block size 0xa0)");

#endif
