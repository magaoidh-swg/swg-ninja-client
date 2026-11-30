// install, remove, ctor, Iff ctor, dtor, preLoad
// postLoad, getSortKey, graphics-data dtor
// StaticVertexBuffer.h -- vertex data that is written once and drawn many times. 0x24 bytes (MemoryBlockManager "StaticVertexBuffer").
// Layout: HardwareVertexBuffer (0x10), m_graphicsData +0x10, m_sortKey +0x14, m_numberOfVertices +0x18, m_data +0x1c, m_lockedReadOnly +0x20.
#ifndef SWG_CLIENT_GRAPHICS_CORE_STATICVERTEXBUFFER_H
#define SWG_CLIENT_GRAPHICS_CORE_STATICVERTEXBUFFER_H

#include "clientGraphics/HardwareVertexBuffer.h"
#include "clientGraphics/VertexBufferIterator.h"
#include "../../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT
#include "../../ClientGraphics/EngineObjectLayout.h"         // the fields the graphics plugin reads, per architecture

class Iff;

// vtable: [0] dtor, [1] getDescriptor, [2] getSortKey, [3] lock(readOnly), [4] unlock
class StaticVertexBufferGraphicsData
{
public:
    virtual ~StaticVertexBufferGraphicsData();
    virtual const VertexBufferDescriptor &getDescriptor() const = 0;
    virtual int   getSortKey() = 0;
    virtual void *lock(bool readOnly) = 0;
    virtual void  unlock() = 0;
};

class StaticVertexBuffer : public HardwareVertexBuffer
{
public:
    static void install();
    static void *operator new(size_t size);
    static void  operator delete(void *pointer);

    StaticVertexBuffer(const VertexBufferFormat &format, int numberOfVertices);
    explicit StaticVertexBuffer(Iff &iff);
    virtual ~StaticVertexBuffer();

    virtual int getSortKey() const { return m_sortKey; }
    int  getNumberOfVertices() const { return m_numberOfVertices; }

    void lock();
    void lockReadOnly() const;
    void unlock() const;
    VertexBufferReadIterator      beginReadOnly() const { return VertexBufferReadIterator(*this, m_data); }
    VertexBufferReadIterator      endReadOnly() const { return VertexBufferReadIterator(*this, m_data + m_numberOfVertices * m_descriptor->vertexSize); }
    VertexBufferReadWriteIterator begin() { return VertexBufferReadWriteIterator(*this, m_data); }
    VertexBufferReadWriteIterator end() { return VertexBufferReadWriteIterator(*this, m_data + m_numberOfVertices * m_descriptor->vertexSize); }

protected:
    virtual VertexBufferWriteIterator preLoad(int numberOfVertices);
    virtual void postLoad();

private:
    static void remove();
    StaticVertexBuffer();
    StaticVertexBuffer(const StaticVertexBuffer &);
    StaticVertexBuffer &operator=(const StaticVertexBuffer &);

    StaticVertexBufferGraphicsData *m_graphicsData;   // +0x10
    int                             m_sortKey;        // +0x14
    int                             m_numberOfVertices;   // +0x18
    mutable uint8_t                *m_data;           // +0x1c
    mutable bool                    m_lockedReadOnly; // +0x20

public:
    // the fields the graphics plugin reads by offset (EngineObjectLayout.h), on every architecture
    static void pluginLayoutChecks()
    {
        SWG_PORTABLE_LAYOUT(offsetof(StaticVertexBuffer, m_graphicsData) == EngineObjectLayout::StaticVertexBuffer::graphicsData &&
                            offsetof(StaticVertexBuffer, m_numberOfVertices) == EngineObjectLayout::StaticVertexBuffer::numberOfVertices, "StaticVertexBuffer: the fields the plugin reads");
    }
};

SWG_ORIGINAL_LAYOUT(sizeof(StaticVertexBuffer) == 0x24, "StaticVertexBuffer is 0x24 bytes (MemoryBlockManager element size)");

#endif
