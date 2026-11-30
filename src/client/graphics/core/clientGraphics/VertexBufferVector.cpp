// see VertexBufferVector.h
#include "clientGraphics/VertexBufferVector.h"

#include "clientGraphics/Graphics.h"

VertexBufferVectorGraphicsData::~VertexBufferVectorGraphicsData() {}

namespace
{
    // the element storage of the STLport vector: exactly `count` slots (a vector grown by push_back from empty holds 1, then 2 elements)
    HardwareVertexBuffer **allocateSlots(int count) { return new HardwareVertexBuffer *[static_cast<unsigned>(count)]; }
}

VertexBufferVector::VertexBufferVector(HardwareVertexBuffer &vertexBuffer)
: m_vertexBuffers(new BufferList),
  m_graphicsData(nullptr)
{
    m_vertexBuffers->m_begin = allocateSlots(1);
    m_vertexBuffers->m_begin[0] = &vertexBuffer;
    m_vertexBuffers->m_end = m_vertexBuffers->m_begin + 1;
    m_vertexBuffers->m_endOfStorage = m_vertexBuffers->m_end;
    m_graphicsData = Graphics::createVertexBufferVectorData(*this);
}

VertexBufferVector::VertexBufferVector(HardwareVertexBuffer &vertexBuffer0, HardwareVertexBuffer &vertexBuffer1)
: m_vertexBuffers(new BufferList),
  m_graphicsData(nullptr)
{
    m_vertexBuffers->m_begin = allocateSlots(2);
    m_vertexBuffers->m_begin[0] = &vertexBuffer0;
    m_vertexBuffers->m_begin[1] = &vertexBuffer1;
    m_vertexBuffers->m_end = m_vertexBuffers->m_begin + 2;
    m_vertexBuffers->m_endOfStorage = m_vertexBuffers->m_end;
    m_graphicsData = Graphics::createVertexBufferVectorData(*this);
}

VertexBufferVector::~VertexBufferVector()
{
    if (m_vertexBuffers)
    {
        delete[] m_vertexBuffers->m_begin;
        delete m_vertexBuffers;
    }
    delete m_graphicsData;                                                  // vtable slot 0 (deleting destructor)
}

int VertexBufferVector::getNumberOfVertexBuffers() const { return static_cast<int>(m_vertexBuffers->m_end - m_vertexBuffers->m_begin); }

HardwareVertexBuffer *VertexBufferVector::getVertexBuffer(int index) const { return m_vertexBuffers->m_begin[index]; }
