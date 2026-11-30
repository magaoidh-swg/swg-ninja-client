// Texture.cpp -- see Texture.h.
//
// Deviations from the exe, all in cases where the original is undefined or crashes:
//   * an unknown DDS FourCC (not PNM1/DXT1..DXT5): the original continues with format index 16 (0x10, outside the 14-entry tables) and
//     reads garbage; here it falls back to the default texture like every other unsupported pixel format;
//   * if the DEFAULT texture itself cannot be opened the original recurses until the stack overflows; here Fatal() is raised;
//   * the per-format runtime fallback tables are cleared by install() (the original relies on a zeroed .bss).
#include "clientGraphics/Texture.h"
#include "clientGraphics/ConfigClientGraphics.h"
#include "clientGraphics/Graphics.h"
#include "clientGraphics/GraphicsHost.h"
#include "clientGraphics/TextureFormatInfo.h"
#include "clientGraphics/TextureList.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "MemoryBlockManager.h"

#include <algorithm>
#include <cstring>
#include <vector>
#include "../../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

// ---------------------------------------------------------------------------------------------------------------------------------
// the AbstractFile subset Texture::load needs: read(void*, n) and seek(SeekCurrent, n)
class TextureFileReader
{
public:
    explicit TextureFileReader(std::vector<uint8_t> &data) : m_data(data), m_position(0) {}
    int read(void *destination, int count)
    {
        const size_t available = m_position < m_data.size() ? m_data.size() - m_position : 0;
        const size_t n = std::min(available, static_cast<size_t>(count < 0 ? 0 : count));
        if (n)
            std::memcpy(destination, &m_data[m_position], n);
        m_position += n;
        return static_cast<int>(n);
    }
    bool seekCurrent(int count)
    {
        m_position += static_cast<size_t>(count < 0 ? 0 : count);
        return true;
    }
private:
    std::vector<uint8_t> &m_data;
    size_t m_position;
};

namespace
{
    bool                ms_installed;
    MemoryBlockManager *ms_memoryBlockManager;           // "Texture::ms_memoryBlockManager", 0x30-byte elements
    int                 ms_discardHighestMipMapLevels;
    int                 ms_discardHighestNormalMipMapLevels;

    // 14 lists of 6 TextureFormats (stride 0x18); 14 counts
    TextureFormat       ms_runtimeFormats[TF_Count][6];
    int                 ms_runtimeFormatCount[TF_Count];

    void addRuntimeFormat(TextureFormat format, TextureFormat runtimeFormat)
    {
        ms_runtimeFormats[format][ms_runtimeFormatCount[format]] = runtimeFormat;
        ++ms_runtimeFormatCount[format];
    }

    // DDS fourcc values the exe builds at startup (static initialisers: 'DXT1'..'DXT5', 'PNM1')
    const uint32_t cs_fourccDxt1 = 0x31545844;   // "DXT1" little endian
    const uint32_t cs_fourccDxt2 = 0x32545844;
    const uint32_t cs_fourccDxt3 = 0x33545844;
    const uint32_t cs_fourccDxt4 = 0x34545844;
    const uint32_t cs_fourccDxt5 = 0x35545844;
    const uint32_t cs_fourccPnm1 = 0x314d4e50;   // "PNM1" (normal-map palette format)

    // the DDS header after the 4 magic bytes (0x7c bytes); only the fields Texture::load reads are named
    struct DdsHeader
    {
        uint32_t size;               // +0x00
        uint32_t flags;              // +0x04
        uint32_t height;             // +0x08
        uint32_t width;              // +0x0c
        uint32_t pitchOrLinearSize;  // +0x10
        uint32_t depth;              // +0x14
        uint32_t mipMapCount;        // +0x18
        uint32_t reserved1[11];      // +0x1c
        uint32_t pfSize;             // +0x48
        uint32_t pfFlags;            // +0x4c
        uint32_t pfFourCC;           // +0x50
        uint32_t pfBitCount;         // +0x54
        uint32_t pfRMask;            // +0x58
        uint32_t pfGMask;            // +0x5c
        uint32_t pfBMask;            // +0x60
        uint32_t pfAMask;            // +0x64
        uint32_t caps;               // +0x68
        uint32_t caps2;              // +0x6c
        uint32_t caps3;              // +0x70
        uint32_t caps4;              // +0x74
        uint32_t reserved2;          // +0x78
    };
    SWG_PORTABLE_LAYOUT(sizeof(DdsHeader) == 0x7c, "DDS header is 0x7c bytes");

