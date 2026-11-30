// the statically linked D3DX9 surface functions that s207_r.dll uses, rebuilt on plain Direct3D 9
// SurfaceConvert.h
//
// The original plugin links D3DX9 statically and calls it from three places:
//     D3DXLoadSurfaceFromSurface   copyRenderTargetToNonRenderTargetTexture, Direct3d9_TextureData::lock / unlock
//     D3DXSaveSurfaceToFileA       screenShot GSSF_bmp
// This plugin does not load a D3DX dll (d3dx9_43.dll is not installed everywhere, and its conversions are not the ones of the copy the original linked). The two
// functions reproduce the statically linked copy, for exactly the way the plugin calls them: D3DX_FILTER_NONE, no
// palettes, no colour key (loadSurfaceFromSurface) and the BMP file format (saveSurfaceToBmpFile).
//
// Behaviour that matters, all from the original:
//   * the same Direct3D calls in the same order (GetDesc, GetDevice + StretchRect / UpdateSurface fast path, LockRect flags, the temporary system memory
//     texture of the indirect lock, the TestCooperativeLevel check), so a tracing Direct3D 9 sees what it sees from the original;
//   * the pixel conversion goes through a float4 (R, G, B, A) per pixel exactly like D3DX's per-format classes: get = value * (1 / max), put =
//     trunc(value * max + 0.5) in single precision (the half comes from the dither matrix, see SurfaceConvert.cpp) clamped to the channel range, formats without alpha
//     read as alpha 1.0, equal formats are copied byte for byte, block compressed sources (DXT1..5) are decoded with the original's float arithmetic.
// Both functions were compared with the original's statically linked code, over every conversion the plugin can ask for.
#ifndef SWG_CLIENT_GRAPHICS_DIRECT3D9_SURFACECONVERT_H
#define SWG_CLIENT_GRAPHICS_DIRECT3D9_SURFACECONVERT_H

#include <d3d9.h>

namespace Direct3d9
{
    namespace SurfaceCopy
    {
        // D3DXLoadSurfaceFromSurface(destination, NULL, destinationRect, source, NULL, sourceRect, D3DX_FILTER_NONE, 0)
        // Rects may be NULL (the whole surface). Returns S_OK, D3DERR_INVALIDCALL (bad arguments / rectangles), D3DERR_DEVICELOST (a default pool source
        // that cannot be read after the device was lost), E_NOTIMPL for a pixel format whose conversion is not implemented (see SurfaceConvert.cpp), or
        // the failing Direct3D result.
        HRESULT loadSurfaceFromSurface(IDirect3DSurface9 *destination, const RECT *destinationRect, IDirect3DSurface9 *source, const RECT *sourceRect);

        // D3DXSaveSurfaceToFileA(fileName, D3DXIFF_BMP, surface, NULL, rect)
        // Writes the bottom-up Windows bitmap D3DX writes for the surface's own format (A8R8G8B8 / X8R8G8B8: 32 bit, R8G8B8: 24 bit, 16 bit formats with
        // their bit masks); other formats return E_NOTIMPL (the plugin only ever saves A8R8G8B8 / X8R8G8B8 surfaces).
        HRESULT saveSurfaceToBmpFile(const char *fileName, IDirect3DSurface9 *surface, const RECT *rect);

        // ---- the pixel layer, exposed for the tests ----------------------------------------------------------------------------------------------
        struct PixelImage
        {
            unsigned char *bits;        // first pixel of the rectangle (block compressed formats: the first block of the lock rectangle, see originX / originY)
            int format;                 // D3DFORMAT (or FourCC for DXT1..5)
            int rowPitch;               // bytes (block compressed formats: bytes per row of 4x4 blocks)
            int width, height;          // of the rectangle, in pixels
            int originX, originY;       // block compressed formats only: where the rectangle starts inside the (4 aligned) lock rectangle
        };
        bool formatReadable(int d3dFormat);                                    // formats with a reconstructed float4 reader (A8R8G8B8, X8R8G8B8, R8G8B8, A1R5G5B5, A4R4G4B4, A8, DXT1..DXT5)
        bool formatWritable(int d3dFormat);                                    // formats with a float4 writer (the same without DXT1..DXT5: no compressor)
        int bytesPerPixel(int d3dFormat);                                      // 0 for formats without a known layout (block compressed formats too)
        // D3DX's converter chain for FILTER_NONE without dither: equal formats are copied row by row, equal sizes go through a float4 per pixel, and for
        // different sizes the overlap is converted and the rest of the destination is cleared to transparent black.
        HRESULT convertPixels(const PixelImage &source, const PixelImage &destination);
    }
}

#endif
