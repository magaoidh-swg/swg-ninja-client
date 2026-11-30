// MemoryBlockManager.h -- fixed-size element pool allocator.
#ifndef SWG_FOUNDATION_MEMORYBLOCKMANAGER_H
#define SWG_FOUNDATION_MEMORYBLOCKMANAGER_H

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
    // memoryBlockManagerForceAllNonShared DebugFlag (SharedFoundation section) -- DebugFlags itself is out of scope.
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

#if defined(_M_IX86) || defined(__i386__)
static_assert(sizeof(MemoryBlockManager) == 0x10, "MemoryBlockManager is 0x10 bytes (plugin allocates 0x10)");
#endif

#endif
