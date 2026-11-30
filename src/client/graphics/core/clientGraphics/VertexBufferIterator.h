// VertexBufferIterator.h -- cursors over locked vertex data.
//   VertexBufferBaseIterator       vtable (only the destructor), VertexBuffer*, descriptor*, data pointer  (16 bytes)
//   VertexBufferReadIterator       read-only view
//   VertexBufferWriteIterator      write-only view (what lock()/preLoad() hand out)
//   VertexBufferReadWriteIterator  both
// Component addressing is `data + descriptor->offsetXxx`; a component the format lacks has offset -1 (the exe does not check).
#ifndef SWG_CLIENT_GRAPHICS_CORE_VERTEXBUFFERITERATOR_H
#define SWG_CLIENT_GRAPHICS_CORE_VERTEXBUFFERITERATOR_H

#include "clientGraphics/VertexBuffer.h"
#include "Colors.h"
#include "Vector.h"

#include <cstdint>
#include <cstring>
#include "../../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

#if defined(_MSC_VER)
#define SWG_EMPTY_BASES __declspec(empty_bases)
#else
#define SWG_EMPTY_BASES
#endif

class VertexBufferReadIterator;
class VertexBufferWriteIterator;
class VertexBufferReadWriteIterator;

class VertexBufferBaseIterator
{
public:
    virtual ~VertexBufferBaseIterator() {}

    bool operator==(const VertexBufferBaseIterator &rhs) const { return m_data == rhs.m_data; }
    bool operator!=(const VertexBufferBaseIterator &rhs) const { return m_data != rhs.m_data; }
    const VertexBufferDescriptor *getDescriptor() const { return m_descriptor; }

    // raw access for the accessor mixins
    const VertexBuffer *rawVertexBuffer() const { return m_vertexBuffer; }
    uint8_t *rawData() const { return m_data; }

protected:
    VertexBufferBaseIterator() : m_vertexBuffer(nullptr), m_descriptor(nullptr), m_data(nullptr) {}
    VertexBufferBaseIterator(const VertexBuffer &vertexBuffer, uint8_t *data)
    : m_vertexBuffer(&vertexBuffer), m_descriptor(vertexBuffer.getDescriptorPointer()), m_data(data) {}
    VertexBufferBaseIterator(const VertexBufferBaseIterator &rhs) : m_vertexBuffer(rhs.m_vertexBuffer), m_descriptor(rhs.m_descriptor), m_data(rhs.m_data) {}

    void assign(const VertexBufferBaseIterator &rhs)
    {
        if (this != &rhs)
        {
            m_vertexBuffer = rhs.m_vertexBuffer;
            m_descriptor = rhs.m_descriptor;
            m_data = rhs.m_data;
        }
    }
    void increment() { m_data += m_descriptor->vertexSize; }
    void decrement() { m_data -= m_descriptor->vertexSize; }
    void advance(int offset) { m_data += m_descriptor->vertexSize * offset; }

    const VertexBuffer           *m_vertexBuffer;   // +4
    const VertexBufferDescriptor *m_descriptor;     // +8
    uint8_t                      *m_data;           // +0xc
};

SWG_ORIGINAL_LAYOUT(sizeof(VertexBufferBaseIterator) == 16, "vertex buffer iterators are 16 bytes (vtable, buffer, descriptor, data)");

