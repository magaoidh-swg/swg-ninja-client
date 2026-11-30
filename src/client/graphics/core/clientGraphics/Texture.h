// Texture (0x30 bytes; the plugin s207_r.dll reads its fields by offset)
// Texture.h -- a reference-counted GPU texture. Named textures live in TextureList (keyed by CrcString); anonymous ones (1x1 colour,
// from pixel data, render targets / cube maps) are owned by their creator. The pixel storage is the plugin's TextureGraphicsData.
//
// TextureFormat has 14 values. m_renderTarget lives at +0x14, m_cube at +0x15, m_cursorHack at +0x16.
#ifndef SWG_CLIENT_GRAPHICS_CORE_TEXTURE_H
#define SWG_CLIENT_GRAPHICS_CORE_TEXTURE_H

#include "clientGraphics/TextureFormat.h"
#include "Colors.h"
#include "CrcStrings.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include "../../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT
#include "../../ClientGraphics/EngineObjectLayout.h"         // the fields the graphics plugin reads, per architecture

class MemoryBlockManager;
class TextureFileReader;
class TextureList;
class Graphics;

class TextureGraphicsData
{
public:
    // The lock descriptor passed to the plugin. 0x2c bytes (Texture::lock stores readOnly at +0x1d).
    class LockData
    {
        friend class Texture;
    public:
        LockData(TextureFormat format, int level, int x, int y, int width, int height, bool discardContents)
        : m_format(format), m_cubeFace(CF_none), m_level(level), m_x(x), m_y(y), m_width(width), m_height(height),
          m_discardContents(discardContents), m_readOnly(false), m_pitch(0), m_pixelData(nullptr), m_reserved(nullptr) {}
        LockData(TextureFormat format, CubeFace cubeFace, int level, int x, int y, int width, int height, bool discardContents)
        : m_format(format), m_cubeFace(cubeFace), m_level(level), m_x(x), m_y(y), m_width(width), m_height(height),
          m_discardContents(discardContents), m_readOnly(false), m_pitch(0), m_pixelData(nullptr), m_reserved(nullptr) {}

        TextureFormat getFormat() const { return m_format; }
        CubeFace      getCubeFace() const { return m_cubeFace; }
        int           getLevel() const { return m_level; }
        int           getX() const { return m_x; }
        int           getY() const { return m_y; }
        int           getWidth() const { return m_width; }
        int           getHeight() const { return m_height; }
        bool          isReadOnly() const { return m_readOnly; }
        bool          shouldDiscardContents() const { return m_discardContents; }
        int           getPitch() const { return m_pitch; }
        void         *getPixelData() { return m_pixelData; }

        // plugin side (the plugin fills pitch / pixelData / reserved while locking)
        void setPitch(int pitch) { m_pitch = pitch; }
        void setPixelData(void *pixelData) { m_pixelData = pixelData; }
        void *getReserved() const { return m_reserved; }
        void setReserved(void *reserved) { m_reserved = reserved; }

    private:
        TextureFormat m_format;          // +0x00
        CubeFace      m_cubeFace;        // +0x04
        int           m_level;           // +0x08
        int           m_x;               // +0x0c
        int           m_y;               // +0x10
        int           m_width;           // +0x14
        int           m_height;          // +0x18
        bool          m_discardContents; // +0x1c
        bool          m_readOnly;        // +0x1d (written by Texture::lock / lockReadOnly)
        int           m_pitch;           // +0x20
        void         *m_pixelData;       // +0x24
        void         *m_reserved;        // +0x28
    };

    virtual ~TextureGraphicsData();
    virtual TextureFormat getNativeFormat() const = 0;   // vtable +4  (called by Texture::getNativeFormat)
    virtual void          lock(LockData &lockData) = 0;  // vtable +8
    virtual void          unlock(LockData &lockData) = 0;// vtable +0xc
};

SWG_ORIGINAL_LAYOUT(sizeof(TextureGraphicsData::LockData) == 0x2c, "LockData is 0x2c bytes in the exe");

class Texture
{
    friend class TextureList;
    friend class Graphics;

public:
    typedef TextureGraphicsData::LockData LockData;

    static void install();
    static void remove();                                                       // ExitChain "Texture::remove"
    static void *operator new(size_t size);
    static void  operator delete(void *pointer);

    void fetch() const;                                                         // increments the reference count (atomic here, see release)
    // last release removes the texture from TextureList and frees it.  A deliberate deviation (the same as MeshGeneratorTemplate::release):
    // the original decrements the count WITHOUT TextureList's critical section (the plain load / decrement / store), while
    // the asynchronous loader's worker pins ".dds" textures under it (asynchronousLoaderFetchNoCreate -> create).  A lost update frees a
    // texture under a holder; a worker that finds the texture between the last decrement and removeFromList pins a texture that is then deleted.
    // Here the count is atomic and a NAMED texture's decrement and removeFromList happen under the list's section (TextureList::releaseReference); the texture is
    // deleted after the section is left, as in the original.  Unnamed textures are not in the list (no other thread can find them): an atomic decrement.
    // Test: tests/w22_final/w22_final_texture_race_test.
    void release() const;

