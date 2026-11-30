// HardwareVertexBuffer.h -- a VertexBuffer whose storage belongs to the graphics plugin. +0xc holds the Type (0 static, 1 dynamic).
// vtable: [0] dtor, [1] preLoad (pure), [2] postLoad (pure), [3] getSortKey() -> -1 (derived classes return the plugin's sort key).
#ifndef SWG_CLIENT_GRAPHICS_CORE_HARDWAREVERTEXBUFFER_H
#define SWG_CLIENT_GRAPHICS_CORE_HARDWAREVERTEXBUFFER_H

#include "clientGraphics/VertexBuffer.h"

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
};

#if defined(_M_IX86) || defined(__i386__)
static_assert(sizeof(HardwareVertexBuffer) == 0x10, "HardwareVertexBuffer is 16 bytes");
#endif

#endif