// ---------------------------------------------------------------------------------------------------------------------------------
// accessor mixins (shared by the Read and ReadWrite iterator)
template <class D>
class VertexBufferReadAccess
{
public:
    const Vector &getPosition() const { return *reinterpret_cast<const Vector *>(data() + desc().offsetPosition); }
    float getOoz() const { return *reinterpret_cast<const float *>(data() + desc().offsetOoz); }
    const Vector &getNormal() const { return *reinterpret_cast<const Vector *>(data() + desc().offsetNormal); }
    float getPointSize() const { return *reinterpret_cast<const float *>(data() + desc().offsetPointSize); }
    const PackedArgb &getColor0() const { return *reinterpret_cast<const PackedArgb *>(data() + desc().offsetColor0); }
    const PackedArgb &getColor1() const { return *reinterpret_cast<const PackedArgb *>(data() + desc().offsetColor1); }
    int getNumberOfTextureCoordinateSets() const { return self().rawVertexBuffer()->getNumberOfTextureCoordinateSets(); }
    int getTextureCoordinateSetDimension(int set) const { return self().rawVertexBuffer()->getTextureCoordinateSetDimension(set); }
    float getTextureCoordinate(int setIndex, int coordinateIndex) const { return tcs(setIndex)[coordinateIndex]; }
    void getTextureCoordinates(int setIndex, float &tc0) const { const float *t = tcs(setIndex); tc0 = t[0]; }
    void getTextureCoordinates(int setIndex, float &tc0, float &tc1) const { const float *t = tcs(setIndex); tc0 = t[0]; tc1 = t[1]; }
    void getTextureCoordinates(int setIndex, float &tc0, float &tc1, float &tc2) const { const float *t = tcs(setIndex); tc0 = t[0]; tc1 = t[1]; tc2 = t[2]; }
    void getTextureCoordinates(int setIndex, float &tc0, float &tc1, float &tc2, float &tc3) const
    {
        const float *t = tcs(setIndex);
        tc0 = t[0]; tc1 = t[1]; tc2 = t[2]; tc3 = t[3];
    }
    const void *getDataPointer() const { return data(); }

private:
    const D &self() const { return static_cast<const D &>(*this); }
    const uint8_t *data() const { return self().rawData(); }
    const VertexBufferDescriptor &desc() const { return *self().getDescriptor(); }
    const float *tcs(int setIndex) const { return reinterpret_cast<const float *>(data() + desc().offsetTextureCoordinateSet[setIndex]); }
};

template <class D>
class VertexBufferWriteAccess
{
public:
    void setPosition(const Vector &position) { *reinterpret_cast<Vector *>(data() + desc().offsetPosition) = position; }
    void setPosition(float x, float y, float z) { float *p = reinterpret_cast<float *>(data() + desc().offsetPosition); p[0] = x; p[1] = y; p[2] = z; }
    void setPositionX(float x) { reinterpret_cast<float *>(data() + desc().offsetPosition)[0] = x; }
    void setPositionY(float y) { reinterpret_cast<float *>(data() + desc().offsetPosition)[1] = y; }
    void setPositionZ(float z) { reinterpret_cast<float *>(data() + desc().offsetPosition)[2] = z; }
    void setOoz(float ooz) { *reinterpret_cast<float *>(data() + desc().offsetOoz) = ooz; }
    void setNormal(const Vector &normal) { *reinterpret_cast<Vector *>(data() + desc().offsetNormal) = normal; }
    void setNormal(float x, float y, float z) { float *n = reinterpret_cast<float *>(data() + desc().offsetNormal); n[0] = x; n[1] = y; n[2] = z; }
    void setNormalX(float x) { reinterpret_cast<float *>(data() + desc().offsetNormal)[0] = x; }
    void setNormalY(float y) { reinterpret_cast<float *>(data() + desc().offsetNormal)[1] = y; }
    void setNormalZ(float z) { reinterpret_cast<float *>(data() + desc().offsetNormal)[2] = z; }
    void setPointSize(float size) { *reinterpret_cast<float *>(data() + desc().offsetPointSize) = size; }
    void setColor0(uint32_t color0) { *reinterpret_cast<uint32_t *>(data() + desc().offsetColor0) = color0; }
    void setColor1(uint32_t color1) { *reinterpret_cast<uint32_t *>(data() + desc().offsetColor1) = color1; }
    void setColor0(const PackedArgb &color0) { *reinterpret_cast<PackedArgb *>(data() + desc().offsetColor0) = color0; }
    void setColor1(const PackedArgb &color1) { *reinterpret_cast<PackedArgb *>(data() + desc().offsetColor1) = color1; }
    void setTextureCoordinate(int setIndex, int coordinateIndex, float value) { tcs(setIndex)[coordinateIndex] = value; }
    void setTextureCoordinates(int setIndex, float tc0) { float *t = tcs(setIndex); t[0] = tc0; }
    void setTextureCoordinates(int setIndex, float tc0, float tc1) { float *t = tcs(setIndex); t[0] = tc0; t[1] = tc1; }
    void setTextureCoordinates(int setIndex, float tc0, float tc1, float tc2) { float *t = tcs(setIndex); t[0] = tc0; t[1] = tc1; t[2] = tc2; }
    void setTextureCoordinates(int setIndex, const Vector &tcs012) { float *t = tcs(setIndex); t[0] = tcs012.x; t[1] = tcs012.y; t[2] = tcs012.z; }
    void setTextureCoordinates(int setIndex, float tc0, float tc1, float tc2, float tc3)
    {
        float *t = tcs(setIndex);
        t[0] = tc0; t[1] = tc1; t[2] = tc2; t[3] = tc3;
    }
    void *getDataPointer() { return data(); }

private:
    D &self() { return static_cast<D &>(*this); }
    uint8_t *data() { return self().rawData(); }
    const VertexBufferDescriptor &desc() { return *self().getDescriptor(); }
    float *tcs(int setIndex) { return reinterpret_cast<float *>(data() + desc().offsetTextureCoordinateSet[setIndex]); }
};

