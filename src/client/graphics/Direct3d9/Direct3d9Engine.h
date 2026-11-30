// accessors for the exe-side engine objects the plugin reads directly (layouts recovered from the plugin's accesses only)
// Direct3d9Engine.h
//
// The plugin receives references to engine objects (Texture, HardwareVertexBuffer, VertexBufferVector, ...) whose classes belong to the
// exe (clientGraphics packages). The 2005 plugin reads a few fields by raw offset; the offsets below are exactly those reads in
// s207_r.dll. Nothing else about the engine classes is assumed.
#ifndef SWG_CLIENT_GRAPHICS_DIRECT3D9_ENGINE_H
#define SWG_CLIENT_GRAPHICS_DIRECT3D9_ENGINE_H

#include <d3d9.h>
#include <cstdint>

namespace Direct3d9
{
    // Texture (exe class). Fields read by Gl_api::setMouseCursor and setRenderTarget.
    inline char *textureBytes(const void *texture) { return reinterpret_cast<char *>(const_cast<void *>(texture)); }
    inline bool textureIsRenderTarget(const void *texture) { return textureBytes(texture)[0x14] != 0; }       // Texture+0x14
    inline int  textureWidth(const void *texture) { return *reinterpret_cast<int *>(textureBytes(texture) + 0x18); }   // Texture+0x18
    inline int  textureHeight(const void *texture) { return *reinterpret_cast<int *>(textureBytes(texture) + 0x1c); }  // Texture+0x1c
    inline void *textureGraphicsData(const void *texture) { return *reinterpret_cast<void **>(textureBytes(texture) + 0x24); }   // Texture+0x24 = Direct3d9_TextureData *
    // Direct3d9_TextureData+8 = the IDirect3DBaseTexture9 (IDirect3DTexture9 or IDirect3DCubeTexture9)
    inline IDirect3DBaseTexture9 *textureD3dTexture(const void *texture)
    { return *reinterpret_cast<IDirect3DBaseTexture9 **>(reinterpret_cast<char *>(textureGraphicsData(texture)) + 8); }
}

#endif
