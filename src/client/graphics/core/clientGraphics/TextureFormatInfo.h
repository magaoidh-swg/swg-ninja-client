// table bytes read from the exe image, getInfo, setSupported
// TextureFormatInfo.h -- per-format facts (byte size, channel bit counts/masks, DXT block size). Layout verified against the exe:
// 14 x 0x38 bytes; +0 supported, +1 compressed, +4 pixelByteCount, +8..+0x14 a/r/g/b bit counts, +0x18..+0x24 a/r/g/b masks,
// +0x28 blockWidth, +0x2c blockHeight, +0x30 blockSize, +0x34 name.
#ifndef SWG_CLIENT_GRAPHICS_CORE_TEXTUREFORMATINFO_H
#define SWG_CLIENT_GRAPHICS_CORE_TEXTUREFORMATINFO_H

#include "clientGraphics/TextureFormat.h"
#include <cstddef>
#include <cstdint>
#include "../../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

struct TextureFormatInfo
{
    bool        supported;        // +0x00 set by the graphics plugin (setSupported)
    bool        compressed;       // +0x01
    int         pixelByteCount;   // +0x04
    int         aBitCount;        // +0x08
    int         rBitCount;        // +0x0c
    int         gBitCount;        // +0x10
    int         bBitCount;        // +0x14
    uint32_t    aMask;            // +0x18
    uint32_t    rMask;            // +0x1c
    uint32_t    gMask;            // +0x20
    uint32_t    bMask;            // +0x24
    int         blockWidth;       // +0x28
    int         blockHeight;      // +0x2c
    int         blockSize;        // +0x30
    const char *name;             // +0x34

    static const TextureFormatInfo &getInfo(TextureFormat format);
    static void                     setSupported(TextureFormat format, bool supported);
};

SWG_ORIGINAL_LAYOUT(sizeof(TextureFormatInfo) == 0x38, "TextureFormatInfo is 0x38 bytes in the exe");
SWG_ORIGINAL_LAYOUT(offsetof(TextureFormatInfo, blockWidth) == 0x28 && offsetof(TextureFormatInfo, name) == 0x34, "TextureFormatInfo layout");

#endif
