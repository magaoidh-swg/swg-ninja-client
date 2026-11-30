// HardwareVertexBuffer.h -- a VertexBuffer whose storage belongs to the graphics plugin. +0xc holds the Type (0 static, 1 dynamic).
// vtable: [0] dtor, [1] preLoad (pure), [2] postLoad (pure), [3] getSortKey() -> -1 (derived classes return the plugin's sort key).
#ifndef SWG_CLIENT_GRAPHICS_CORE_HARDWAREVERTEXBUFFER_H
#define SWG_CLIENT_GRAPHICS_CORE_HARDWAREVERTEXBUFFER_H

#include "clientGraphics/VertexBuffer.h"
#include "../../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT
#include "../../ClientGraphics/EngineObjectLayout.h"         // the fields the graphics plugin reads, per architecture

class HardwareVertexBuffer : public VertexBuffer
{
public:
    enum Type
    {
        T_static,
        T_dynamic
    };

    virtual ~HardwareVertexBuffer();
    Type getType() const { return m_type; }
    virtual int getSortKey() const;

protected:
    HardwareVertexBuffer(Type type, const VertexBufferFormat &format);
    explicit HardwareVertexBuffer(Type type);

private:
    HardwareVertexBuffer(const HardwareVertexBuffer &);
    HardwareVertexBuffer &operator=(const HardwareVertexBuffer &);

    const Type m_type;                              // +0xc

public:
    // the fields the graphics plugin reads by offset (EngineObjectLayout.h), on every architecture
    static void pluginLayoutChecks()
    {
        SWG_PORTABLE_LAYOUT(offsetof(HardwareVertexBuffer, m_type) == EngineObjectLayout::HardwareVertexBuffer::type, "HardwareVertexBuffer: the type the plugin reads");
    }
};

SWG_ORIGINAL_LAYOUT(sizeof(HardwareVertexBuffer) == 0x10, "HardwareVertexBuffer is 16 bytes");

#endif
