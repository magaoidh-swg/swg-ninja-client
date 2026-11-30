// layout and construction rule verified from the descriptor builder (SystemVertexBuffer descriptor cache)
// VertexBufferDescriptor.h -- byte offsets of every component inside one vertex (15 signed bytes, -1 = absent).
// NOTE (2005 behaviour kept): the exe's own descriptor builder never assigns offsetPointSize (it stays -1 even when the
// format has F_pointSize); only the plugin side (Direct3d9) can produce a point-size offset.
#ifndef SWG_CLIENT_GRAPHICS_CORE_VERTEXBUFFERDESCRIPTOR_H
#define SWG_CLIENT_GRAPHICS_CORE_VERTEXBUFFERDESCRIPTOR_H

#include <cstdint>
#include "../../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

struct VertexBufferDescriptor
{
    enum { MAX_TEXTURE_COORDINATE_SETS = 8 };

    int8_t vertexSize;                                                  // +0
    int8_t offsetPosition;                                              // +1
    int8_t offsetOoz;                                                   // +2
    int8_t offsetNormal;                                                // +3
    int8_t offsetPointSize;                                             // +4
    int8_t offsetColor0;                                                // +5
    int8_t offsetColor1;                                                // +6
    int8_t offsetTextureCoordinateSet[MAX_TEXTURE_COORDINATE_SETS];     // +7..+0xe

    VertexBufferDescriptor()
    : vertexSize(0), offsetPosition(-1), offsetOoz(-1), offsetNormal(-1), offsetPointSize(-1), offsetColor0(-1), offsetColor1(-1)
    {
        for (int i = 0; i < MAX_TEXTURE_COORDINATE_SETS; ++i)
            offsetTextureCoordinateSet[i] = -1;
    }
    bool operator==(const VertexBufferDescriptor &rhs) const
    {
        if (vertexSize != rhs.vertexSize || offsetPosition != rhs.offsetPosition || offsetOoz != rhs.offsetOoz || offsetNormal != rhs.offsetNormal ||
            offsetPointSize != rhs.offsetPointSize || offsetColor0 != rhs.offsetColor0 || offsetColor1 != rhs.offsetColor1)
            return false;
        for (int i = 0; i < MAX_TEXTURE_COORDINATE_SETS; ++i)
            if (offsetTextureCoordinateSet[i] != rhs.offsetTextureCoordinateSet[i])
                return false;
        return true;
    }
    bool operator!=(const VertexBufferDescriptor &rhs) const { return !(*this == rhs); }
};

SWG_ORIGINAL_LAYOUT(sizeof(VertexBufferDescriptor) == 15, "VertexBufferDescriptor is 15 bytes (map node copy copies 0xf bytes)");

#endif
