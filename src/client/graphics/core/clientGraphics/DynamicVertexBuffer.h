// install, remove, new/delete, ctor, dtor
// preLoad, postLoad, getSortKey, begin
// DynamicVertexBuffer.h -- per-frame vertex data (lock / write / unlock / draw once). 0x20 bytes.
// Layout: HardwareVertexBuffer (0x10), m_graphicsData +0x10, m_sortKey +0x14, m_data +0x18, m_numberOfVertices +0x1c.
#ifndef SWG_CLIENT_GRAPHICS_CORE_DYNAMICVERTEXBUFFER_H
#define SWG_CLIENT_GRAPHICS_CORE_DYNAMICVERTEXBUFFER_H

#include "clientGraphics/HardwareVertexBuffer.h"
#include "clientGraphics/VertexBufferIterator.h"
#include "../../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT
#include "../../ClientGraphics/EngineObjectLayout.h"         // the fields the graphics plugin reads, per architecture

// vtable (verified against the plugin's Direct3d9_DynamicVertexBufferData, s207_r.dll vtable)
//   [0] dtor, [1] lock(n, forceDiscard), [2] unlock(n), [3] unlock(), [4] getDescriptor, [5] getNumberOfLockableDynamicVertices, [6] getSortKey.
// The two unlock overloads have distinct names here because the order of overloaded virtuals in a vtable is compiler specific.
class DynamicVertexBufferGraphicsData
{
public:
    virtual ~DynamicVertexBufferGraphicsData();
    virtual void *lock(int numberOfVertices, bool forceDiscard) = 0;
    virtual void  unlockCount(int numberOfVertices) = 0;
    virtual void  unlock() = 0;
    virtual const VertexBufferDescriptor &getDescriptor() const = 0;
    virtual int   getNumberOfLockableDynamicVertices(bool withDiscard) = 0;
    virtual int   getSortKey() = 0;
};

class DynamicVertexBuffer : public HardwareVertexBuffer
{
public:
    static void install();
    static void *operator new(size_t size);
    static void  operator delete(void *pointer);

    explicit DynamicVertexBuffer(const VertexBufferFormat &format);
    virtual ~DynamicVertexBuffer();

    virtual int getSortKey() const { return m_sortKey; }

    int  getNumberOfLockableDynamicVertices(bool withDiscard = true) { return m_graphicsData->getNumberOfLockableDynamicVertices(withDiscard); }
    void lock(int numberOfVertices, bool forceDiscard = false);
    void unlock();
    void unlock(int numberOfVertices);

    VertexBufferWriteIterator begin() { return VertexBufferWriteIterator(*this, m_data); }
    VertexBufferWriteIterator end() { return VertexBufferWriteIterator(*this, m_data + m_numberOfVertices * m_descriptor->vertexSize); }

protected:
    virtual VertexBufferWriteIterator preLoad(int numberOfVertices);    // returns an iterator over NULL: dynamic buffers cannot be loaded
    virtual void postLoad();

private:
    static void remove();
    DynamicVertexBuffer();
    DynamicVertexBuffer(const DynamicVertexBuffer &);
    DynamicVertexBuffer &operator=(const DynamicVertexBuffer &);

    DynamicVertexBufferGraphicsData *m_graphicsData;   // +0x10
    int                              m_sortKey;        // +0x14
    uint8_t                         *m_data;           // +0x18
    int                              m_numberOfVertices;   // +0x1c

public:
    // the fields the graphics plugin reads by offset (EngineObjectLayout.h), on every architecture
    static void pluginLayoutChecks()
    {
        SWG_PORTABLE_LAYOUT(offsetof(DynamicVertexBuffer, m_graphicsData) == EngineObjectLayout::DynamicVertexBuffer::graphicsData, "DynamicVertexBuffer: the graphics data the plugin reads");
    }
};

SWG_ORIGINAL_LAYOUT(sizeof(DynamicVertexBuffer) == 0x20, "DynamicVertexBuffer is 0x20 bytes (MemoryBlockManager element size)");

#endif
