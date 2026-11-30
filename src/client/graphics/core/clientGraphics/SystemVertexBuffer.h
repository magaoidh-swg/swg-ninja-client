// install, remove, new/delete, getDescriptorVertexSize
// descriptor builder, ctor, dtor, preLoad, postLoad
// getMinMax, beginReadOnly, endReadOnly, write
// SystemVertexBuffer.h -- CPU-side vertex array with the same iterator interface; it can not be drawn. 0x18 bytes.
// Layout: VertexBuffer (0xc), m_dataMemoryBlockManager +0xc, m_numberOfVertices +0x10, m_data +0x14.
// The vertex layout is a fixed packed layout (position, ooz, normal, color0, color1, texture sets) cached per format in a map
#ifndef SWG_CLIENT_GRAPHICS_CORE_SYSTEMVERTEXBUFFER_H
#define SWG_CLIENT_GRAPHICS_CORE_SYSTEMVERTEXBUFFER_H

#include "clientGraphics/VertexBuffer.h"
#include "clientGraphics/VertexBufferIterator.h"
#include "../../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class MemoryBlockManager;
class Vector;

class SystemVertexBuffer : public VertexBuffer
{
public:
    static void install();
    static int  getDescriptorVertexSize(const VertexBufferFormat &format);
    static const VertexBufferDescriptor &lookupDescriptor(const VertexBufferFormat &format);
    static void *operator new(size_t size);
    static void  operator delete(void *pointer);

    SystemVertexBuffer(const VertexBufferFormat &format, int numberOfVertices, MemoryBlockManager *memoryBlockManager = nullptr);
    virtual ~SystemVertexBuffer();

    int  getNumberOfVertices() const { return m_numberOfVertices; }
    void getMinMax(Vector &minExtent, Vector &maxExtent) const;
    void write(std::vector<uint8_t> &out) const;

    VertexBufferReadIterator      beginReadOnly() const { return VertexBufferReadIterator(*this, m_data); }
    VertexBufferReadIterator      endReadOnly() const { return VertexBufferReadIterator(*this, m_data + m_numberOfVertices * m_descriptor->vertexSize); }
    VertexBufferWriteIterator     beginWriteOnly() { return VertexBufferWriteIterator(*this, m_data); }
    VertexBufferWriteIterator     endWriteOnly() { return VertexBufferWriteIterator(*this, m_data + m_numberOfVertices * m_descriptor->vertexSize); }
    VertexBufferReadWriteIterator begin() { return VertexBufferReadWriteIterator(*this, m_data); }
    VertexBufferReadWriteIterator end() { return VertexBufferReadWriteIterator(*this, m_data + m_numberOfVertices * m_descriptor->vertexSize); }

protected:
    virtual VertexBufferWriteIterator preLoad(int numberOfVertices);    // iterator over NULL: system buffers can not be loaded
    virtual void postLoad();

private:
    static void remove();
    SystemVertexBuffer();
    SystemVertexBuffer(const SystemVertexBuffer &);
    SystemVertexBuffer &operator=(const SystemVertexBuffer &);

    MemoryBlockManager *const m_dataMemoryBlockManager;   // +0x0c
    int                       m_numberOfVertices;         // +0x10
    uint8_t                  *m_data;                     // +0x14
};

SWG_ORIGINAL_LAYOUT(sizeof(SystemVertexBuffer) == 0x18, "SystemVertexBuffer is 0x18 bytes (MemoryBlockManager element size)");

#endif
