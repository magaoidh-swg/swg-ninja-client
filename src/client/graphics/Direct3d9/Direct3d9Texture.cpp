// Direct3d9_TextureData and the global texture registry of s207_r.dll (the format conversions of lock / unlock are SurfaceConvert.cpp)
// Direct3d9Texture.cpp
//
//   Direct3d9_TextureData::install creates "Direct3d9_TextureData::memoryBlockManager", asks the device which of the 16 engine texture
//   formats it supports (TextureFormatInfo::setSupported) and creates the global texture registry.
//   The rest: Direct3d9_TextureData::remove, operator new / delete (block manager), the constructor (CreateTexture / CreateCubeTexture
//   with format fallback), the destructor, getNativeFormat, lock, unlock, Gl_api::createTextureData, setGlobalTexture,
//   releaseAllGlobalTextures, findGlobalTexture and isGlobalTextureTag.
//
// The engine's Texture is read by raw offset (Direct3d9Engine.h plus +0x15 cube map flag, +0x20 mipmap level count); TextureGraphicsData is
// the abstract base the exe calls through (vtable: dtor, getNativeFormat, lock, unlock).
#include "Direct3d9Internal.h"
#include "Direct3d9Engine.h"
#include "Direct3d9Ex.h"
#include "Direct3d9GraphicsData.h"
#include "MemoryBlockManager.h"
#include "SurfaceConvert.h"

#include <map>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace
{
    using namespace Direct3d9;
    MemoryBlockManager *s_textureManager = nullptr;

    // engine TextureFormat -> D3DFORMAT (0 = no Direct3D equivalent)
    const unsigned s_textureFormats[18] = {
        0x15, 0x1a, 0x19, 0x16, 0x14, 0x14, 0x14,                            // A8R8G8B8, A4R4G4B4, A1R5G5B5, X8R8G8B8, R8G8B8 (x3)
        0x31545844, 0x32545844, 0x33545844, 0x34545844, 0x35545844,          // DXT1..DXT5
        0x1c, 0x29, 0x71, 0x74, 0, 0 };                                       // A8, P8, A16B16G16R16F, A32B32G32R32F

    struct GlobalTexture { const void *texture; void *graphicsData; };
    std::map<uint32_t, GlobalTexture> s_globalTextures;
    void *s_missingSlot = nullptr;

    inline bool textureIsCubeMap(const void *texture) { return textureBytes(texture)[EngineObjectLayout::Texture::cube] != 0; }     // Texture+0x15
    inline int textureLevels(const void *texture) { return *reinterpret_cast<int *>(textureBytes(texture) + EngineObjectLayout::Texture::mipmapLevelCount); }   // Texture+0x20

    // Texture::LockData (exe class): Direct3d9::TextureLockData of Direct3d9Engine.h (shared with Direct3d9Ex.cpp)
    typedef Direct3d9::TextureLockData LockData;
    SWG_ORIGINAL_LAYOUT(sizeof(LockData) == 0x2c, "Texture::LockData as the plugin reads it");
    SWG_ORIGINAL_LAYOUT(offsetof(LockData, discard) == 0x1c && offsetof(LockData, pitch) == 0x20 && offsetof(LockData, surface) == 0x28, "LockData layout");
}

