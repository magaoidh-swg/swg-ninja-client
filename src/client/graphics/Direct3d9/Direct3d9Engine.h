// accessors for the exe-side engine objects the plugin reads directly (layouts recovered from the plugin's accesses only)
// Direct3d9Engine.h
//
// The plugin receives references to engine objects (Texture, HardwareVertexBuffer, VertexBufferVector, ...) whose classes belong to the
// exe (clientGraphics packages). The 2005 plugin reads a few fields by raw offset; the offsets are exactly those reads in s207_r.dll.
// Nothing else about the engine classes is assumed.  The offsets are EngineObjectLayout.h's -- the original's on x86,
// the x64 layout's on x64, tied to the engine's members by asserts next to the classes.
#ifndef SWG_CLIENT_GRAPHICS_DIRECT3D9_ENGINE_H
#define SWG_CLIENT_GRAPHICS_DIRECT3D9_ENGINE_H

#include "EngineObjectLayout.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_PORTABLE_LAYOUT

#include <d3d9.h>
#include <cstddef>
#include <cstdint>

namespace Direct3d9
{
    // Texture (exe class). Fields read by Gl_api::setMouseCursor and setRenderTarget.
    inline char *textureBytes(const void *texture) { return reinterpret_cast<char *>(const_cast<void *>(texture)); }
    inline bool textureIsRenderTarget(const void *texture) { return textureBytes(texture)[EngineObjectLayout::Texture::renderTarget] != 0; }       // Texture+0x14
    inline int  textureWidth(const void *texture) { return *reinterpret_cast<int *>(textureBytes(texture) + EngineObjectLayout::Texture::width); }   // Texture+0x18
    inline int  textureHeight(const void *texture) { return *reinterpret_cast<int *>(textureBytes(texture) + EngineObjectLayout::Texture::height); }  // Texture+0x1c
    inline void *textureGraphicsData(const void *texture) { return *reinterpret_cast<void **>(textureBytes(texture) + EngineObjectLayout::Texture::graphicsData); }   // Texture+0x24 = Direct3d9_TextureData *
    // Direct3d9_TextureData+8 = the IDirect3DBaseTexture9 (IDirect3DTexture9 or IDirect3DCubeTexture9)
    inline IDirect3DBaseTexture9 *textureD3dTexture(const void *texture);

    // the plugin's own data objects, where one translation unit reads the members of another's class by offset (the original's flat code does
    // the same).  x86: the original's offsets; x64: the same members with 8-byte pointers and vtable pointers.  Each class asserts its values with offsetof
    // (Direct3d9Buffers.cpp, Direct3d9Ex.cpp, Direct3d9Texture.cpp, Direct3d9Shader.cpp).
    namespace DataLayout
    {
        // Direct3d9_TextureData (and the 9Ex TextureDataEx, which keeps its prefix): +8 the Direct3D texture; TextureDataEx +0x10 the heap copy
        constexpr size_t textureD3dTexture = SWG_ENGINE_OFFSET(8, 0x10);
        constexpr size_t textureExCopy = SWG_ENGINE_OFFSET(0x10, 0x20);
        // Direct3d9_StaticIndexBufferData (and StaticIndexBufferDataEx): +8 the Direct3D index buffer
        constexpr size_t staticIndexBuffer = SWG_ENGINE_OFFSET(8, 0x10);
        // Direct3d9_DynamicIndexBufferData: +4 first index, +8 index count
        constexpr size_t dynamicIndexStart = SWG_ENGINE_OFFSET(4, 8);
        constexpr size_t dynamicIndexCount = SWG_ENGINE_OFFSET(8, 0xc);
        // Direct3d9_StaticVertexBufferData (and StaticVertexBufferDataEx): +8 descriptor, +0xc Direct3D vertex buffer, +0x10 declaration
        constexpr size_t staticVertexDescriptor = SWG_ENGINE_OFFSET(8, 0x10);
        constexpr size_t staticVertexBuffer = SWG_ENGINE_OFFSET(0xc, 0x18);
        constexpr size_t staticVertexDeclaration = SWG_ENGINE_OFFSET(0x10, 0x20);
        // Direct3d9_DynamicVertexBufferData: +4 descriptor, +8 vertex count, +0xc first vertex, +0x10 declaration
        constexpr size_t dynamicVertexDescriptor = SWG_ENGINE_OFFSET(4, 8);
        constexpr size_t dynamicVertexCount = SWG_ENGINE_OFFSET(8, 0x10);
        constexpr size_t dynamicVertexFirst = SWG_ENGINE_OFFSET(0xc, 0x14);
        constexpr size_t dynamicVertexDeclaration = SWG_ENGINE_OFFSET(0x10, 0x18);
        // Direct3d9_VertexBufferVectorData: +4 declaration
        constexpr size_t vertexBufferVectorDeclaration = SWG_ENGINE_OFFSET(4, 8);
        // Direct3d9_PixelShaderProgramData: +4 the Direct3D pixel shader
        constexpr size_t pixelShaderProgramShader = SWG_ENGINE_OFFSET(4, 8);
    }

    inline IDirect3DBaseTexture9 *textureD3dTexture(const void *texture)
    { return *reinterpret_cast<IDirect3DBaseTexture9 **>(reinterpret_cast<char *>(textureGraphicsData(texture)) + DataLayout::textureD3dTexture); }

    // Texture::LockData (exe class TextureGraphicsData::LockData) as the plugin's texture datas read and fill it (Direct3d9Texture.cpp lock
    // unlock, and the 9Ex texture data of Direct3d9Ex.cpp): in: format +0, cubeFace +4, level +8, x +0xc, y +0x10, width +0x14, height +0x18
    // discard +0x1c, readOnly +0x1d; out: pitch +0x20, bits +0x24, staging surface +0x28 (when the lock needed a format conversion).  This is
    // the one definition for both translation units, tied to EngineObjectLayout.h, whose values the
    // engine class asserts as well (Texture.h).
    struct TextureLockData
    {
        int format, cubeFace, level, x, y, width, height;
        char discard, readOnly, pad[2];
        int pitch;
        void *bits;
        IDirect3DSurface9 *surface;
    };
    SWG_PORTABLE_LAYOUT(sizeof(TextureLockData) == EngineObjectLayout::TextureLockData::size && offsetof(TextureLockData, height) == EngineObjectLayout::TextureLockData::height &&
                        offsetof(TextureLockData, discard) == EngineObjectLayout::TextureLockData::discardContents &&
                        offsetof(TextureLockData, readOnly) == EngineObjectLayout::TextureLockData::readOnly &&
                        offsetof(TextureLockData, pitch) == EngineObjectLayout::TextureLockData::pitch &&
                        offsetof(TextureLockData, bits) == EngineObjectLayout::TextureLockData::pixelData &&
                        offsetof(TextureLockData, surface) == EngineObjectLayout::TextureLockData::reserved, "Texture::LockData as the plugin reads it");
}

#endif