// ---------------------------------------------------------------------------------------------------------------------------------
class SWG_EMPTY_BASES VertexBufferReadIterator : public VertexBufferBaseIterator, public VertexBufferReadAccess<VertexBufferReadIterator>
{
    friend class StaticVertexBuffer;
    friend class SystemVertexBuffer;
    friend class VertexBufferWriteIterator;
public:
    VertexBufferReadIterator(const VertexBufferReadIterator &rhs) : VertexBufferBaseIterator(rhs) {}
    VertexBufferReadIterator(const VertexBufferReadWriteIterator &rhs);
    virtual ~VertexBufferReadIterator() {}

    VertexBufferReadIterator &operator=(const VertexBufferReadIterator &rhs) { assign(rhs); return *this; }
    VertexBufferReadIterator &operator=(const VertexBufferReadWriteIterator &rhs);
    VertexBufferReadIterator &operator++() { increment(); return *this; }
    VertexBufferReadIterator &operator--() { decrement(); return *this; }
    VertexBufferReadIterator &operator+=(int offset) { advance(offset); return *this; }
    VertexBufferReadIterator &operator-=(int offset) { advance(-offset); return *this; }
    VertexBufferReadIterator operator+(int offset) const { return VertexBufferReadIterator(*m_vertexBuffer, m_data + offset * m_descriptor->vertexSize); }
    VertexBufferReadIterator operator-(int offset) const { return VertexBufferReadIterator(*m_vertexBuffer, m_data - offset * m_descriptor->vertexSize); }

    VertexBufferReadIterator(const VertexBuffer &vertexBuffer, uint8_t *data) : VertexBufferBaseIterator(vertexBuffer, data) {}
};

class SWG_EMPTY_BASES VertexBufferWriteIterator : public VertexBufferBaseIterator, public VertexBufferWriteAccess<VertexBufferWriteIterator>
{
    friend class DynamicVertexBuffer;
    friend class StaticVertexBuffer;
    friend class SystemVertexBuffer;
public:
    VertexBufferWriteIterator() {}
    VertexBufferWriteIterator(const VertexBufferWriteIterator &rhs) : VertexBufferBaseIterator(rhs) {}
    VertexBufferWriteIterator(const VertexBufferReadWriteIterator &rhs);
    virtual ~VertexBufferWriteIterator() {}

