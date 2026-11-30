// TextureAndProgram.h -- DDS texture header (.dds) and shader program files (.vsh text, .psh FORM PSHP).
#ifndef SWG_APPEARANCE_TEXTUREANDPROGRAM_H
#define SWG_APPEARANCE_TEXTUREANDPROGRAM_H

#include "AppearanceCommon.h"

namespace swg_empirical {

struct DdsInfo
{
    enum Format { F_unknown, F_DXT1, F_DXT2, F_DXT3, F_DXT4, F_DXT5, F_A8R8G8B8, F_X8R8G8B8, F_R8G8B8, F_L8, F_other_rgb };
    Format   format = F_unknown;
    uint32_t headerFlags = 0, pixelFormatFlags = 0, caps = 0, caps2 = 0;
    uint32_t width = 0, height = 0, depth = 1, mipLevels = 1, bitsPerPixel = 0;
    uint32_t rgbMask[4] = {0, 0, 0, 0};          // R, G, B, A masks (uncompressed formats)
    bool     isCubeMap = false, isVolume = false;
    size_t   dataOffset = 128;
    size_t   dataSize = 0;                       // bytes after the header
    size_t   expectedDataSize = 0;               // computed from the header (all faces/mips/slices)
    bool     sizeMatches() const { return dataSize == expectedDataSize; }
    const char *formatName() const;
    static DdsInfo parse(const uint8_t *data, size_t size);     // throws AppearanceError
};

struct PixelShaderProgram    // FORM PSHP > FORM 0000 > PSRC (source), PEXE (compiled tokens)
{
    std::string source;
    std::vector<uint32_t> executable;            // D3D pixel shader token stream
    bool sourceIsHlsl() const { return source.compare(0, 6, "//hlsl") == 0; }
    static PixelShaderProgram load(Iff &iff);
    static PixelShaderProgram loadFile(const std::vector<uint8_t> &bytes);
};

struct VertexShaderProgram   // plain text file
{
    std::string text;
    std::string firstLine() const;               // e.g. "//hlsl vs_1_1", "//asm"
    static VertexShaderProgram loadFile(const std::vector<uint8_t> &bytes);
};

} // namespace swg_empirical

#endif
