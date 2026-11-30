#include "clientGraphics/DynamicVertexBuffer.h"
#include "clientGraphics/Graphics.h"
#include "ExitChain.h"
#include "MemoryBlockManager.h"

namespace
{
    MemoryBlockManager *ms_memoryBlockManager;
}

DynamicVertexBufferGraphicsData::~DynamicVertexBufferGraphicsData() {}

void DynamicVertexBuffer::install()
{
    ms_memoryBlockManager = new MemoryBlockManager("DynamicVertexBuffer", true, 0x20, 0, 0, 0);
    ExitChain::add(&DynamicVertexBuffer::remove, "DynamicVertexBuffer::remove()", 0, false);
}

void DynamicVertexBuffer::remove()
{
    delete ms_memoryBlockManager;
    ms_memoryBlockManager = nullptr;
}

void *DynamicVertexBuffer::operator new(size_t) { return ms_memoryBlockManager->allocate(false); }
void DynamicVertexBuffer::operator delete(void *pointer) { ms_memoryBlockManager->free(pointer); }

DynamicVertexBuffer::DynamicVertexBuffer(const VertexBufferFormat &format)
: HardwareVertexBuffer(T_dynamic, format), m_graphicsData(nullptr), m_sortKey(0), m_data(nullptr), m_numberOfVertices(0)
{
    m_graphicsData = Graphics::createVertexBufferData(*this);
    m_descriptor = &m_graphicsData->getDescriptor();                         // vtable +0x10
    m_sortKey = m_graphicsData->getSortKey();                                // vtable +0x18
}

DynamicVertexBuffer::~DynamicVertexBuffer()
{
    delete m_graphicsData;
    m_data = nullptr;
}

// the 2005 build neither fatals nor locks: it returns an iterator with a NULL data pointer
VertexBufferWriteIterator DynamicVertexBuffer::preLoad(int)
{
    return VertexBufferWriteIterator(*this, nullptr);
}

void DynamicVertexBuffer::postLoad() {}

// inline in the exe (see Graphics::drawPoint: lock = vtable +4 with (count, false); unlock = vtable +0xc)
void DynamicVertexBuffer::lock(int numberOfVertices, bool forceDiscard)
{
    m_numberOfVertices = numberOfVertices;
    m_data = static_cast<uint8_t *>(m_graphicsData->lock(numberOfVertices, forceDiscard));
}

void DynamicVertexBuffer::unlock()
{
    m_graphicsData->unlock();
    m_data = nullptr;
}

void DynamicVertexBuffer::unlock(int numberOfVertices)
{
    m_graphicsData->unlockCount(numberOfVertices);
    m_data = nullptr;
}