namespace Direct3d9
{
    // Direct3d9_TextureData (0x10 bytes): +4 engine Texture, +8 IDirect3DBaseTexture9, +0xc selected TextureFormat
    class TextureData : public ::TextureGraphicsData
    {
    public:
        // param: the engine's Texture, the formats the engine accepts in order of preference
        TextureData(const void *engineTexture, const int *formats, int numberOfFormats)
            : m_texture(engineTexture), m_d3dTexture(nullptr), m_selectedFormat(6)
        {
            // the Direct3D texture the stage code reads by offset (Direct3d9Engine.h DataLayout), on every architecture
            SWG_PORTABLE_LAYOUT(offsetof(TextureData, m_d3dTexture) == DataLayout::textureD3dTexture, "Direct3d9_TextureData layout");
            const bool renderTarget = textureIsRenderTarget(engineTexture);
            const unsigned usage = renderTarget ? 1u : 0u;                                  // D3DUSAGE_RENDERTARGET
            const D3DPOOL pool = renderTarget ? D3DPOOL_DEFAULT : D3DPOOL_MANAGED;
            const bool cube = textureIsCubeMap(engineTexture);
            for (int i = 0; i < numberOfFormats; ++i)
            {
                const unsigned char *info = svc.textureFormatInfo(formats[i]);
                if (*info != 0)                                                              // supported
                {
                    m_selectedFormat = formats[i];
                    const D3DFORMAT format = static_cast<D3DFORMAT>(s_textureFormats[formats[i]]);
                    if (!cube)
                    {
                        IDirect3DTexture9 *texture = nullptr;
                        const HRESULT hr = device->CreateTexture(static_cast<UINT>(textureWidth(engineTexture)), static_cast<UINT>(textureHeight(engineTexture)),
                                                                  static_cast<UINT>(textureLevels(engineTexture)), usage, format, pool, &texture, nullptr);
                        m_d3dTexture = texture;
                        if (FAILED(hr)) fatalHr("CreateTexture failed %d", hr);
                    }
                    else
                    {
                        IDirect3DCubeTexture9 *texture = nullptr;
                        const HRESULT hr = device->CreateCubeTexture(static_cast<UINT>(textureWidth(engineTexture)), static_cast<UINT>(textureLevels(engineTexture)),
                                                                      usage, format, pool, &texture, nullptr);
                        if (FAILED(hr)) fatalHr("CreateCubeTexture failed %d", hr);
                        m_d3dTexture = texture;
                    }
                }
                if (m_d3dTexture) break;
            }
        }
        ~TextureData() override
        {
            if (m_d3dTexture)
            {
                clearTextureReferences(this);
                m_d3dTexture->Release();
                m_d3dTexture = nullptr;
            }
        }
        static void *operator new(size_t) { return s_textureManager->allocate(false); }
        static void operator delete(void *p) { s_textureManager->free(p); }

        int getNativeFormat() const override { return m_selectedFormat; }

        void lock(void *lockDataPointer) override
        {
            LockData &lockData = *static_cast<LockData *>(lockDataPointer);
            const bool cube = textureIsCubeMap(m_texture);
            const DWORD flags = lockData.readOnly ? D3DLOCK_READONLY : 0;
            if (lockData.format == 0x11) lockData.format = m_selectedFormat;                                  // "native format"
            if (lockData.format == m_selectedFormat)
            {
                RECT rect = { lockData.x, lockData.y, lockData.x + lockData.width, lockData.y + lockData.height };
                D3DLOCKED_RECT locked;
                HRESULT hr;
                if (!cube) hr = static_cast<IDirect3DTexture9 *>(m_d3dTexture)->LockRect(static_cast<UINT>(lockData.level), &locked, &rect, flags);
                else hr = static_cast<IDirect3DCubeTexture9 *>(m_d3dTexture)->LockRect(static_cast<D3DCUBEMAP_FACES>(lockData.cubeFace), static_cast<UINT>(lockData.level), &locked, &rect, flags);
                if (FAILED(hr)) fatalHr("LockRect failed %d", hr);
                lockData.surface = nullptr;
                lockData.bits = locked.pBits;
                lockData.pitch = locked.Pitch;
                return;
            }
            // different format than the texture's: lock a scratch surface of the requested format and convert on unlock
            int width = lockData.width, height = lockData.height;
            if (lockData.format == 7 || lockData.format == 8 || lockData.format == 9 || lockData.format == 10 || lockData.format == 11)       // DXT1..DXT5 need whole 4x4 blocks
            {
                if (width < 4) width = 4;
                if (height < 4) height = 4;
            }
            IDirect3DSurface9 *staging = nullptr;
            HRESULT hr = device->CreateOffscreenPlainSurface(static_cast<UINT>(width), static_cast<UINT>(height), static_cast<D3DFORMAT>(s_textureFormats[lockData.format]),
                                                              D3DPOOL_SCRATCH, &staging, nullptr);
            if (FAILED(hr)) fatalHr("CreateOffscreenPlainSurface failed %d", hr);
            lockData.surface = staging;
            if (!lockData.discard)                                                                    // keep the existing texels
            {
                IDirect3DSurface9 *source = nullptr;
                if (!cube) hr = static_cast<IDirect3DTexture9 *>(m_d3dTexture)->GetSurfaceLevel(static_cast<UINT>(lockData.level), &source);
                else hr = static_cast<IDirect3DCubeTexture9 *>(m_d3dTexture)->GetCubeMapSurface(static_cast<D3DCUBEMAP_FACES>(lockData.cubeFace), static_cast<UINT>(lockData.level), &source);
                if (FAILED(hr)) fatalHr(cube ? "GetCubeMapSurface failed %d" : "GetSurfaceLevel failed %d", hr);
                RECT sourceRect = { lockData.x, lockData.y, lockData.x + lockData.width, lockData.y + lockData.height };
                // D3DXLoadSurfaceFromSurface(staging, NULL, NULL, source, NULL, &sourceRect, D3DX_FILTER_NONE, 0)
                hr = SurfaceCopy::loadSurfaceFromSurface(staging, nullptr, source, &sourceRect);
                if (hr == E_NOTIMPL)
                    svc.reportPrintf("UNIMPLEMENTED Direct3d9_TextureData::lock: no reconstructed D3DX conversion from texture format %d to format %d", m_selectedFormat, lockData.format);
                else if (FAILED(hr))
                    fatalHr("D3DXLoadSurfaceFromSurface failed %d", hr);
                source->Release();
            }
            RECT whole = { 0, 0, width, height };
            D3DLOCKED_RECT locked;
            hr = staging->LockRect(&locked, &whole, flags);
            if (FAILED(hr)) fatalHr("LockRect failed %d", hr);
            lockData.bits = locked.pBits;
            lockData.pitch = locked.Pitch;
        }

