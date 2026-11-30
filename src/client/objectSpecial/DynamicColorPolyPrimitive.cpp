// DynamicColorPolyPrimitive.cpp -- see DynamicColorPolyPrimitive.h.
#include "DynamicColorPolyPrimitive.h"

#include "clientGraphics/DynamicVertexBuffer.h"
#include "clientGraphics/VertexBufferFormat.h"

DynamicColorPolyPrimitive::DynamicColorPolyPrimitive(const Appearance &owner, const VertexList &verts, const VectorArgb &color) : SimplePolyPrimitive(owner, verts, color) {}

DynamicColorPolyPrimitive::~DynamicColorPolyPrimitive() {}

// a DynamicVertexBuffer of the format 9 (position | color0)
HardwareVertexBuffer *DynamicColorPolyPrimitive::createVertexBuffer() const
{
    VertexBufferFormat format;
    format.setFlags(getVertexFormatFlags());
    return new DynamicVertexBuffer(format);
}

// the whole fan is written again with the current colour (the original has no test for the buffer: alter has made it), then the base class binds it
void DynamicColorPolyPrimitive::prepareToDraw() const
{
    DynamicVertexBuffer *const buffer = dynamic_cast<DynamicVertexBuffer *>(m_vertexBuffer);
    const int count = static_cast<int>(m_verts.size());
    buffer->lock(getFanVertexCount(count));                                     // +0x1c = the vertex count, +0x18 = the graphics data's lock(count, 0)
    VertexBufferWriteIterator v = buffer->begin();
    const VectorArgb color = getColor();                                        // slot 24
    const PackedArgb packed(color);
    for (int i = 0; i < count; ++i)
    {
        v.setPosition(m_verts[static_cast<size_t>(i)]);
        v.setColor0(packed);
        ++v;
    }
    for (int i = count - 2; i != 0; --i)
    {
        v.setPosition(m_verts[static_cast<size_t>(i)]);
        v.setColor0(packed);
        ++v;
    }
    buffer->unlock();
    SimplePolyPrimitive::prepareToDraw();
}

void DynamicColorPolyPrimitive::setColor(VectorArgb color) { m_color = color; }

VectorArgb DynamicColorPolyPrimitive::getColor() const { return m_color; }
