#include "clientGraphics/StaticVertexBuffer.h"
#include "clientGraphics/Graphics.h"
#include "ExitChain.h"
#include "MemoryBlockManager.h"

static_assert(sizeof(StaticVertexBuffer) <= 0x24, "pool element too small");
namespace
{
    MemoryBlockManager *ms_memoryBlockManager;
}

StaticVertexBufferGraphicsData::~StaticVertexBufferGraphicsData() {}

void StaticVertexBuffer::install()
{
    ms_memoryBlockManager = new MemoryBlockManager("StaticVertexBuffer", true, 0x24, 0, 0, 0);
    ExitChain::add(&StaticVertexBuffer::remove, "StaticVertexBuffer::remove()", 0, false);
}

void StaticVertexBuffer::remove()
{
    delete ms_memoryBlockManager;
    ms_memoryBlockManager = nullptr;
}

void *StaticVertexBuffer::operator new(size_t) { return ms_memoryBlockManager->allocate(false); }
void StaticVertexBuffer::operator delete(void *pointer) { ms_memoryBlockManager->free(pointer); }

// the plugin allocates the vertex storage; descriptor and sort key come from it
StaticVertexBuffer::StaticVertexBuffer(const VertexBufferFormat &format, int numberOfVertices)
: HardwareVertexBuffer(T_static, format), m_graphicsData(nullptr), m_sortKey(0), m_numberOfVertices(numberOfVertices), m_data(nullptr), m_lockedReadOnly(false)
{
    m_graphicsData = Graphics::createVertexBufferData(*this);
    m_descriptor = &m_graphicsData->getDescriptor();                         // vtable +4
    m_sortKey = m_graphicsData->getSortKey();                                // vtable +8
}

// format and vertices come from a VTXA form
StaticVertexBuffer::StaticVertexBuffer(Iff &iff)
: HardwareVertexBuffer(T_static), m_graphicsData(nullptr), m_sortKey(0), m_numberOfVertices(0), m_data(nullptr), m_lockedReadOnly(false)
{
    load(iff);
}

StaticVertexBuffer::~StaticVertexBuffer()
{
    delete m_graphicsData;
}

// creates the plugin storage for the (now known) format and hands out a write iterator over the locked data
VertexBufferWriteIterator StaticVertexBuffer::preLoad(int numberOfVertices)
{
    m_numberOfVertices = numberOfVertices;
    m_graphicsData = Graphics::createVertexBufferData(*this);
    m_descriptor = &m_graphicsData->getDescriptor();
    m_sortKey = m_graphicsData->getSortKey();
    m_lockedReadOnly = false;
    m_data = static_cast<uint8_t *>(m_graphicsData->lock(false));            // vtable +0xc
    return VertexBufferWriteIterator(*this, m_data);
}

void StaticVertexBuffer::postLoad()
{
    m_data = nullptr;
    m_graphicsData->unlock();                                                // vtable +0x10
}

// inline in the exe
void StaticVertexBuffer::lock()
{
    m_lockedReadOnly = false;
    m_data = static_cast<uint8_t *>(m_graphicsData->lock(false));
}

void StaticVertexBuffer::lockReadOnly() const
{
    m_lockedReadOnly = true;
    m_data = static_cast<uint8_t *>(m_graphicsData->lock(true));
}

void StaticVertexBuffer::unlock() const
{
    m_data = nullptr;
    m_graphicsData->unlock();
}