        void unlock(void *lockDataPointer) override
        {
            LockData &lockData = *static_cast<LockData *>(lockDataPointer);
            const bool cube = textureIsCubeMap(m_texture);
            IDirect3DSurface9 *staging = lockData.surface;
            if (!staging)
            {
                HRESULT hr;
                if (!cube) hr = static_cast<IDirect3DTexture9 *>(m_d3dTexture)->UnlockRect(static_cast<UINT>(lockData.level));
                else hr = static_cast<IDirect3DCubeTexture9 *>(m_d3dTexture)->UnlockRect(static_cast<D3DCUBEMAP_FACES>(lockData.cubeFace), static_cast<UINT>(lockData.level));
                if (FAILED(hr)) fatalHr("failed to unlock rect %d", hr);
                lockData.pitch = 0;
                lockData.bits = nullptr;
                lockData.surface = nullptr;
                return;
            }
            HRESULT hr = staging->UnlockRect();
            if (FAILED(hr)) fatalHr("UnlockRect failed %d", hr);
            IDirect3DSurface9 *destination = nullptr;
            if (!cube) hr = static_cast<IDirect3DTexture9 *>(m_d3dTexture)->GetSurfaceLevel(static_cast<UINT>(lockData.level), &destination);
            else hr = static_cast<IDirect3DCubeTexture9 *>(m_d3dTexture)->GetCubeMapSurface(static_cast<D3DCUBEMAP_FACES>(lockData.cubeFace), static_cast<UINT>(lockData.level), &destination);
            if (FAILED(hr)) fatalHr(cube ? "GetCubeMapSurface failed %d" : "GetSurfaceLevel failed %d", hr);
            RECT destinationRect = { lockData.x, lockData.y, lockData.x + lockData.width, lockData.y + lockData.height };
            // A read only lock of a texture that is stored compressed (Texture::computeRepresentativeColor reads the 1 x 1 top of every DXT texture as ARGB_8888): the original
            // compresses the scratch surface into the texture again; D3DX's DXT compressor is not reconstructed (SurfaceConvert.cpp) and a read only lock cannot have changed
            // anything, so nothing is written back (the original rewrites the block with the recompressed pixel -- a loss the texture does not need).
            const bool compressedNative = m_selectedFormat >= 7 && m_selectedFormat <= 11;
            if (!(lockData.readOnly && compressedNative))
            {
                // D3DXLoadSurfaceFromSurface(destination, NULL, &destinationRect, staging, NULL, NULL, D3DX_FILTER_NONE, 0)
                hr = SurfaceCopy::loadSurfaceFromSurface(destination, &destinationRect, staging, nullptr);
                if (hr == E_NOTIMPL)
                    svc.reportPrintf("UNIMPLEMENTED Direct3d9_TextureData::unlock: no reconstructed D3DX conversion from format %d to texture format %d", lockData.format, m_selectedFormat);
                else if (FAILED(hr))
                    fatalHr("D3DXLoadSurfaceFromSurface failed %d", hr);
            }
            destination->Release();
            staging->Release();
            lockData.pitch = 0;
            lockData.bits = nullptr;
            lockData.surface = nullptr;
        }
    private:
        const void *m_texture;                   // +4
        IDirect3DBaseTexture9 *m_d3dTexture;     // +8
        int m_selectedFormat;                    // +0xc
    };
    SWG_ORIGINAL_LAYOUT(sizeof(TextureData) == 0x10, "Direct3d9_TextureData is 0x10 bytes (MemoryBlockManager element size)");

