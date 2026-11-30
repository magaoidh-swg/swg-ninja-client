// VertexBuffer base, VTXA loader, writer
// VertexBuffer.h -- base class of every vertex container. Layout (verified from the constructors): vtable +0, format flags +4, descriptor* +8.
// vtable: [0] destructor, [1] preLoad(int numberOfVertices) -> WriteIterator (pure), [2] postLoad() (pure).
#ifndef SWG_CLIENT_GRAPHICS_CORE_VERTEXBUFFER_H
#define SWG_CLIENT_GRAPHICS_CORE_VERTEXBUFFER_H

#include "clientGraphics/VertexBufferDescriptor.h"
#include "clientGraphics/VertexBufferFormat.h"
#include "Tag.h"

#include <cstdint>
#include <vector>
#include "../../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT
#include "../../ClientGraphics/EngineObjectLayout.h"         // the fields the graphics plugin reads, per architecture

class Iff;
class VertexBufferReadIterator;
class VertexBufferWriteIterator;

class VertexBuffer
{
    friend class VertexBufferBaseIterator;

public:
    virtual ~VertexBuffer();

    const VertexBufferFormat     &getFormat() const { return m_format; }
    const VertexBufferDescriptor &getVertexDescriptor() const { return *m_descriptor; }
    const VertexBufferDescriptor *getDescriptorPointer() const { return m_descriptor; }

    int  getVertexSize() const { return m_descriptor->vertexSize; }
    bool hasPosition() const { return m_format.hasPosition(); }
    bool isTransformed() const { return m_format.isTransformed(); }
    bool hasNormal() const { return m_format.hasNormal(); }
    bool hasPointSize() const { return m_format.hasPointSize(); }
    bool hasColor0() const { return m_format.hasColor0(); }
    bool hasColor1() const { return m_format.hasColor1(); }
    int  getNumberOfTextureCoordinateSets() const { return m_format.getNumberOfTextureCoordinateSets(); }
    int  getTextureCoordinateSetDimension(int textureCoordinateSet) const { return m_format.getTextureCoordinateSetDimension(textureCoordinateSet); }

    // loads a FORM VTXA (versions 0001/0002/0003)
    void load(Iff &iff);

    // Serialises `numberOfVertices` vertices starting at `v` as FORM VTXA / FORM 0003 into `out`. The exe writes through its
    // read/write Iff; the repository's Iff is read-only, so the finished FORM bytes are appended to `out` instead.
    void write(std::vector<uint8_t> &out, VertexBufferReadIterator v, int numberOfVertices) const;

protected:
    explicit VertexBuffer(const VertexBufferFormat &format) : m_format(format), m_descriptor(nullptr) {}
    VertexBuffer() : m_format(), m_descriptor(nullptr) {}

    virtual VertexBufferWriteIterator preLoad(int numberOfVertices) = 0;
    virtual void postLoad() = 0;

    VertexBufferFormat            m_format;       // +4
    const VertexBufferDescriptor *m_descriptor;   // +8

private:
    VertexBuffer(const VertexBuffer &);
    VertexBuffer &operator=(const VertexBuffer &);

    void load_0001(Iff &iff);
    void load_0002(Iff &iff);
    void load_0003(Iff &iff);

public:
    // the fields the graphics plugin reads by offset (EngineObjectLayout.h), on every architecture
    static void pluginLayoutChecks()
    {
        SWG_PORTABLE_LAYOUT(offsetof(VertexBuffer, m_format) == EngineObjectLayout::VertexBuffer::format, "VertexBuffer: the format the plugin reads");
    }
};

SWG_ORIGINAL_LAYOUT(sizeof(VertexBuffer) == 0xc, "VertexBuffer is 12 bytes: vtable, format, descriptor");

#endif
