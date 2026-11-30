// MemoryBlockManager.cpp -- see MemoryBlockManager.h for the behaviour.
#include "MemoryBlockManager.h"
#include "ExitChain.h"
#include "Fatal.h"

#include <cstdlib>
#include <map>
#include <mutex>

// BlockData (0x20 bytes in the original; same field order).
struct MemoryBlockManager::BlockData
{
    struct BlockNode { BlockNode *next; char *data; };   // 8 bytes: operator new(8)

    int         refCount;          // +0x00
    BlockNode  *blocks;            // +0x04
    void       *freeList;          // +0x08
    int         elementSize;       // +0x0c
    int         elementsPerBlock;  // +0x10
    int         blockCount;        // +0x14
    int         maxBlocks;         // +0x18
    int         allocatedElements; // +0x1c

    // shared flavour
    explicit BlockData(int elementSizeIn)
        : refCount(0), blocks(nullptr), freeList(nullptr), elementSize(elementSizeIn), elementsPerBlock(64),
          blockCount(0), maxBlocks(0), allocatedElements(0)
    {
    }

    // private flavour: pre-allocates `minimumBlocks` blocks
    BlockData(int elementSizeIn, int perBlock, int minimumBlocks, int maximumBlocks)
        : refCount(0), blocks(nullptr), freeList(nullptr), elementSize(elementSizeIn), elementsPerBlock(perBlock),
          blockCount(0), maxBlocks(maximumBlocks), allocatedElements(0)
    {
        for (int i = 0; i < minimumBlocks; ++i)
            growBlock();
    }

    void growBlock()
    {
        // stride == elementSize on x86 (elementSize >= 4 == sizeof(void*)); wider on 64-bit hosts so the free-list link fits, and a
        // multiple of 16 there so that every element of a block is as aligned as operator new[] results (an object with 8-byte pointers / doubles).
        size_t stride = elementSize < static_cast<int>(sizeof(void *)) ? sizeof(void *) : static_cast<size_t>(elementSize);
#if !SWG_LAYOUT_ORIGINAL_ARCH
        stride = (stride + 15u) & ~static_cast<size_t>(15u);
#endif
        BlockNode *node = new BlockNode;
        node->data = static_cast<char *>(::operator new[](stride * static_cast<size_t>(elementsPerBlock)));
        node->next = blocks;
        blocks = node;
        char *element = node->data;
        for (int i = elementsPerBlock; i != 0; --i)
        {
            pushFree(element);
            element += stride;
        }
        ++blockCount;
    }

    void pushFree(void *element)
    {
        *static_cast<void **>(element) = freeList;
        freeList = element;
    }

    bool isFull() const
    {
        return maxBlocks != 0 && elementsPerBlock * maxBlocks <= allocatedElements;
    }

    void *popFree()
    {
        if (!freeList)
            growBlock();
        void *element = freeList;
        freeList = *static_cast<void **>(element);
        ++allocatedElements;
        return element;
    }

    void release(void *element)
    {
        pushFree(element);
        --allocatedElements;
    }

    // skipped by the original while ExitChain::isFataling
    void freeAllBlocks()
    {
        if (ExitChain::isFataling())
            return;
        while (blocks)
        {
            BlockNode *node = blocks;
            blocks = node->next;
            ::operator delete[](node->data);
            delete node;
        }
        blocks = nullptr;
        freeList = nullptr;
    }
};

namespace
{
    // critical section, shared map (key = element size), flags
    struct State
    {
        std::recursive_mutex lock;
        std::map<int, MemoryBlockManager::BlockData *> shared;
        bool forceAllNonShared = false;
        bool debugDumpOnRemove = false;
    };

    State &state()
    {
        static State *s = new State;  // intentionally leaked: managers may be destroyed during static teardown
        return *s;
    }
}

MemoryBlockManager::MemoryBlockManager(const char *name, bool shared, int elementSize, int elementsPerBlock,
                                       int minimumBlockCount, int maximumBlockCount)
    : m_name(name), m_shared(shared), m_allocatedCount(0), m_blockData(nullptr)
{
    State &st = state();
    int perBlock = elementsPerBlock;
    if (m_shared && st.forceAllNonShared)
    {
        m_shared = false;
        if (elementsPerBlock < 1)
            perBlock = 100;
    }
    if (elementSize < 4)
        elementSize = 4;

    if (!m_shared)
    {
        m_blockData = new BlockData(elementSize, perBlock, minimumBlockCount, maximumBlockCount);
        ++m_blockData->refCount;
        return;
    }

    std::lock_guard<std::recursive_mutex> guard(st.lock);
    std::map<int, BlockData *>::iterator it = st.shared.find(elementSize);
    if (it == st.shared.end())
    {
        BlockData *bd = new BlockData(elementSize);
        it = st.shared.insert(std::make_pair(elementSize, bd)).first;
    }
    m_blockData = it->second;
    ++m_blockData->refCount;
}

MemoryBlockManager::~MemoryBlockManager()
{
    if (ExitChain::isFataling())
        return;

    State &st = state();
    std::lock_guard<std::recursive_mutex> guard(st.lock);
    if (m_allocatedCount != 0)
        return;   // original leaves the object as-is

    if (--m_blockData->refCount < 1)
    {
        if (m_shared)
        {
            st.shared.erase(getElementSize());
        }
        m_blockData->freeAllBlocks();
        delete m_blockData;
    }
    m_blockData = nullptr;
    m_name = nullptr;
}

int MemoryBlockManager::getElementSize() const
{
    return m_blockData->elementSize;
}

int MemoryBlockManager::getAllocatedCount() const
{
    std::lock_guard<std::recursive_mutex> guard(state().lock);
    return m_allocatedCount;
}

bool MemoryBlockManager::isFull() const
{
    std::lock_guard<std::recursive_mutex> guard(state().lock);
    return m_blockData->isFull();
}

void *MemoryBlockManager::allocate(bool)
{
    std::lock_guard<std::recursive_mutex> guard(state().lock);
    if (m_blockData->isFull())
        return nullptr;
    ++m_allocatedCount;
    return m_blockData->popFree();
}

void MemoryBlockManager::free(void *element)
{
    if (!element)
        return;
    std::lock_guard<std::recursive_mutex> guard(state().lock);
    --m_allocatedCount;
    m_blockData->release(element);
}

void MemoryBlockManager::install(bool debugDumpOnRemove)
{
    State &st = state();
    st.debugDumpOnRemove = debugDumpOnRemove;
    // original registers DebugFlag SharedFoundation/memoryBlockManagerForceAllNonShared bound
    if (st.forceAllNonShared)
        FoundationDebug::report(FoundationDebug::RF_log, "MemoryBlockManager enabled memoryBlockManagerForceAllNonShared\n");
    ExitChain::add(&MemoryBlockManager::remove, "MemoryBlockManager::remove", 0, false);
}

// walks the shared map erasing nodes under the lock.
void MemoryBlockManager::remove()
{
    State &st = state();
    std::lock_guard<std::recursive_mutex> guard(st.lock);
    st.shared.clear();
}

void MemoryBlockManager::setForceAllNonShared(bool enable) { state().forceAllNonShared = enable; }
bool MemoryBlockManager::getForceAllNonShared() { return state().forceAllNonShared; }
bool MemoryBlockManager::getDebugDumpOnRemove() { return state().debugDumpOnRemove; }

int MemoryBlockManager::getSharedBlockDataCount()
{
    State &st = state();
    std::lock_guard<std::recursive_mutex> guard(st.lock);
    return static_cast<int>(st.shared.size());
}