    void installTextureManager()
    {
        s_textureManager = new MemoryBlockManager("Direct3d9_TextureData::memoryBlockManager", true, memoryBlockElementSize<TextureData>(0x10), 0, 0, 0);
        for (int format = 0; format < 16; ++format)
        {
            bool supported = false;
            if (s_textureFormats[format] != 0)
            {
                const HRESULT hr = d3d->CheckDeviceFormat(adapterOrdinal, D3DDEVTYPE_HAL, static_cast<D3DFORMAT>(adapterFormat), 0, D3DRTYPE_TEXTURE, static_cast<D3DFORMAT>(s_textureFormats[format]));
                if (hr == D3D_OK) supported = true;
                else if (hr == D3DERR_NOTAVAILABLE) supported = false;
                else if (FAILED(hr)) fatalHr("CheckDeviceFormat failed %d", hr);
            }
            svc.setTextureFormatSupported(format, supported);
        }
        s_globalTextures.clear();
    }

    // skipped entirely while the process is fataling
    void removeTextureManager()
    {
        if (svc.isFataling()) return;
        delete s_textureManager;
        s_textureManager = nullptr;
        releaseAllGlobalTextures();
    }

    // Gl_api slot 69
    ::TextureGraphicsData *createTextureData(const void *engineTexture, const int *runtimeFormats, int numberOfRuntimeFormats)
    {
        if (Ex::active) return Ex::createTextureData(engineTexture, runtimeFormats, numberOfRuntimeFormats);   // no D3DPOOL_MANAGED on a 9Ex device
        return new TextureData(engineTexture, runtimeFormats, numberOfRuntimeFormats);
    }

    unsigned textureFormatToD3d(int engineFormat) { return static_cast<unsigned>(engineFormat) < 18u ? s_textureFormats[engineFormat] : 0u; }

    // Gl_api slot 52
    void setGlobalTextureImpl(uint32_t tag, const void *texture)
    {
        auto found = s_globalTextures.find(tag);
        void *graphicsData = *reinterpret_cast<void **>(textureBytes(texture) + EngineObjectLayout::Texture::graphicsData);   // Texture+0x24
        if (found == s_globalTextures.end())
        {
            s_globalTextures[tag] = GlobalTexture{ texture, graphicsData };
            svc.textureFetch(SWG_THIS_ARG(texture));
        }
        else if (found->second.texture != texture)
        {
            svc.textureFetch(SWG_THIS_ARG(texture));
            svc.textureRelease(SWG_THIS_ARG(found->second.texture));
            found->second.texture = texture;
            found->second.graphicsData = graphicsData;
        }
    }

    // Gl_api slot 53
    void releaseAllGlobalTextures()
    {
        while (!s_globalTextures.empty())
        {
            auto first = s_globalTextures.begin();
            svc.textureRelease(SWG_THIS_ARG(first->second.texture));
            s_globalTextures.erase(first);
        }
    }

    // address of the graphics data slot of a registered global texture tag (the slot is updated if the tag is re-registered)
    void **findGlobalTextureSlot(uint32_t tag)
    {
        auto found = s_globalTextures.find(tag);
        return found == s_globalTextures.end() ? &s_missingSlot : &found->second.graphicsData;
    }

    // tags of global textures: 'ENVM' (0x454e564d... as 'MVNE') or anything starting with '_'
    bool isGlobalTextureTag(uint32_t tag)
    {
        return tag == 0x454e564d || (tag & 0xff000000u) == 0x5f000000u;
    }
}
