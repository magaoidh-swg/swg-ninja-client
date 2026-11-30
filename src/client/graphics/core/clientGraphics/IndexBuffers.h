// HardwareIndexBuffer, StaticIndexBuffer
// exports, DynamicIndexBuffer, graphics-data dtors.
// SystemIndexBuffer: NO standalone code exists in the 2005 image (everything is inline or the class is unused); it is written after
//
// IndexBuffers.h -- 16-bit index storage.
//   HardwareIndexBuffer  vtable +0, m_type +4                                       (8 bytes)
//   StaticIndexBuffer    + m_numberOfIndices +8, m_graphicsData +0xc, m_indexData +0x10, m_readOnly +0x14   (0x18 bytes)
//   DynamicIndexBuffer   + m_graphicsData +8, m_numberOfIndices +0xc, m_indexData +0x10                      (0x14 bytes)
// Graphics-data vtables: Static { [0] dtor, [1] lock(readOnly) -> Index*, [2] unlock() }, Dynamic { [0] dtor, [1] lock(n) -> Index*, [2] unlock() }.
#ifndef SWG_CLIENT_GRAPHICS_CORE_INDEXBUFFERS_H
#define SWG_CLIENT_GRAPHICS_CORE_INDEXBUFFERS_H

#include <cstddef>
#include <cstdint>
#include "../../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT
#include "../../ClientGraphics/EngineObjectLayout.h"         // the fields the graphics plugin reads, per architecture

typedef uint16_t Index;     // same type as in Graphics.h

class HardwareIndexBuffer
{
public:
    enum Type
    {
        T_static,
        T_dynamic
    };

    explicit HardwareIndexBuffer(Type type) : m_type(type) {}
    virtual ~HardwareIndexBuffer();
    Type getType() const { return m_type; }

private:
    HardwareIndexBuffer(const HardwareIndexBuffer &);
    HardwareIndexBuffer &operator=(const HardwareIndexBuffer &);

    Type m_type;                                             // +4

public:
    // the fields the graphics plugin reads by offset (EngineObjectLayout.h), on every architecture
    static void pluginLayoutChecks()
    {
        SWG_PORTABLE_LAYOUT(offsetof(HardwareIndexBuffer, m_type) == EngineObjectLayout::HardwareIndexBuffer::type, "HardwareIndexBuffer: the type the plugin reads");
    }
};

class StaticIndexBufferGraphicsData
{
public:
    virtual ~StaticIndexBufferGraphicsData();
    virtual Index *lock(bool readOnly) = 0;
    virtual void   unlock() = 0;
};

class StaticIndexBuffer : public HardwareIndexBuffer
{
public:
    StaticIndexBuffer(int numberOfIndices);
    virtual ~StaticIndexBuffer();

    int          getNumberOfIndices() const { return m_numberOfIndices; }
    void         lock();
    void         lockReadOnly() const;
    void         unlock() const;
    const Index *beginReadOnly() const { return m_indexData; }
    const Index *endReadOnly() const { return m_indexData + m_numberOfIndices; }
    Index       *begin() { return m_indexData; }
    Index       *end() { return m_indexData + m_numberOfIndices; }

private:
    StaticIndexBuffer();
    StaticIndexBuffer(const StaticIndexBuffer &);
    StaticIndexBuffer &operator=(const StaticIndexBuffer &);

    int                             m_numberOfIndices;       // +8
    StaticIndexBufferGraphicsData  *m_graphicsData;          // +0xc
    mutable Index                  *m_indexData;             // +0x10
    mutable bool                    m_readOnly;              // +0x14

public:
    // the fields the graphics plugin reads by offset (EngineObjectLayout.h), on every architecture
    static void pluginLayoutChecks()
    {
        SWG_PORTABLE_LAYOUT(offsetof(StaticIndexBuffer, m_numberOfIndices) == EngineObjectLayout::StaticIndexBuffer::numberOfIndices &&
                            offsetof(StaticIndexBuffer, m_graphicsData) == EngineObjectLayout::StaticIndexBuffer::graphicsData &&
                            offsetof(StaticIndexBuffer, m_indexData) == EngineObjectLayout::StaticIndexBuffer::indexData &&
                            offsetof(StaticIndexBuffer, m_readOnly) == EngineObjectLayout::StaticIndexBuffer::readOnly, "StaticIndexBuffer: the fields the plugin reads and writes");
    }
};
SWG_PORTABLE_LAYOUT(sizeof(StaticIndexBuffer) == EngineObjectLayout::StaticIndexBuffer::size, "the plugin allocates the quad index buffer's StaticIndexBuffer itself");

class DynamicIndexBufferGraphicsData
{
public:
    virtual ~DynamicIndexBufferGraphicsData();
    virtual Index *lock(int numberOfIndices) = 0;
    virtual void   unlock() = 0;
};

class DynamicIndexBuffer : public HardwareIndexBuffer
{
public:
    DynamicIndexBuffer();
    virtual ~DynamicIndexBuffer();

    void   lock(int numberOfIndices);
    void   unlock() const;
    Index *begin() { return m_indexData; }
    Index *end() { return m_indexData + m_numberOfIndices; }
    void   copyIndices(int destinationIndex, const Index *sourceIndexBuffer, int sourceIndex, int numberOfIndices);

private:
    DynamicIndexBuffer(const DynamicIndexBuffer &);
    DynamicIndexBuffer &operator=(const DynamicIndexBuffer &);

    DynamicIndexBufferGraphicsData *m_graphicsData;          // +8
    mutable int                     m_numberOfIndices;       // +0xc
    mutable Index                  *m_indexData;             // +0x10

public:
    // the fields the graphics plugin reads by offset (EngineObjectLayout.h), on every architecture
    static void pluginLayoutChecks()
    {
        SWG_PORTABLE_LAYOUT(offsetof(DynamicIndexBuffer, m_graphicsData) == EngineObjectLayout::DynamicIndexBuffer::graphicsData, "DynamicIndexBuffer: the graphics data the plugin reads");
    }
};

class SystemIndexBuffer
{
public:
    explicit SystemIndexBuffer(int numberOfIndices);
    ~SystemIndexBuffer();

    int          getNumberOfIndices() const { return m_numberOfIndices; }
    const Index *beginReadOnly() const { return m_data; }
    const Index *endReadOnly() const { return m_data + m_numberOfIndices; }
    Index       *begin() { return m_data; }
    Index       *end() { return m_data + m_numberOfIndices; }
    Index       &operator[](int index) { return m_data[index]; }
    Index        operator[](int index) const { return m_data[index]; }
    void         copyIndices(int destinationIndex, const Index *sourceIndexBuffer, int sourceIndex, int numberOfIndices);

private:
    SystemIndexBuffer();
    SystemIndexBuffer(const SystemIndexBuffer &);
    SystemIndexBuffer &operator=(const SystemIndexBuffer &);

    int    m_numberOfIndices;
    Index *m_data;
};

SWG_ORIGINAL_LAYOUT(sizeof(HardwareIndexBuffer) == 8, "HardwareIndexBuffer is 8 bytes");
SWG_ORIGINAL_LAYOUT(sizeof(StaticIndexBuffer) == 0x18, "StaticIndexBuffer is 0x18 bytes");
SWG_ORIGINAL_LAYOUT(sizeof(DynamicIndexBuffer) == 0x14, "DynamicIndexBuffer is 0x14 bytes");

#endif
