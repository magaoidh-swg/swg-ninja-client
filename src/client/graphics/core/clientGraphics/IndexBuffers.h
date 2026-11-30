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
};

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

#if defined(_M_IX86) || defined(__i386__)
static_assert(sizeof(HardwareIndexBuffer) == 8, "HardwareIndexBuffer is 8 bytes");
static_assert(sizeof(StaticIndexBuffer) == 0x18, "StaticIndexBuffer is 0x18 bytes");
static_assert(sizeof(DynamicIndexBuffer) == 0x14, "DynamicIndexBuffer is 0x14 bytes");
#endif

#endif