    const CrcString &getCrcString() const { return m_crcString; }
    const char *getName() const { return m_crcString.getString(); }
    bool isRenderTarget() const { return m_renderTarget; }
    bool isCubeMap() const { return m_cube; }
    int  getWidth() const { return m_width; }
    int  getHeight() const { return m_height; }
    int  getMipmapLevelCount() const { return m_mipmapLevelCount; }
    int  getReferenceCount() const { return m_referenceCount.load(); }
    TextureFormat getNativeFormat() const;
    TextureGraphicsData const *getGraphicsData() const { return m_graphicsData; }

    void lock(LockData &lockData);
    void lockReadOnly(LockData &lockData) const;
    void unlock(LockData &lockData) const;

    PackedArgb getRepresentativeColor() const;

    // the DDS loader (a name that does not open / has an unsupported pixel format loads the default texture instead)
    void load(const char *fileName);

    // static helpers exposed for tests/diagnostics: the per-format runtime fallback lists built by install
    static int getRuntimeFormatCount(TextureFormat format);
    static const TextureFormat *getRuntimeFormats(TextureFormat format);        // 6 entries per format, first getRuntimeFormatCount valid
    // discard-level settings latched by install
    static int getDiscardHighestMipMapLevels();
    static int getDiscardHighestNormalMipMapLevels();

private:
    explicit Texture(const CrcString &fileName);
    Texture(int alpha, int red, int green, int blue);                           // 1x1 ARGB texture, channels clamped to 0..255
    Texture(const void *pixelData, TextureFormat format, int width, int height, const TextureFormat *runtimeFormats, int numberOfRuntimeFormats);
    Texture(bool renderTarget, bool cubeMap, int width, int height, int numberOfMipMapLevels, const TextureFormat *runtimeFormats, int numberOfRuntimeFormats);
    ~Texture();
    Texture(const Texture &);
    Texture &operator=(const Texture &);

    void loadSurface(TextureFormat format, CubeFace face, TextureFileReader &file, int numberOfHighestMipmapLevelsToDiscard, int numberOfLowestMipmapLevelsToDiscard);
    PackedArgb computeRepresentativeColor() const;

    mutable std::atomic<int> m_referenceCount;             // +0x00 (an int in the original; atomic here, the same 4 bytes -- see release)
    PersistentCrcString  m_crcString;                      // +0x04 (0x10 bytes)
    bool                 m_renderTarget;                   // +0x14
    bool                 m_cube;                           // +0x15
    bool                 m_cursorHack;                     // +0x16 (set once Graphics::setMouseCursor has forced the alpha channel to 0/255)
    int                  m_width;                          // +0x18
    int                  m_height;                         // +0x1c
    int                  m_mipmapLevelCount;               // +0x20
    TextureGraphicsData *m_graphicsData;                   // +0x24
    mutable uint8_t      m_representativeColorComputed;    // +0x28 (number of computations done, max 5)
    mutable PackedArgb   m_representativeColor;            // +0x2c

#if defined(_M_IX86) || defined(__i386__)
    static void layoutChecks()
    {
        SWG_ORIGINAL_LAYOUT(offsetof(Texture, m_renderTarget) == 0x14 && offsetof(Texture, m_cube) == 0x15 && offsetof(Texture, m_width) == 0x18 &&
                            offsetof(Texture, m_graphicsData) == 0x24 && offsetof(Texture, m_representativeColor) == 0x2c, "Texture layout");
    }
#endif
    // the fields the graphics plugin reads by offset (EngineObjectLayout.h), on every architecture
    static void pluginLayoutChecks()
    {
        SWG_PORTABLE_LAYOUT(offsetof(Texture, m_renderTarget) == EngineObjectLayout::Texture::renderTarget && offsetof(Texture, m_cube) == EngineObjectLayout::Texture::cube &&
                            offsetof(Texture, m_width) == EngineObjectLayout::Texture::width && offsetof(Texture, m_height) == EngineObjectLayout::Texture::height &&
                            offsetof(Texture, m_mipmapLevelCount) == EngineObjectLayout::Texture::mipmapLevelCount &&
                            offsetof(Texture, m_graphicsData) == EngineObjectLayout::Texture::graphicsData, "Texture: the fields the plugin reads");
        // the lock descriptor the plugin fills (Direct3d9::TextureLockData asserts the same values)
        SWG_PORTABLE_LAYOUT(sizeof(LockData) == EngineObjectLayout::TextureLockData::size && offsetof(LockData, m_height) == EngineObjectLayout::TextureLockData::height &&
                            offsetof(LockData, m_discardContents) == EngineObjectLayout::TextureLockData::discardContents &&
                            offsetof(LockData, m_readOnly) == EngineObjectLayout::TextureLockData::readOnly &&
                            offsetof(LockData, m_pitch) == EngineObjectLayout::TextureLockData::pitch &&
                            offsetof(LockData, m_pixelData) == EngineObjectLayout::TextureLockData::pixelData &&
                            offsetof(LockData, m_reserved) == EngineObjectLayout::TextureLockData::reserved, "Texture::LockData: the fields the plugin reads and fills");
    }
};

SWG_PORTABLE_LAYOUT(sizeof(std::atomic<int>) == sizeof(int), "the reference count keeps the original's 4 bytes at +0x00");
SWG_ORIGINAL_LAYOUT(sizeof(Texture) == 0x30, "Texture is 0x30 bytes (MemoryBlockManager element size)");

#endif
