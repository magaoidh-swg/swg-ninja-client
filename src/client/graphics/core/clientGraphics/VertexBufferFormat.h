// bit layout verified from the VTXA loaders, the vertex descriptor builder
// and the inline accessors seen in callers
// VertexBufferFormat.h -- one uint32 of flags describing which components a vertex has.
//   bit0 position, bit1 transformed (adds 'ooz'), bit2 normal, bit3 color0, bit4 color1, bit5 pointSize,
//   bits 8..11 texture-coordinate set count (0..8), bits 12+2*i..13+2*i dimension-1 of set i (i = 0..7).
// In the exe every member is inline (no standalone functions); the 2005 binary has no VertexBufferFormat::formatFormat (the string
// "position|" is absent from the image).
#ifndef SWG_CLIENT_GRAPHICS_CORE_VERTEXBUFFERFORMAT_H
#define SWG_CLIENT_GRAPHICS_CORE_VERTEXBUFFERFORMAT_H

#include <cstdint>
#include "../../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class VertexBufferFormat
{
public:
    enum { MAX_TEXTURE_COORDINATE_SETS = 8 };

    enum Flags : uint32_t
    {
        F_none        = 0x00000000u,
        F_position    = 0x00000001u,
        F_transformed = 0x00000002u,
        F_normal      = 0x00000004u,
        F_color0      = 0x00000008u,
        F_color1      = 0x00000010u,
        F_pointSize   = 0x00000020u,

        F_textureCoordinateCount0 = 0x00000000u,
        F_textureCoordinateCount1 = 0x00000100u,
        F_textureCoordinateCount2 = 0x00000200u,
        F_textureCoordinateCount3 = 0x00000300u,
        F_textureCoordinateCount4 = 0x00000400u,
        F_textureCoordinateCount5 = 0x00000500u,
        F_textureCoordinateCount6 = 0x00000600u,
        F_textureCoordinateCount7 = 0x00000700u,
        F_textureCoordinateCount8 = 0x00000800u,

        F_textureCoordinateSet0_1d = 0x00000000u, F_textureCoordinateSet0_2d = 0x00001000u,
        F_textureCoordinateSet0_3d = 0x00002000u, F_textureCoordinateSet0_4d = 0x00003000u,
        F_textureCoordinateSet1_1d = 0x00000000u, F_textureCoordinateSet1_2d = 0x00004000u,
        F_textureCoordinateSet1_3d = 0x00008000u, F_textureCoordinateSet1_4d = 0x0000c000u,
        F_textureCoordinateSet2_1d = 0x00000000u, F_textureCoordinateSet2_2d = 0x00010000u,
        F_textureCoordinateSet2_3d = 0x00020000u, F_textureCoordinateSet2_4d = 0x00030000u,
        F_textureCoordinateSet3_1d = 0x00000000u, F_textureCoordinateSet3_2d = 0x00040000u,
        F_textureCoordinateSet3_3d = 0x00080000u, F_textureCoordinateSet3_4d = 0x000c0000u,
        F_textureCoordinateSet4_1d = 0x00000000u, F_textureCoordinateSet4_2d = 0x00100000u,
        F_textureCoordinateSet4_3d = 0x00200000u, F_textureCoordinateSet4_4d = 0x00300000u,
        F_textureCoordinateSet5_1d = 0x00000000u, F_textureCoordinateSet5_2d = 0x00400000u,
        F_textureCoordinateSet5_3d = 0x00800000u, F_textureCoordinateSet5_4d = 0x00c00000u,
        F_textureCoordinateSet6_1d = 0x00000000u, F_textureCoordinateSet6_2d = 0x01000000u,
        F_textureCoordinateSet6_3d = 0x02000000u, F_textureCoordinateSet6_4d = 0x03000000u,
        F_textureCoordinateSet7_1d = 0x00000000u, F_textureCoordinateSet7_2d = 0x04000000u,
        F_textureCoordinateSet7_3d = 0x08000000u, F_textureCoordinateSet7_4d = 0x0c000000u
    };

    VertexBufferFormat() : m_flags(0) {}

    uint32_t getFlags() const { return m_flags; }
    void     setFlags(uint32_t flags) { m_flags = flags; }

    bool hasPosition() const { return (m_flags & F_position) != 0; }
    bool isTransformed() const { return (m_flags & F_transformed) != 0; }
    bool hasNormal() const { return (m_flags & F_normal) != 0; }
    bool hasPointSize() const { return (m_flags & F_pointSize) != 0; }
    bool hasColor0() const { return (m_flags & F_color0) != 0; }
    bool hasColor1() const { return (m_flags & F_color1) != 0; }
    int  getNumberOfTextureCoordinateSets() const { return static_cast<int>((m_flags >> TextureCoordinateSetCountShift) & TextureCoordinateSetCountMask); }
    int  getTextureCoordinateSetDimension(int textureCoordinateSet) const
    {
        const int shift = TextureCoordinateSetDimensionBaseShift + textureCoordinateSet * TextureCoordinateSetDimensionPerSetShift;
        return static_cast<int>((m_flags >> shift) & TextureCoordinateSetDimensionMask) + TextureCoordinateSetDimensionAdjustment;
    }

    void setPosition(bool enabled = true) { setBit(F_position, enabled); }
    void setTransformed(bool enabled = true) { setBit(F_transformed, enabled); }
    void setNormal(bool enabled = true) { setBit(F_normal, enabled); }
    void setPointSize(bool enabled = true) { setBit(F_pointSize, enabled); }
    void setColor0(bool enabled = true) { setBit(F_color0, enabled); }
    void setColor1(bool enabled = true) { setBit(F_color1, enabled); }
    void setNumberOfTextureCoordinateSets(int n)
    {
        m_flags = (m_flags & ~(TextureCoordinateSetCountMask << TextureCoordinateSetCountShift)) | (static_cast<uint32_t>(n) << TextureCoordinateSetCountShift);
    }
    void setTextureCoordinateSetDimension(int textureCoordinateSet, int dimension)
    {
        const unsigned shift = static_cast<unsigned>(TextureCoordinateSetDimensionBaseShift + textureCoordinateSet * TextureCoordinateSetDimensionPerSetShift);
        m_flags = (m_flags & ~(TextureCoordinateSetDimensionMask << shift)) | (static_cast<uint32_t>(dimension - TextureCoordinateSetDimensionAdjustment) << shift);
    }

    bool operator==(const VertexBufferFormat &rhs) const { return m_flags == rhs.m_flags; }
    bool operator!=(const VertexBufferFormat &rhs) const { return m_flags != rhs.m_flags; }

private:
    enum
    {
        TextureCoordinateSetCountShift = 8,
        TextureCoordinateSetCountMask = 0xf,
        TextureCoordinateSetDimensionBaseShift = 12,
        TextureCoordinateSetDimensionPerSetShift = 2,
        TextureCoordinateSetDimensionAdjustment = 1,
        TextureCoordinateSetDimensionMask = 3
    };
    void setBit(uint32_t bit, bool enabled) { if (enabled) m_flags |= bit; else m_flags &= ~bit; }
    uint32_t m_flags;
};

SWG_ORIGINAL_LAYOUT(sizeof(VertexBufferFormat) == 4, "VertexBufferFormat is one uint32 (VertexBuffer+4)");

#endif
