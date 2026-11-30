// TextureAndProgram.cpp -- see TextureAndProgram.h.
#include "TextureAndProgram.h"
#include <algorithm>
#include <cstring>

namespace swg_empirical {

using namespace ApprIff;

namespace
{
    uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
}

const char *DdsInfo::formatName() const
{
    switch (format)
    {
    case F_DXT1: return "DXT1"; case F_DXT2: return "DXT2"; case F_DXT3: return "DXT3"; case F_DXT4: return "DXT4"; case F_DXT5: return "DXT5";
    case F_A8R8G8B8: return "A8R8G8B8"; case F_X8R8G8B8: return "X8R8G8B8"; case F_R8G8B8: return "R8G8B8"; case F_L8: return "L8";
    case F_other_rgb: return "RGB?"; default: return "?";
    }
}

DdsInfo DdsInfo::parse(const uint8_t *d, size_t size)
{
    if (size < 128 || std::memcmp(d, "DDS ", 4) != 0) throw AppearanceError("not a DDS file");
    DdsInfo i;
    if (rd32(d + 4) != 124) throw AppearanceError("DDS header size != 124");
    i.headerFlags = rd32(d + 8);
    i.height = rd32(d + 12);
    i.width = rd32(d + 16);
    uint32_t depth = rd32(d + 24), mips = rd32(d + 28);
    if (rd32(d + 76) != 32) throw AppearanceError("DDS pixel format size != 32");
    i.pixelFormatFlags = rd32(d + 80);
    uint32_t fourcc = rd32(d + 84);
    i.bitsPerPixel = rd32(d + 88);
    i.rgbMask[0] = rd32(d + 92); i.rgbMask[1] = rd32(d + 96); i.rgbMask[2] = rd32(d + 100); i.rgbMask[3] = rd32(d + 104);
    i.caps = rd32(d + 108); i.caps2 = rd32(d + 112);
    i.isCubeMap = (i.caps2 & 0x200) != 0;
    i.isVolume = (i.caps2 & 0x200000) != 0;
    i.mipLevels = (i.headerFlags & 0x20000) ? std::max<uint32_t>(mips, 1) : 1;   // DDSD_MIPMAPCOUNT
    i.depth = i.isVolume ? std::max<uint32_t>(depth, 1) : 1;
    if (!i.width || !i.height) throw AppearanceError("DDS with zero size");
    size_t blockBytes = 0;
    if (i.pixelFormatFlags & 0x4)   // DDPF_FOURCC
    {
        if (fourcc == 0x31545844u) { i.format = F_DXT1; blockBytes = 8; }
        else if (fourcc == 0x32545844u) { i.format = F_DXT2; blockBytes = 16; }
        else if (fourcc == 0x33545844u) { i.format = F_DXT3; blockBytes = 16; }
        else if (fourcc == 0x34545844u) { i.format = F_DXT4; blockBytes = 16; }
        else if (fourcc == 0x35545844u) { i.format = F_DXT5; blockBytes = 16; }
        else throw AppearanceError("unsupported DDS FOURCC");
    }
    else if (i.pixelFormatFlags & 0x20000)   // DDPF_LUMINANCE
    {
        if (i.bitsPerPixel != 8) throw AppearanceError("luminance DDS that is not 8 bit");
        i.format = F_L8;
    }
    else if (i.pixelFormatFlags & 0x40)      // DDPF_RGB
    {
        if (i.bitsPerPixel == 32) i.format = (i.pixelFormatFlags & 0x1) ? F_A8R8G8B8 : F_X8R8G8B8;
        else if (i.bitsPerPixel == 24) i.format = F_R8G8B8;
        else i.format = F_other_rgb;
        if (i.bitsPerPixel % 8 || !i.bitsPerPixel) throw AppearanceError("unsupported RGB bit count");
    }
    else throw AppearanceError("unknown DDS pixel format flags");
    const uint32_t faces = i.isCubeMap ? 6 : 1;
    size_t total = 0;
    for (uint32_t f = 0; f < faces; ++f)
        for (uint32_t m = 0; m < i.mipLevels; ++m)
        {
            size_t mw = std::max<uint32_t>(i.width >> m, 1), mh = std::max<uint32_t>(i.height >> m, 1);
            size_t md = i.isVolume ? std::max<uint32_t>(i.depth >> m, 1) : 1;
            size_t sz = blockBytes ? std::max<size_t>(1, (mw + 3) / 4) * std::max<size_t>(1, (mh + 3) / 4) * blockBytes : mw * mh * (i.bitsPerPixel / 8);
            total += sz * md;
        }
    i.dataSize = size - 128;
    i.expectedDataSize = total;
    return i;
}

PixelShaderProgram PixelShaderProgram::load(Iff &iff)
{
    PixelShaderProgram p;
    enterForm(iff, TAG(P, S, H, P));
    int ver = enterVersionForm(iff);
    if (ver != 0) throw AppearanceError("PSHP version " + std::to_string(ver));
    enterChunk(iff, TAG(P, S, R, C));
    p.source.resize(iff.getChunkLengthLeft());
    if (!p.source.empty()) iff.read_bytes(&p.source[0], p.source.size());
    exitChunk(iff);
    enterChunk(iff, TAG(P, E, X, E));
    if (iff.getChunkLengthLeft() % 4) throw AppearanceError("PEXE is not a whole number of DWORDs");
    size_t n = iff.getChunkLengthLeft() / 4;
    p.executable.resize(n);
    for (size_t k = 0; k < n; ++k) p.executable[k] = iff.read_uint32();
    exitChunk(iff);
    exitForm(iff);
    exitForm(iff);
    return p;
}

PixelShaderProgram PixelShaderProgram::loadFile(const std::vector<uint8_t> &bytes)
{
    Iff iff(bytes);
    if (!iff.isIff()) throw AppearanceError("not an IFF");
    PixelShaderProgram p = load(iff);
    if (!iff.atEndOfForm()) throw AppearanceError("trailing data after FORM PSHP");
    return p;
}

std::string VertexShaderProgram::firstLine() const
{
    size_t e = text.find('\n');
    std::string l = text.substr(0, e);
    while (!l.empty() && (l.back() == '\r' || l.back() == ' ' || l.back() == '\t')) l.pop_back();
    return l;
}

VertexShaderProgram VertexShaderProgram::loadFile(const std::vector<uint8_t> &bytes)
{
    VertexShaderProgram v;
    v.text.assign(bytes.begin(), bytes.end());
    if (v.text.compare(0, 2, "//") != 0) throw AppearanceError("vertex program does not start with a // header line");
    return v;
}

} // namespace swg_empirical