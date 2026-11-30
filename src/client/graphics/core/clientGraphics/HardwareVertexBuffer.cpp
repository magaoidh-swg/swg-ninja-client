#include "clientGraphics/HardwareVertexBuffer.h"

HardwareVertexBuffer::HardwareVertexBuffer(Type type, const VertexBufferFormat &format)
: VertexBuffer(format), m_type(type)
{
}

HardwareVertexBuffer::HardwareVertexBuffer(Type type)
: VertexBuffer(), m_type(type)
{
}

HardwareVertexBuffer::~HardwareVertexBuffer()
{
}

int HardwareVertexBuffer::getSortKey() const
{
    return -1;
}
