// MemoryBlockManager.h -- fixed-size element pool allocator.
#ifndef SWG_FOUNDATION_MEMORYBLOCKMANAGER_H
#define SWG_FOUNDATION_MEMORYBLOCKMANAGER_H
#include "LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class MemoryBlockManager
{
public:
    MemoryBlockManager(const char *name, bool shared, int elementSize, int elementsPerBlock, int minimumBlockCount,
                       int maximumBlockCount);
    ~MemoryBlockManager();

    int   getElementSize() const;
    void *allocate(bool unused = false);
    void  free(void *element);
    int   getAllocatedCount() const;
    bool  isFull() const;
    const char *getName() const { return m_name; }

    static void install(bool debugDumpOnRemove);
    static void remove();                         // clears the shared map
    // memoryBlockManagerForceAllNonShared DebugFlag (SharedFoundation section) -- not registered with DebugFlags here; set through this setter.
    static void setForceAllNonShared(bool enable);
    static bool getForceAllNonShared();
    static bool getDebugDumpOnRemove();
    static int  getSharedBlockDataCount();         // size of the shared map

    struct BlockData;

private:
    MemoryBlockManager(const MemoryBlockManager &);
    MemoryBlockManager &operator=(const MemoryBlockManager &);

    const char *m_name;
    bool        m_shared;
    int         m_allocatedCount;
    BlockData  *m_blockData;
};

SWG_ORIGINAL_LAYOUT(sizeof(MemoryBlockManager) == 0x10, "MemoryBlockManager is 0x10 bytes (plugin allocates 0x10)");

// The element size a pool is created with (new code, no counterpart in the original).  The original passes the literal size of its 32-bit object (0x34 for BoxExtent, ...); x86 keeps that
// literal (an x86 Release SWG_ORIGINAL_LAYOUT assert of each class pins sizeof(T) <= the literal, so the value and the object code are the original's),
// x64 objects are larger (8-byte pointers, vtable pointers), so there the pool is sized by sizeof(T).  Never smaller than the object on x86 either: a
// Debug build's checked-iterator containers make some objects larger than the original's (RibbonAppearance::LocalShaderPrimitive, ShaderSet::Primitive,
// whose size asserts are Release-only), and a pool of the literal would hand out elements too small for them.  The arguments are constants at every
// site, so the comparison folds away.  Use at every `new MemoryBlockManager(` site whose element is a class (checks it).
template <class T>
inline int memoryBlockElementSize(int originalSize)
{
#if SWG_LAYOUT_ORIGINAL_ARCH
    return static_cast<int>(sizeof(T)) > originalSize ? static_cast<int>(sizeof(T)) : originalSize;
#else
    (void)originalSize;
    return static_cast<int>(sizeof(T));
#endif
}

#endif