    const TextureFormat cs_invalidFormat = static_cast<TextureFormat>(16);     // marker used by the exe for "no match"

    // The pixel-format decision (everything after the header read).
    // Returns cs_invalidFormat when the format is not supported; `blockCompressed` mirrors the exe's local flag (set for DXT fourccs).
    TextureFormat decideSourceFormat(const DdsHeader &header, bool &blockCompressed)
    {
        blockCompressed = false;
        const uint32_t pixelFormatFlags = header.pfFlags;
        if (pixelFormatFlags & 4)                               // DDPF_FOURCC
        {
            if (header.pfFourCC == cs_fourccPnm1)
                return TF_P_8;
            blockCompressed = true;
            if (header.pfFourCC == cs_fourccDxt1) return TF_DXT1;
            if (header.pfFourCC == cs_fourccDxt2) return TF_DXT2;
            if (header.pfFourCC == cs_fourccDxt3) return TF_DXT3;
            if (header.pfFourCC == cs_fourccDxt4) return TF_DXT4;
            if (header.pfFourCC == cs_fourccDxt5) return TF_DXT5;
            return cs_invalidFormat;   // exe: falls through with index 16 (undefined); see file header
        }

        // The exe also tests bits 0x80/0x100 of the flags in some branches, but every one of those tests sits behind a
        // `(flags & 0x7ff) == 0x4x` comparison that already excludes those bits: they are dead and omitted.
        const uint32_t masked = pixelFormatFlags & 0x7ff;
        const uint32_t R = header.pfRMask, G = header.pfGMask, B = header.pfBMask, A = header.pfAMask;
        switch (header.pfBitCount)
        {
            case 32:
                if (masked == 0x41 && R == 0xff0000 && G == 0xff00 && B == 0xff && A == 0xff000000u)
                    return TF_ARGB_8888;
                return cs_invalidFormat;
            case 16:
                if (masked == 0x41)
                {
                    if (R == 0x7c00 && G == 0x3e0 && B == 0x1f && A == 0x8000)
                        return TF_ARGB_1555;
                    if (R == 0xf00 && G == 0xf0 && B == 0xf && A == 0xf000)
                        return TF_ARGB_4444;
                }
                if (masked == 0x40 && R == 0xf800 && G == 0x7e0 && B == 0x1f)
                    return TF_RGB_565;
                return cs_invalidFormat;
            case 24:
                if (masked == 0x40 && R == 0xff0000 && G == 0xff00 && B == 0xff)
                    return TF_RGB_888;
                return cs_invalidFormat;
            case 8:
                // The first test (R==0, G==0xc0, B==0x16 -> index 5) is what the original does; it
                // matches no real asset and is kept verbatim.
                if (masked == 0x40 && R == 0 && G == 0xc0 && B == 0x16)
                    return TF_RGB_565;
                // With (flags & 0x7ff) == 1, bit 0x40 is clear, so the exe takes the path that never
                // looks at the R/G/B masks; only the alpha mask (DDPF_ALPHAPIXELS is set) has to be 0xff.
                if (masked == 1 && A == 0xff)
                    return TF_A_8;
                return cs_invalidFormat;
            default:
                return cs_invalidFormat;
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------
TextureGraphicsData::~TextureGraphicsData() {}

// Texture::install
void Texture::install()
{
    ms_installed = true;
    ExitChain::add(&Texture::remove, "Texture::remove()", 0, false);
    ms_memoryBlockManager = new MemoryBlockManager("Texture::ms_memoryBlockManager", true, memoryBlockElementSize<Texture>(0x30), 0, 0, 0);

    ms_discardHighestMipMapLevels = ConfigClientGraphics::getDiscardHighestMipMapLevels();
    if (Graphics::getVideoMemoryInMegabytes() < 40)
        ms_discardHighestMipMapLevels = 1;
    ms_discardHighestNormalMipMapLevels = ConfigClientGraphics::getDiscardHighestNormalMipMapLevels();
    if (Graphics::getVideoMemoryInMegabytes() < 40)
        ms_discardHighestNormalMipMapLevels = 1;

    std::memset(ms_runtimeFormatCount, 0, sizeof(ms_runtimeFormatCount));
    std::memset(ms_runtimeFormats, 0, sizeof(ms_runtimeFormats));
    // preference order of runtime formats per source format
    addRuntimeFormat(TF_ARGB_8888, TF_ARGB_8888); addRuntimeFormat(TF_ARGB_8888, TF_ARGB_4444);
    addRuntimeFormat(TF_ARGB_4444, TF_ARGB_4444); addRuntimeFormat(TF_ARGB_4444, TF_ARGB_8888);
    addRuntimeFormat(TF_ARGB_1555, TF_ARGB_1555); addRuntimeFormat(TF_ARGB_1555, TF_ARGB_4444); addRuntimeFormat(TF_ARGB_1555, TF_ARGB_8888);
    addRuntimeFormat(TF_XRGB_8888, TF_XRGB_8888); addRuntimeFormat(TF_XRGB_8888, TF_RGB_888); addRuntimeFormat(TF_XRGB_8888, TF_ARGB_8888);
    addRuntimeFormat(TF_XRGB_8888, TF_RGB_565); addRuntimeFormat(TF_XRGB_8888, TF_RGB_555);
    addRuntimeFormat(TF_RGB_888, TF_RGB_888); addRuntimeFormat(TF_RGB_888, TF_XRGB_8888); addRuntimeFormat(TF_RGB_888, TF_ARGB_8888);
    addRuntimeFormat(TF_RGB_888, TF_RGB_565); addRuntimeFormat(TF_RGB_888, TF_RGB_555);
    addRuntimeFormat(TF_RGB_565, TF_RGB_565); addRuntimeFormat(TF_RGB_565, TF_RGB_555); addRuntimeFormat(TF_RGB_565, TF_ARGB_1555);
    addRuntimeFormat(TF_RGB_565, TF_RGB_888); addRuntimeFormat(TF_RGB_565, TF_ARGB_8888);
    addRuntimeFormat(TF_RGB_555, TF_RGB_555); addRuntimeFormat(TF_RGB_555, TF_RGB_565); addRuntimeFormat(TF_RGB_555, TF_ARGB_1555);
    addRuntimeFormat(TF_RGB_555, TF_RGB_888); addRuntimeFormat(TF_RGB_555, TF_ARGB_8888);
    addRuntimeFormat(TF_DXT1, TF_DXT1); addRuntimeFormat(TF_DXT1, TF_ARGB_1555); addRuntimeFormat(TF_DXT1, TF_ARGB_8888);
    addRuntimeFormat(TF_DXT2, TF_DXT2); addRuntimeFormat(TF_DXT2, TF_ARGB_8888);
    addRuntimeFormat(TF_DXT3, TF_DXT3); addRuntimeFormat(TF_DXT3, TF_ARGB_8888);
    addRuntimeFormat(TF_DXT4, TF_DXT4); addRuntimeFormat(TF_DXT4, TF_ARGB_8888);
    addRuntimeFormat(TF_DXT5, TF_DXT5); addRuntimeFormat(TF_DXT5, TF_ARGB_8888);
    addRuntimeFormat(TF_A_8, TF_A_8);
    addRuntimeFormat(TF_P_8, TF_P_8);
}

void Texture::remove()
{
    ms_installed = false;
    delete ms_memoryBlockManager;
    ms_memoryBlockManager = nullptr;
}

int Texture::getRuntimeFormatCount(TextureFormat format) { return ms_runtimeFormatCount[format]; }
const TextureFormat *Texture::getRuntimeFormats(TextureFormat format) { return ms_runtimeFormats[format]; }
int Texture::getDiscardHighestMipMapLevels() { return ms_discardHighestMipMapLevels; }
int Texture::getDiscardHighestNormalMipMapLevels() { return ms_discardHighestNormalMipMapLevels; }

void *Texture::operator new(size_t) { return ms_memoryBlockManager->allocate(false); }
void Texture::operator delete(void *pointer) { ms_memoryBlockManager->free(pointer); }

// ---------------------------------------------------------------------------------------------------------------------------------
// constructors
// named texture; the DDS file is loaded right away
Texture::Texture(const CrcString &fileName)
: m_referenceCount(0), m_crcString(fileName), m_renderTarget(false), m_cube(false), m_cursorHack(false),
  m_width(0), m_height(0), m_mipmapLevelCount(0), m_graphicsData(nullptr), m_representativeColorComputed(0), m_representativeColor(0u)
{
    load(m_crcString.getString());
}

// 1x1 ARGB_8888 texture
Texture::Texture(int alpha, int red, int green, int blue)
: m_referenceCount(0), m_crcString(), m_renderTarget(false), m_cube(false), m_cursorHack(false),
  m_width(1), m_height(1), m_mipmapLevelCount(1), m_graphicsData(nullptr), m_representativeColorComputed(0), m_representativeColor(0u)
{
    const TextureFormat format = TF_ARGB_8888;
    m_graphicsData = Graphics::createTextureData(*this, &format, 1);

    LockData lockData(TF_ARGB_8888, CF_none, 0, 0, 0, 1, 1, true);
    lock(lockData);
    const uint32_t a = static_cast<uint32_t>(std::max(0, std::min(255, alpha)));
    const uint32_t r = static_cast<uint32_t>(std::max(0, std::min(255, red)));
    const uint32_t g = static_cast<uint32_t>(std::max(0, std::min(255, green)));
    const uint32_t b = static_cast<uint32_t>(std::max(0, std::min(255, blue)));
    *static_cast<uint32_t *>(lockData.getPixelData()) = (((a << 8 | r) << 8 | g) << 8) | b;
    unlock(lockData);
}

// texture from pixel data (one mip level), pixel data is in `format`
Texture::Texture(const void *pixelData, TextureFormat format, int width, int height, const TextureFormat *runtimeFormats, int numberOfRuntimeFormats)
: m_referenceCount(0), m_crcString(), m_renderTarget(false), m_cube(false), m_cursorHack(false),
  m_width(width), m_height(height), m_mipmapLevelCount(1), m_graphicsData(nullptr), m_representativeColorComputed(0), m_representativeColor(0u)
{
    m_graphicsData = Graphics::createTextureData(*this, runtimeFormats, numberOfRuntimeFormats);

    LockData lockData(format, CF_none, 0, 0, 0, m_width, m_height, true);
    lock(lockData);

    const TextureFormatInfo &info = TextureFormatInfo::getInfo(format);
    const unsigned rowBytes = static_cast<unsigned>(info.pixelByteCount * m_width);
    const uint8_t *source = static_cast<const uint8_t *>(pixelData);
    uint8_t *destination = static_cast<uint8_t *>(lockData.getPixelData());
    if (static_cast<unsigned>(lockData.getPitch()) == rowBytes)
        std::memcpy(destination, source, static_cast<size_t>(rowBytes) * static_cast<size_t>(m_height));
    else
    {
        for (int y = 0; y < m_height; ++y)
        {
            std::memcpy(destination, source, rowBytes);
            destination += lockData.getPitch();
            source += rowBytes;
        }
    }
    unlock(lockData);
}

// empty texture (render target and/or cube map), contents undefined
Texture::Texture(bool renderTarget, bool cubeMap, int width, int height, int numberOfMipMapLevels, const TextureFormat *runtimeFormats, int numberOfRuntimeFormats)
: m_referenceCount(0), m_crcString(), m_renderTarget(renderTarget), m_cube(cubeMap), m_cursorHack(false),
  m_width(width), m_height(height), m_mipmapLevelCount(numberOfMipMapLevels), m_graphicsData(nullptr), m_representativeColorComputed(0), m_representativeColor(0u)
{
    m_graphicsData = Graphics::createTextureData(*this, runtimeFormats, numberOfRuntimeFormats);
}

Texture::~Texture()
{
    delete m_graphicsData;
}

// ---------------------------------------------------------------------------------------------------------------------------------
void Texture::fetch() const { m_referenceCount.fetch_add(1); }                                 // atomic here, see release

// count; if (count < 1) { TextureList::removeFromList(this); delete this }.  Deliberate deviation (see Texture.h): a named texture's decrement and
// removeFromList happen under TextureList's critical section (TextureList::releaseReference); an unnamed one is in no list, its decrement is atomic.  The deletion stays
// outside the section, after the removal, as in the original.
void Texture::release() const
{
    bool last;
    if (m_crcString.isEmpty())
        last = m_referenceCount.fetch_sub(1) - 1 < 1;                                          // still referenced while the count stays >= 1
    else
        last = TextureList::releaseReference(*this);
    if (last)
        delete const_cast<Texture *>(this);
}

TextureFormat Texture::getNativeFormat() const { return m_graphicsData->getNativeFormat(); }

void Texture::lock(LockData &lockData) { lockData.m_readOnly = false; m_graphicsData->lock(lockData); }
void Texture::lockReadOnly(LockData &lockData) const { lockData.m_readOnly = true; m_graphicsData->lock(lockData); }
void Texture::unlock(LockData &lockData) const { m_graphicsData->unlock(lockData); }

// reads the 1x1 top of the mip chain
PackedArgb Texture::computeRepresentativeColor() const
{
    LockData lockData(TF_ARGB_8888, CF_none, m_mipmapLevelCount - 1, 0, 0, 1, 1, false);
    lockReadOnly(lockData);
    const uint32_t argb = *static_cast<const uint32_t *>(lockData.getPixelData());
    unlock(lockData);
    return PackedArgb(argb);
}

// computed at most five times (the exe keeps asking until the count reaches 5)
PackedArgb Texture::getRepresentativeColor() const
{
    if (m_representativeColorComputed < 5)
    {
        m_representativeColor = computeRepresentativeColor();
        ++m_representativeColorComputed;
    }
    return m_representativeColor;
}

// ---------------------------------------------------------------------------------------------------------------------------------
// stream one face/surface (all mip levels) from the DDS into the plugin texture
void Texture::loadSurface(TextureFormat format, CubeFace face, TextureFileReader &file, int numberOfHighestMipmapLevelsToDiscard, int numberOfLowestMipmapLevelsToDiscard)
{
    const TextureFormatInfo &info = TextureFormatInfo::getInfo(format);
    const int levelsToLoad = m_mipmapLevelCount + numberOfHighestMipmapLevelsToDiscard;
    for (int level = 0; level < levelsToLoad + numberOfLowestMipmapLevelsToDiscard; ++level)
    {
        int width, height;
        if (level < numberOfHighestMipmapLevelsToDiscard)
        {
            width = m_width << (numberOfHighestMipmapLevelsToDiscard - level);
            height = m_height << (numberOfHighestMipmapLevelsToDiscard - level);
        }
        else
        {
            const int shift = level - numberOfHighestMipmapLevelsToDiscard;
            width = m_width >> shift;
            height = m_height >> shift;
            if (width == 0) width = 1;
            if (height == 0) height = 1;
        }

        int filePitch, fileRows;
        if (!info.compressed)
        {
            filePitch = info.pixelByteCount * width;
            fileRows = height;
        }
        else
        {
            filePitch = ((info.blockWidth - 1 + width) / info.blockWidth) * info.blockSize;
            fileRows = (info.blockHeight - 1 + height) / info.blockHeight;
        }

        if (level < numberOfHighestMipmapLevelsToDiscard || level >= levelsToLoad)
        {
            file.seekCurrent(fileRows * filePitch);
        }
        else
        {
            LockData lockData(format, face, level - numberOfHighestMipmapLevelsToDiscard, 0, 0, width, height, true);
            lock(lockData);
            const int surfacePitch = lockData.getPitch();
            int rows = fileRows;
            if (filePitch == surfacePitch)
            {
                filePitch *= fileRows;
                rows = 1;
            }
            uint8_t *destination = static_cast<uint8_t *>(lockData.getPixelData());
            for (int row = 0; row < rows; ++row)
            {
                file.read(destination, filePitch);
                destination += surfacePitch;
            }
            unlock(lockData);
        }
    }
}

// Texture::load
void Texture::load(const char *fileName)
{
    std::vector<uint8_t> fileData;
    if (!GraphicsFileSources::openFile(fileName, fileData))                                    // TreeFile::open(name, PriorityData, true)
    {
        Warning("Could not open texture %s", fileName);
        if (std::strcmp(fileName, TextureList::getDefaultTextureName()) == 0)
        {
            Fatal("Could not open default texture %s", fileName);   // exe: infinite recursion
            return;
        }
        load(TextureList::getDefaultTextureName());
        return;
    }

    TextureFileReader file(fileData);
    uint32_t magic = 0;
    file.read(&magic, 4);                                                                      // not validated
    DdsHeader header;
    std::memset(&header, 0, sizeof(header));
    file.read(&header, sizeof(header));

    m_cube = header.caps2 != 0;
    m_height = static_cast<int>(header.height);
    m_width = static_cast<int>(header.width);
    m_mipmapLevelCount = static_cast<int>(header.mipMapCount);
    if (m_mipmapLevelCount == 0)
        m_mipmapLevelCount = 1;

    bool blockCompressed = false;
    const TextureFormat format = decideSourceFormat(header, blockCompressed);
    if (format == cs_invalidFormat)
    {
        load(TextureList::getDefaultTextureName());
        return;
    }

    // how many mip levels to leave out
    int lowestToDiscard = 0;
    if (m_cube && m_mipmapLevelCount > 1 && !Graphics::supportsMipmappedCubeMaps())             // cube maps without mipmap support keep one level
    {
        lowestToDiscard = m_mipmapLevelCount - 1;
        m_mipmapLevelCount = 1;
    }

    int discard = ms_discardHighestMipMapLevels;
    if (std::strstr(fileName, "_n.dds") != nullptr && ms_discardHighestMipMapLevels < ms_discardHighestNormalMipMapLevels)
        discard = ms_discardHighestNormalMipMapLevels;
    int highestToDiscard = m_mipmapLevelCount - 1;
    if (discard < 0)
        highestToDiscard = 0;
    else
    {
        if (discard <= highestToDiscard)
            highestToDiscard = discard;
        if (highestToDiscard != 0)
        {
            const int originalWidth = m_width;
            if (!blockCompressed)
            {
                while ((originalWidth >> highestToDiscard) < 1 || (m_height >> highestToDiscard) < 1)
                    --highestToDiscard;
            }
            else
            {
                while ((originalWidth >> highestToDiscard) < 4 || (m_height >> highestToDiscard) < 4)
                    --highestToDiscard;
            }
            m_mipmapLevelCount -= highestToDiscard;
            m_height >>= highestToDiscard;
            m_width = originalWidth >> highestToDiscard;
        }
    }

    if (m_graphicsData == nullptr)
        m_graphicsData = Graphics::createTextureData(*this, ms_runtimeFormats[format], ms_runtimeFormatCount[format]);

    if (m_cube)
    {
        for (int face = 0; face < 6; ++face)
            loadSurface(format, static_cast<CubeFace>(face), file, highestToDiscard, lowestToDiscard);
    }
    else
        loadSurface(format, CF_none, file, highestToDiscard, lowestToDiscard);
}