    VertexBufferWriteIterator &operator=(const VertexBufferWriteIterator &rhs) { assign(rhs); return *this; }
    VertexBufferWriteIterator &operator=(const VertexBufferReadWriteIterator &rhs);
    VertexBufferWriteIterator &operator++() { increment(); return *this; }
    VertexBufferWriteIterator &operator--() { decrement(); return *this; }
    VertexBufferWriteIterator &operator+=(int offset) { advance(offset); return *this; }
    VertexBufferWriteIterator &operator-=(int offset) { advance(-offset); return *this; }
    VertexBufferWriteIterator operator+(int offset) const { return VertexBufferWriteIterator(*m_vertexBuffer, m_data + offset * m_descriptor->vertexSize); }
    VertexBufferWriteIterator operator-(int offset) const { return VertexBufferWriteIterator(*m_vertexBuffer, m_data - offset * m_descriptor->vertexSize); }

    void copy(const VertexBufferReadIterator &source, int count = 1)
    {
        std::memcpy(m_data, source.m_data, static_cast<size_t>(m_descriptor->vertexSize) * static_cast<size_t>(count));
    }

    VertexBufferWriteIterator(const VertexBuffer &vertexBuffer, uint8_t *data) : VertexBufferBaseIterator(vertexBuffer, data) {}
};

class SWG_EMPTY_BASES VertexBufferReadWriteIterator : public VertexBufferBaseIterator,
                                                      public VertexBufferReadAccess<VertexBufferReadWriteIterator>,
                                                      public VertexBufferWriteAccess<VertexBufferReadWriteIterator>
{
    friend class StaticVertexBuffer;
    friend class SystemVertexBuffer;
public:
    VertexBufferReadWriteIterator(const VertexBufferReadWriteIterator &rhs) : VertexBufferBaseIterator(rhs) {}
    virtual ~VertexBufferReadWriteIterator() {}

    VertexBufferReadWriteIterator &operator=(const VertexBufferReadWriteIterator &rhs) { assign(rhs); return *this; }
    VertexBufferReadWriteIterator &operator++() { increment(); return *this; }
    VertexBufferReadWriteIterator &operator--() { decrement(); return *this; }
    VertexBufferReadWriteIterator &operator+=(int offset) { advance(offset); return *this; }
    VertexBufferReadWriteIterator &operator-=(int offset) { advance(-offset); return *this; }
    VertexBufferReadWriteIterator operator+(int offset) const { return VertexBufferReadWriteIterator(*m_vertexBuffer, m_data + offset * m_descriptor->vertexSize); }
    VertexBufferReadWriteIterator operator-(int offset) const { return VertexBufferReadWriteIterator(*m_vertexBuffer, m_data - offset * m_descriptor->vertexSize); }
    void copy(const VertexBufferReadIterator &source, int count = 1)
    {
        std::memcpy(m_data, source.rawData(), static_cast<size_t>(m_descriptor->vertexSize) * static_cast<size_t>(count));
    }

    VertexBufferReadWriteIterator(const VertexBuffer &vertexBuffer, uint8_t *data) : VertexBufferBaseIterator(vertexBuffer, data) {}

    // both mixins define getDataPointer: disambiguate
    const void *getDataPointer() const { return m_data; }
    void *getDataPointer() { return m_data; }
};

inline VertexBufferReadIterator::VertexBufferReadIterator(const VertexBufferReadWriteIterator &rhs) : VertexBufferBaseIterator(rhs) {}
inline VertexBufferReadIterator &VertexBufferReadIterator::operator=(const VertexBufferReadWriteIterator &rhs) { assign(rhs); return *this; }
inline VertexBufferWriteIterator::VertexBufferWriteIterator(const VertexBufferReadWriteIterator &rhs) : VertexBufferBaseIterator(rhs) {}
inline VertexBufferWriteIterator &VertexBufferWriteIterator::operator=(const VertexBufferReadWriteIterator &rhs) { assign(rhs); return *this; }

#endif
