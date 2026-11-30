// D3DXLoadSurfaceFromSurface (D3DX_FILTER_NONE) and D3DXSaveSurfaceToFileA (BMP) of the D3DX9 copy statically linked into s207_r.dll
// SurfaceConvert.cpp
//
//   * D3DXLoadSurfaceFromSurface: the destination side (lock, convert), locking a surface for D3DX (SurfaceLocker::lock,
//     SurfaceLocker::release), copying a surface into another through LockRect (copyThroughLock)
//   * the converter driver: equal formats (row copy), equal sizes (float4 per pixel), different sizes (overlap + clear), the alpha
//     model conversion of the float4 row (mode 4 -> mode 1 clamps)
//   * the pixel format class factory and the class constructor (addressing: row pitch, rectangle, dither matrix)
//   * the per-format readers / writers of a float4 row: A8R8G8B8, X8R8G8B8, R8G8B8, A1R5G5B5, A4R4G4B4, A8
//   * D3DXSaveSurfaceToFile: the core, picking the file format and encoding, the BMP encoder, the image header for the encoder,
//     opening the file, the buffered write / flush
//   D3DX's DebugSetMute switch around calls that may fail (d3d9 debug runtime only) is not reproduced: it has no effect on a retail runtime.
//
// What is NOT reconstructed (the plugin never asks for it; the functions return E_NOTIMPL and the caller logs UNIMPLEMENTED):
//   * block compressed (DXT1..5) destinations and DXT -> DXT block copies (the sources are decoded below), palettised (P8) and the floating point formats other than
//     A32B32G32R32F in the converter, the FILTER_TRIANGLE / BOX / LINEAR / POINT scalers, dither,
//     error diffusion, colour keys, palettes, volumes, the other file formats of D3DXSaveSurfaceToFile.
#include "SurfaceConvert.h"

#include <climits>
#include <cmath>
#include <cstring>
#include <vector>

namespace
{
    const HRESULT kInvalidCall = static_cast<HRESULT>(0x8876086CL);   // D3DERR_INVALIDCALL  (-0x7789f794)
    const HRESULT kDeviceLost = static_cast<HRESULT>(0x88760868L);    // D3DERR_DEVICELOST   (-0x7789f798)
    const HRESULT kFail = static_cast<HRESULT>(0x80004005L);          // E_FAIL              (-0x7fffbffb)
    const HRESULT kNotImplemented = static_cast<HRESULT>(0x80004001L);   // E_NOTIMPL
    const HRESULT kInvalidData = static_cast<HRESULT>(0x88760B59L);   // D3DXERR_INVALIDDATA (the file could not be created)

    // SurfaceLocker flags (the sixth parameter)
    const unsigned kLockReadOnly = 0x1;
    const unsigned kLockIndirect = 0x10000;        // go through a temporary system memory texture
    const unsigned kLockKnownContainer = 0x20000;  // skip the container query of dynamic surfaces

    const float kOneOver255 = 0.003921569f;        // the constants of the per-format classes (single precision literals in the original)
    const float kOneOver31 = 0.032258064f;
    const float kOneOver15 = 0.06666667f;

    const int kFourCcDxt1 = 0x31545844, kFourCcDxt2 = 0x32545844, kFourCcDxt3 = 0x33545844, kFourCcDxt4 = 0x34545844, kFourCcDxt5 = 0x35545844;
    const int kFourCcYuy2 = 0x32595559, kFourCcGrgb = 0x42475247, kFourCcRgbg = 0x47424752, kFourCcUyvy = 0x59565955;

    // ---------------------------------------------------------------------------------------------------- pixel formats
    int bppOf(int format)
    {
        switch (format)
        {
            case D3DFMT_R8G8B8: return 3;
            case D3DFMT_A8R8G8B8: case D3DFMT_X8R8G8B8: return 4;
            case D3DFMT_A1R5G5B5: case D3DFMT_A4R4G4B4: case D3DFMT_R5G6B5: case D3DFMT_X1R5G5B5: case D3DFMT_X4R4G4B4: return 2;
            case D3DFMT_A8: return 1;
            case D3DFMT_A32B32G32R32F: return 16;
            default: return 0;
        }
    }

    bool isDxt(int format)
    {
        return format == kFourCcDxt1 || format == kFourCcDxt2 || format == kFourCcDxt3 || format == kFourCcDxt4 || format == kFourCcDxt5;
    }

    // the classes of the original that this file reconstructs as float4 readers / writers (the compressed formats only as readers)
    bool writableFormat(int format)
    {
        switch (format)
        {
            case D3DFMT_R8G8B8: case D3DFMT_A8R8G8B8: case D3DFMT_X8R8G8B8: case D3DFMT_A1R5G5B5: case D3DFMT_A4R4G4B4: case D3DFMT_A8:
            case D3DFMT_A32B32G32R32F: return true;
            default: return false;
        }
    }
    bool readableFormat(int format) { return writableFormat(format) || isDxt(format); }

    // The writers of the original run their loop with the x87 rounding control set to "toward zero" (fnstcw / or 0xc00 / fldcw at the start, the saved word is
    // loaded back at the end): value * max, + the dither matrix entry (64 floats, 0.5 each without D3DX_FILTER_DITHER) and the final fistp all truncate. The
    // result is therefore trunc(chop(chop(value * max) + 0.5)), where chop() is the single precision result rounded toward zero -- not a round to nearest, which
    // differs whenever value * max is within a float of a half. An overflow or a NaN gives the integer indefinite value 0x80000000, which the clamp that follows
    // turns into 0.
    float chop(double exact)
    {
        float f = static_cast<float>(exact);
        if (std::fabs(static_cast<double>(f)) > std::fabs(exact))
            f = std::nextafter(f, 0.0f);
        return f;
    }

    int quantize(float value, float maximum)
    {
        const float scaled = chop(static_cast<double>(value) * static_cast<double>(maximum));
        const float shifted = chop(static_cast<double>(scaled) + 0.5);
        if (!(shifted > -2147483649.0f && shifted < 2147483648.0f))
            return INT_MIN;
        return static_cast<int>(shifted);
    }

    int clampTo(int v, int maximum) { return v <= 0 ? 0 : (v >= maximum ? maximum : v); }

    // reader: one row of `width` pixels -> float4 (R, G, B, A) per pixel
    void readRow(int format, const unsigned char *row, int width, float *out)
    {
        for (int x = 0; x < width; ++x, out += 4)
        {
            switch (format)
            {
                case D3DFMT_A8R8G8B8:
                {
                    const unsigned char *p = row + x * 4;
                    out[0] = static_cast<float>(p[2]) * kOneOver255;
                    out[1] = static_cast<float>(p[1]) * kOneOver255;
                    out[2] = static_cast<float>(p[0]) * kOneOver255;
                    out[3] = static_cast<float>(p[3]) * kOneOver255;
                    break;
                }
                case D3DFMT_X8R8G8B8:                                   // no alpha reads as 1.0
                {
                    const unsigned char *p = row + x * 4;
                    out[0] = static_cast<float>(p[2]) * kOneOver255;
                    out[1] = static_cast<float>(p[1]) * kOneOver255;
                    out[2] = static_cast<float>(p[0]) * kOneOver255;
                    out[3] = 1.0f;
                    break;
                }
                case D3DFMT_R8G8B8:
                {
                    const unsigned char *p = row + x * 3;
                    out[0] = static_cast<float>(p[2]) * kOneOver255;
                    out[1] = static_cast<float>(p[1]) * kOneOver255;
                    out[2] = static_cast<float>(p[0]) * kOneOver255;
                    out[3] = 1.0f;
                    break;
                }
                case D3DFMT_A1R5G5B5:
                {
                    unsigned short v;
                    std::memcpy(&v, row + x * 2, 2);
                    out[0] = static_cast<float>((v & 0x7c00) >> 10) * kOneOver31;
                    out[1] = static_cast<float>((v & 0x3e0) >> 5) * kOneOver31;
                    out[2] = static_cast<float>(v & 0x1f) * kOneOver31;
                    out[3] = static_cast<float>(v >> 15);
                    break;
                }
                case D3DFMT_A4R4G4B4:
                {
                    unsigned short v;
                    std::memcpy(&v, row + x * 2, 2);
                    out[0] = static_cast<float>((v >> 8) & 0xf) * kOneOver15;
                    out[1] = static_cast<float>((v >> 4) & 0xf) * kOneOver15;
                    out[2] = static_cast<float>(v & 0xf) * kOneOver15;
                    out[3] = static_cast<float>(v >> 12) * kOneOver15;
                    break;
                }
                case D3DFMT_A8:
                    out[0] = out[1] = out[2] = 0.0f;
                    out[3] = static_cast<float>(row[x]) * kOneOver255;
                    break;
                case D3DFMT_A32B32G32R32F:                              // the four floats as they are
                    std::memcpy(out, row + x * 16, 16);
                    break;
                default:
                    out[0] = out[1] = out[2] = out[3] = 0.0f;
                    break;
            }
        }
    }

    bool isFloat(int format) { return format == D3DFMT_A32B32G32R32F; }

    // destination mode 1, source mode 4: the writers of the integer formats clamp a floating point source to 0..1 first. The original's
    // x87 compare sends an unordered result the same way as "greater", so a NaN becomes 1.0.
    void clampToUnit(float *pixels, int count)
    {
        for (int i = 0; i < count * 4; ++i)
        {
            const float v = pixels[i];
            pixels[i] = v < 0.0f ? 0.0f : (v < 1.0f ? v : 1.0f);
        }
    }

    // ---- block compressed sources. D3DX decodes DXT1..DXT5 blocks into float4 with its own arithmetic (single precision, the x87 runs in 24 bit mode under Direct3D):
    //   expanding a 5:6:5 colour, the colour block (DXT1), DXT3 (explicit 4 bit alpha), DXT5 (interpolated alpha),
    //   DXT2 / DXT4 = DXT3 / DXT5 + un-premultiply, and the row reader (decodes a row of 4x4 blocks, serves the 4 rows)
    const float kOneOver63 = 0.015873017f;

    int dxtBlockBytes(int format) { return format == kFourCcDxt1 ? 8 : 16; }

    void expand565(unsigned v, float *out)
    {
        out[0] = static_cast<float>((v >> 11) & 0x1f) * kOneOver31;
        out[1] = static_cast<float>((v >> 5) & 0x3f) * kOneOver63;
        out[2] = static_cast<float>(v & 0x1f) * kOneOver31;
        out[3] = 1.0f;
    }

    // out: 16 pixels of R, G, B, A in the order of the block (row by row)
    void decodeColorBlock(const unsigned char *block, float *out)
    {
        float c[4][4];
        const unsigned w0 = block[0] | (block[1] << 8), w1 = block[2] | (block[3] << 8);
        expand565(w0, c[0]);
        expand565(w1, c[1]);
        if (w1 < w0)                                                    // four colours: the two thirds
        {
            for (int k = 0; k < 4; ++k)
            {
                const float d = c[1][k] - c[0][k];
                c[2][k] = d * 0.33333334f + c[0][k];
                c[3][k] = d * 0.6666667f + c[0][k];
            }
        }
        else                                                            // three colours and transparent black
        {
            for (int k = 0; k < 4; ++k)
            {
                c[2][k] = (c[1][k] - c[0][k]) * 0.5f + c[0][k];
                c[3][k] = 0.0f;
            }
        }
        unsigned bits = static_cast<unsigned>(block[4]) | (static_cast<unsigned>(block[5]) << 8) | (static_cast<unsigned>(block[6]) << 16) | (static_cast<unsigned>(block[7]) << 24);
        for (int i = 0; i < 16; ++i, bits >>= 2, out += 4)
            std::memcpy(out, c[bits & 3], sizeof(float) * 4);
    }

    void decodeDxt3Block(const unsigned char *block, float *out)
    {
        decodeColorBlock(block + 8, out);
        for (int i = 0; i < 16; ++i)
            out[i * 4 + 3] = static_cast<float>((block[i >> 1] >> ((i & 1) * 4)) & 0xf) * kOneOver15;
    }

    void decodeDxt5Block(const unsigned char *block, float *out)
    {
        decodeColorBlock(block + 8, out);
        float a[8];
        a[0] = static_cast<float>(block[0]) * kOneOver255;
        a[1] = static_cast<float>(block[1]) * kOneOver255;
        if (block[1] < block[0])                                        // eight alpha values
        {
            for (unsigned i = 1; i < 7; ++i)
            {
                const float weightOfSecond = static_cast<float>(i), weightOfFirst = static_cast<float>(7 - i);
                a[i + 1] = (weightOfSecond * a[1] + weightOfFirst * a[0]) * 0.14285715f;
            }
        }
        else                                                            // six alpha values, then 0 and 1
        {
            for (unsigned i = 1; i < 5; ++i)
            {
                const float weightOfSecond = static_cast<float>(i), weightOfFirst = static_cast<float>(5 - i);
                a[i + 1] = (weightOfSecond * a[1] + weightOfFirst * a[0]) * 0.2f;
            }
            a[6] = 0.0f;
            a[7] = 1.0f;
        }
        const unsigned first = static_cast<unsigned>(block[2]) | (static_cast<unsigned>(block[3]) << 8) | (static_cast<unsigned>(block[4]) << 16);
        const unsigned second = static_cast<unsigned>(block[5]) | (static_cast<unsigned>(block[6]) << 8) | (static_cast<unsigned>(block[7]) << 16);
        for (int i = 0; i < 8; ++i)
        {
            out[i * 4 + 3] = a[(first >> (3 * i)) & 7];
            out[(8 + i) * 4 + 3] = a[(second >> (3 * i)) & 7];
        }
    }

    // colours were stored premultiplied by alpha (DXT2 / DXT4)
    void unpremultiply(float *pixels)
    {
        for (int i = 0; i < 16; ++i, pixels += 4)
        {
            const float alpha = pixels[3];
            if (alpha == 0.0f)
            {
                pixels[0] = pixels[1] = pixels[2] = 0.0f;
            }
            else if (alpha < 1.0f)
            {
                const float inverse = 1.0f / alpha;
                for (int k = 0; k < 3; ++k)
                    pixels[k] = alpha <= pixels[k] ? 1.0f : inverse * pixels[k];
            }
        }
    }

    void decodeBlock(int format, const unsigned char *block, float *out)
    {
        switch (format)
        {
            case kFourCcDxt1: decodeColorBlock(block, out); break;
            case kFourCcDxt2: decodeDxt3Block(block, out); unpremultiply(out); break;
            case kFourCcDxt3: decodeDxt3Block(block, out); break;
            case kFourCcDxt4: decodeDxt5Block(block, out); unpremultiply(out); break;
            default: decodeDxt5Block(block, out); break;
        }
    }

    // ---- the row reader of an image: plain formats read the row directly, DXT decodes the row of blocks and keeps it for the four rows it contains
    class RowReader
    {
    public:
        explicit RowReader(const Direct3d9::SurfaceCopy::PixelImage &image) : m_image(image), m_cachedBlockRow(-1) {}
        void read(int y, float *out)
        {
            if (!isDxt(m_image.format))
            {
                readRow(m_image.format, m_image.bits + static_cast<ptrdiff_t>(y) * m_image.rowPitch, m_image.width, out);
                return;
            }
            const int blockBytes = dxtBlockBytes(m_image.format);
            const int top = m_image.originY + y;
            const int alignedLeft = m_image.originX & ~3;
            const int blocks = (((m_image.originX + m_image.width + 3) & ~3) - alignedLeft) >> 2;
            if ((top >> 2) != m_cachedBlockRow)
            {
                m_cache.assign(static_cast<size_t>(blocks) * 16u * 4u, 0.0f);
                const unsigned char *block = m_image.bits + static_cast<ptrdiff_t>(top >> 2) * m_image.rowPitch + static_cast<ptrdiff_t>(alignedLeft >> 2) * blockBytes;
                for (int b = 0; b < blocks; ++b, block += blockBytes)
                    decodeBlock(m_image.format, block, &m_cache[static_cast<size_t>(b) * 16u * 4u]);
                m_cachedBlockRow = top >> 2;
            }
            const int rowInBlock = top & 3;
            for (int x = m_image.originX - alignedLeft; x < m_image.originX - alignedLeft + m_image.width; ++x, out += 4)
                std::memcpy(out, &m_cache[(static_cast<size_t>(x >> 2) * 16u + static_cast<size_t>(rowInBlock) * 4u + static_cast<size_t>(x & 3)) * 4u], sizeof(float) * 4);
        }
    private:
        Direct3d9::SurfaceCopy::PixelImage m_image;
        int m_cachedBlockRow;
        std::vector<float> m_cache;
    };

    // writer: float4 (R, G, B, A) row -> pixels. No dither (without D3DX_FILTER_DITHER the writers read the first half of the matrix, 0.5 in every
    // entry, which quantize() adds), no error diffusion.
    // The original multiplies in single precision (the Direct3D device keeps the x87 in 24 bit mode): value * max is rounded to float before the FPU "ROUND".
    void writeRow(int format, unsigned char *row, int width, const float *in)
    {
        for (int x = 0; x < width; ++x, in += 4)
        {
            const float r = in[0], g = in[1], b = in[2], a = in[3];
            switch (format)
            {
                case D3DFMT_A8R8G8B8:
                {
                    unsigned char *p = row + x * 4;
                    p[2] = static_cast<unsigned char>(clampTo(quantize(r, 255.0f), 255));
                    p[1] = static_cast<unsigned char>(clampTo(quantize(g, 255.0f), 255));
                    p[0] = static_cast<unsigned char>(clampTo(quantize(b, 255.0f), 255));
                    p[3] = static_cast<unsigned char>(clampTo(quantize(a, 255.0f), 255));
                    break;
                }
                case D3DFMT_X8R8G8B8:                                   // the X byte is written as zero
                {
                    unsigned char *p = row + x * 4;
                    p[2] = static_cast<unsigned char>(clampTo(quantize(r, 255.0f), 255));
                    p[1] = static_cast<unsigned char>(clampTo(quantize(g, 255.0f), 255));
                    p[0] = static_cast<unsigned char>(clampTo(quantize(b, 255.0f), 255));
                    p[3] = 0;
                    break;
                }
                case D3DFMT_R8G8B8:
                {
                    unsigned char *p = row + x * 3;
                    p[2] = static_cast<unsigned char>(clampTo(quantize(r, 255.0f), 255));
                    p[1] = static_cast<unsigned char>(clampTo(quantize(g, 255.0f), 255));
                    p[0] = static_cast<unsigned char>(clampTo(quantize(b, 255.0f), 255));
                    break;
                }
                case D3DFMT_A1R5G5B5:
                {
                    const int ir = clampTo(quantize(r, 31.0f), 31), ig = clampTo(quantize(g, 31.0f), 31), ib = clampTo(quantize(b, 31.0f), 31);
                    const int ia = clampTo(quantize(a, 1.0f), 1);
                    const unsigned short v = static_cast<unsigned short>((((ia << 5 | ir) << 5 | ig) << 5) | ib);
                    std::memcpy(row + x * 2, &v, 2);
                    break;
                }
                case D3DFMT_A4R4G4B4:
                {
                    const int ir = clampTo(quantize(r, 15.0f), 15), ig = clampTo(quantize(g, 15.0f), 15), ib = clampTo(quantize(b, 15.0f), 15);
                    const int ia = clampTo(quantize(a, 15.0f), 15);
                    const unsigned short v = static_cast<unsigned short>((((ia << 4 | ir) << 4 | ig) << 4) | ib);
                    std::memcpy(row + x * 2, &v, 2);
                    break;
                }
                case D3DFMT_A8:
                    row[x] = static_cast<unsigned char>(clampTo(quantize(a, 255.0f), 255));
                    break;
                case D3DFMT_A32B32G32R32F:
                    std::memcpy(row + x * 16, in, 16);
                    break;
                default:
                    break;
            }
        }
    }

    // a locked surface rectangle (the descriptor the surface locker fills)
    struct LockedImage
    {
        unsigned char *bits;        // out[0]: the first pixel of the (block aligned) lock rectangle
        int format;                 // out[1]
        int pitch;                  // out[2]
        int width, height;          // out[6], out[7]: the whole surface
        int left, top, right, bottom;   // out[10..13]: the requested rectangle, relative to `bits`
    };

    // copy every row of `source` into `destination` through LockRect (the shorter of the two pitches)
    HRESULT copyThroughLock(IDirect3DSurface9 *source, IDirect3DSurface9 *destination)
    {
        D3DSURFACE_DESC desc;
        source->GetDesc(&desc);
        D3DLOCKED_RECT lockedSource, lockedDestination;
        HRESULT hr = source->LockRect(&lockedSource, nullptr, 0);
        if (FAILED(hr))
            return hr;
        hr = destination->LockRect(&lockedDestination, nullptr, 0);
        if (SUCCEEDED(hr))
        {
            unsigned rows = desc.Height;
            if (desc.Format == kFourCcDxt1 || desc.Format == kFourCcDxt2 || desc.Format == kFourCcDxt3 || desc.Format == kFourCcDxt4 || desc.Format == kFourCcDxt5)
                rows = (rows + 3) >> 2;
            const int bytes = lockedSource.Pitch < lockedDestination.Pitch ? lockedSource.Pitch : lockedDestination.Pitch;
            const unsigned char *from = static_cast<const unsigned char *>(lockedSource.pBits);
            unsigned char *to = static_cast<unsigned char *>(lockedDestination.pBits);
            for (unsigned row = 0; row < rows; ++row)
            {
                std::memcpy(to, from, static_cast<size_t>(bytes));
                from += lockedSource.Pitch;
                to += lockedDestination.Pitch;
            }
            hr = S_OK;
            destination->UnlockRect();
        }
        source->UnlockRect();
        return hr;
    }

    // the D3DX surface locker: LockRect with D3DX's flags and rectangle alignment, and when the surface cannot be locked
    // (render targets, default pool) a temporary system memory texture that is filled from the surface first and written back on release
    class SurfaceLocker
    {
    public:
        SurfaceLocker() : m_flags(0), m_surface(nullptr), m_temporary(nullptr), m_texture(nullptr), m_device(nullptr) {}
        ~SurfaceLocker() { release(); }
        SurfaceLocker(const SurfaceLocker &) = delete;
        SurfaceLocker &operator=(const SurfaceLocker &) = delete;

        HRESULT lock(LockedImage &out, IDirect3DSurface9 *surface, const RECT *rect, unsigned flags)
        {
            release();
            D3DSURFACE_DESC desc;
            surface->GetDesc(&desc);
            const unsigned width = desc.Width, height = desc.Height;
            int left, top, right, bottom;
            bool partial;
            bool freshWrite;                                            // the whole surface is overwritten, its old contents are not needed
            if (!rect)
            {
                left = top = 0;
                right = static_cast<int>(width);
                bottom = static_cast<int>(height);
                partial = false;
                freshWrite = (flags & kLockReadOnly) == 0;
            }
            else
            {
                left = rect->left; top = rect->top; right = rect->right; bottom = rect->bottom;
                if (left < 0 || width < static_cast<unsigned>(right) || right < left || top < 0 || height < static_cast<unsigned>(bottom) || bottom < top)
                    return kInvalidCall;
                partial = !(left == 0 && static_cast<unsigned>(right) == width && top == 0 && static_cast<unsigned>(bottom) == height);
                freshWrite = !((flags & kLockReadOnly) != 0 || partial);
            }
            const bool indirect = (flags & kLockIndirect) != 0;
            const int format = static_cast<int>(desc.Format);
            IDirect3DSurface9 *target = surface;
            if (indirect)
            {
                unsigned extraLevels = 0;
                if (isBlockCompressed(format))
                {
                    unsigned bits = height | width;
                    while ((bits & 3) != 0)
                    {
                        ++extraLevels;
                        bits = (height | width) << (extraLevels & 0x1f);
                    }
                }
                surface->GetDevice(&m_device);
                if (!m_device)
                    return kFail;
                const D3DPOOL pool = desc.Pool == D3DPOOL_SCRATCH ? D3DPOOL_SCRATCH : D3DPOOL_SYSTEMMEM;
                HRESULT hr = m_device->CreateTexture(width << extraLevels, height << extraLevels, extraLevels + 1, 0, desc.Format, pool, &m_texture, nullptr);
                if (SUCCEEDED(hr))
                    hr = m_texture->GetSurfaceLevel(extraLevels, &m_temporary);
                if (FAILED(hr))
                    return abandon(hr);
                if (!freshWrite)
                {
                    hr = copyThroughLock(surface, m_temporary);
                    if (FAILED(hr))
                    {
                        bool recovered = false;
                        IDirect3DSurface9 *renderTarget = nullptr;
                        if (extraLevels == 0)
                        {
                            hr = m_device->CreateRenderTarget(width, height, desc.Format, D3DMULTISAMPLE_NONE, 0, TRUE, &renderTarget, nullptr);
                            if (SUCCEEDED(hr))
                            {
                                hr = m_device->StretchRect(surface, nullptr, renderTarget, nullptr, D3DTEXF_NONE);
                                if (FAILED(hr))
                                    renderTarget->Release();
                                else
                                {
                                    hr = copyThroughLock(renderTarget, m_temporary);
                                    renderTarget->Release();
                                    recovered = SUCCEEDED(hr);
                                }
                            }
                        }
                        if (!recovered)
                            return abandon(hr);
                    }
                }
                target = m_temporary;
            }

            DWORD lockFlags = ((flags & kLockReadOnly) | 0x80) << 4;    // D3DLOCK_NOSYSLOCK, plus D3DLOCK_READONLY
            bool align = true;
            if (freshWrite && !indirect && (desc.Usage & D3DUSAGE_DYNAMIC) != 0)
            {
                if ((flags & kLockKnownContainer) == 0)
                {
                    IDirect3DTexture9 *container = nullptr;
                    if (SUCCEEDED(surface->GetContainer(IID_IDirect3DTexture9, reinterpret_cast<void **>(&container))) && container)
                    {
                        if (container->GetLevelCount() == 1)
                        {
                            lockFlags |= D3DLOCK_DISCARD;
                            partial = false;
                        }
                        container->Release();
                    }
                }
                else
                {
                    lockFlags |= D3DLOCK_DISCARD;
                    partial = false;
                    align = false;
                }
            }
            RECT aligned = { left, top, right, bottom };
            if (align && partial)
            {
                if (isBlockCompressed(format))
                {
                    aligned.right = static_cast<LONG>((right + 3) & ~3);
                    aligned.left = left & ~3;
                    aligned.top = top & ~3;
                    aligned.bottom = (bottom + 3) & ~3;
                    if (width < static_cast<unsigned>(aligned.right)) aligned.right = static_cast<LONG>(width);
                    if (height < static_cast<unsigned>(aligned.bottom)) aligned.bottom = static_cast<LONG>(height);
                    partial = !(aligned.left == 0 && static_cast<unsigned>(aligned.right) == width && aligned.top == 0 && static_cast<unsigned>(aligned.bottom) == height);
                }
                else if (format == kFourCcYuy2 || format == kFourCcGrgb || format == kFourCcRgbg || format == kFourCcUyvy)
                {
                    aligned.left = left & ~1;
                    aligned.right = static_cast<LONG>((right + 1) & ~1);
                    aligned.top = top;
                    aligned.bottom = bottom;
                    if (width < static_cast<unsigned>(aligned.right)) aligned.right = static_cast<LONG>(width);
                    partial = !(aligned.left == 0 && static_cast<unsigned>(aligned.right) == width && aligned.top == 0 && static_cast<unsigned>(aligned.bottom) == height);
                }
            }
            D3DLOCKED_RECT locked;
            const HRESULT hr = target->LockRect(&locked, partial ? &aligned : nullptr, lockFlags);
            if (FAILED(hr))
            {
                if (indirect)
                    return hr;
                return lock(out, surface, rect, flags | kLockIndirect);   // retry through the temporary texture
            }
            if (partial)
            {
                left -= aligned.left; right -= aligned.left;
                top -= aligned.top; bottom -= aligned.top;
            }
            out.bits = static_cast<unsigned char *>(locked.pBits);
            out.format = format;
            out.pitch = locked.Pitch;
            out.width = static_cast<int>(width);
            out.height = static_cast<int>(height);
            out.left = left; out.top = top; out.right = right; out.bottom = bottom;
            m_flags = flags;
            m_surface = surface;
            surface->AddRef();
            return S_OK;
        }

        void release()
        {
            IDirect3DSurface9 *locked = m_temporary ? m_temporary : m_surface;
            if (locked)
                locked->UnlockRect();
            if (m_surface && m_temporary && m_device && (m_flags & kLockReadOnly) == 0)
            {
                const HRESULT hr = m_device->UpdateSurface(m_temporary, nullptr, m_surface, nullptr);
                if (FAILED(hr))
                    copyThroughLock(m_temporary, m_surface);
            }
            if (m_temporary)
            {
                m_temporary->Release();
                m_temporary = nullptr;
            }
            if (m_texture)
            {
                m_texture->Release();
                m_texture = nullptr;
            }
            if (m_device)
            {
                m_device->Release();
                m_device = nullptr;
            }
            if (m_surface)
            {
                m_surface->Release();
                m_surface = nullptr;
            }
        }

    private:
        static bool isBlockCompressed(int format)
        {
            return format == kFourCcDxt1 || format == kFourCcDxt2 || format == kFourCcDxt3 || format == kFourCcDxt4 || format == kFourCcDxt5;
        }
        // the failure exits of the indirect set up: release the temporary surface, the texture and the device, keep the error
        HRESULT abandon(HRESULT hr)
        {
            if (m_temporary)
            {
                m_temporary->Release();
                m_temporary = nullptr;
            }
            if (m_texture)
            {
                m_texture->Release();
                m_texture = nullptr;
            }
            if (m_device)
            {
                m_device->Release();
                m_device = nullptr;
            }
            return hr;
        }

        unsigned m_flags;                       // +0
        IDirect3DSurface9 *m_surface;           // +4  (the surface that was locked; AddRef'd once the lock succeeded)
        IDirect3DSurface9 *m_temporary;         // +8  (level of m_texture, in the indirect mode)
        IDirect3DTexture9 *m_texture;           // +0xc
        IDirect3DDevice9 *m_device;             // +0x10
    };

    Direct3d9::SurfaceCopy::PixelImage pixelsOf(const LockedImage &image)
    {
        Direct3d9::SurfaceCopy::PixelImage p;
        p.format = image.format;
        p.rowPitch = image.pitch;
        p.width = image.right - image.left;
        p.height = image.bottom - image.top;
        if (isDxt(image.format))                    // block compressed: the reader works from the (4 aligned) lock origin (the original keeps the rectangle apart)
        {
            p.bits = image.bits;
            p.originX = image.left;
            p.originY = image.top;
        }
        else                                        // folds the rectangle's origin into the base pointer
        {
            p.bits = image.bits + image.left * bppOf(image.format) + static_cast<ptrdiff_t>(image.top) * image.pitch;
            p.originX = p.originY = 0;
        }
        return p;
    }
}

namespace Direct3d9
{
    namespace SurfaceCopy
    {
        bool formatReadable(int d3dFormat) { return readableFormat(d3dFormat); }
        bool formatWritable(int d3dFormat) { return writableFormat(d3dFormat); }
        int bytesPerPixel(int d3dFormat) { return bppOf(d3dFormat); }

        // the converter driver with FILTER_NONE (mode 1), no dither: the chain equal formats -> equal sizes -> different sizes
        HRESULT convertPixels(const PixelImage &source, const PixelImage &destination)
        {
            if (!readableFormat(source.format) || !writableFormat(destination.format))
                return kNotImplemented;                                  // the original's class factory has a class for them; ours does not
            // equal formats and sizes -> copy the rows as they are (no float4 round trip: the X byte and the alpha survive)
            if (source.format == destination.format && source.width == destination.width && source.height == destination.height)
            {
                for (int y = 0; y < source.height; ++y)
                    std::memcpy(destination.bits + static_cast<ptrdiff_t>(y) * destination.rowPitch, source.bits + static_cast<ptrdiff_t>(y) * source.rowPitch,
                                static_cast<size_t>(source.width) * static_cast<size_t>(bppOf(source.format)));
                return S_OK;
            }
            const int widest = source.width > destination.width ? source.width : destination.width;
            std::vector<float> row(static_cast<size_t>(widest) * 4u + 4u, 0.0f);
            RowReader reader(source);
            // equal sizes -> every row through float4
            if (source.width == destination.width && source.height == destination.height)
            {
                for (int y = 0; y < source.height; ++y)
                {
                    reader.read(y, row.data());
                    if (isFloat(source.format) && !isFloat(destination.format))
                        clampToUnit(row.data(), source.width);
                    writeRow(destination.format, destination.bits + static_cast<ptrdiff_t>(y) * destination.rowPitch, destination.width, row.data());
                }
                return S_OK;
            }
            // different sizes -> the overlap is converted, the columns the source does not have are written as zero (the row buffer is cleared
            // once and the reader fills only the source's width), the rows below the source are written as zero
            const int commonHeight = source.height < destination.height ? source.height : destination.height;
            for (int y = 0; y < commonHeight; ++y)
            {
                reader.read(y, row.data());
                if (isFloat(source.format) && !isFloat(destination.format))
                    clampToUnit(row.data(), source.width);
                writeRow(destination.format, destination.bits + static_cast<ptrdiff_t>(y) * destination.rowPitch, destination.width, row.data());
            }
            std::vector<float> zeros(static_cast<size_t>(destination.width) * 4u + 4u, 0.0f);
            for (int y = commonHeight; y < destination.height; ++y)
                writeRow(destination.format, destination.bits + static_cast<ptrdiff_t>(y) * destination.rowPitch, destination.width, zeros.data());
            return S_OK;
        }

        HRESULT loadSurfaceFromSurface(IDirect3DSurface9 *destination, const RECT *destinationRect, IDirect3DSurface9 *source, const RECT *sourceRect)
        {
            if (!destination || !source)
                return kInvalidCall;
            D3DSURFACE_DESC destinationDesc, sourceDesc;
            destination->GetDesc(&destinationDesc);
            source->GetDesc(&sourceDesc);

            // the fast path: same size rectangles between surfaces the device can copy by itself
            RECT d = { 0, 0, static_cast<LONG>(destinationDesc.Width), static_cast<LONG>(destinationDesc.Height) };
            RECT s = { 0, 0, static_cast<LONG>(sourceDesc.Width), static_cast<LONG>(sourceDesc.Height) };
            if (destinationRect) d = *destinationRect;
            if (sourceRect) s = *sourceRect;
            if (static_cast<unsigned>(d.right - d.left) == static_cast<unsigned>(s.right - s.left) && static_cast<unsigned>(d.bottom - d.top) == static_cast<unsigned>(s.bottom - s.top))
            {
                IDirect3DDevice9 *device = nullptr;
                source->GetDevice(&device);
                HRESULT hr = kFail;
                if (device)
                {
                    if (destinationDesc.Pool == D3DPOOL_DEFAULT)
                    {
                        if (sourceDesc.Pool == D3DPOOL_DEFAULT)
                            hr = device->StretchRect(source, &s, destination, &d, D3DTEXF_NONE);
                        else if (sourceDesc.Pool == D3DPOOL_SYSTEMMEM)
                            hr = device->UpdateSurface(source, &s, destination, reinterpret_cast<const POINT *>(&d));
                    }
                    device->Release();
                }
                if (SUCCEEDED(hr))
                    return S_OK;
            }

            // the lock, convert, unlock path
            SurfaceLocker sourceLock;
            LockedImage sourceImage;
            HRESULT hr = sourceLock.lock(sourceImage, source, sourceRect, source == destination ? (kLockReadOnly | kLockIndirect) : kLockReadOnly);
            if (FAILED(hr))
                return hr;
            {
                SurfaceLocker destinationLock;
                LockedImage destinationImage;
                hr = destinationLock.lock(destinationImage, destination, destinationRect, 0);
                if (SUCCEEDED(hr))
                    hr = convertPixels(pixelsOf(sourceImage), pixelsOf(destinationImage));
            }
            if (FAILED(hr))
                return hr;
            if (sourceDesc.Pool == D3DPOOL_DEFAULT && destinationDesc.Pool != D3DPOOL_DEFAULT)
            {
                IDirect3DDevice9 *device = nullptr;
                source->GetDevice(&device);
                if (device)
                {
                    const HRESULT cooperative = device->TestCooperativeLevel();
                    device->Release();
                    if (cooperative != 0)
                        return kDeviceLost;
                }
            }
            return S_OK;
        }

        // ---------------------------------------------------------------------------------------------------------------------------- BMP
        namespace
        {
            struct BmpLayout
            {
                unsigned headerSize;            // BITMAPINFOHEADER 0x28, +3 masks 0x34, +4 masks 0x38
                unsigned bitCount;
                unsigned compression;           // BI_RGB 0, BI_BITFIELDS 3
                unsigned masks[4];              // R, G, B, A
            };

            bool bmpLayoutOf(int format, BmpLayout &layout)
            {
                std::memset(&layout, 0, sizeof(layout));
                switch (format)                                             // the switch of the BMP encoder
                {
                    case D3DFMT_R8G8B8: layout.headerSize = 40; layout.bitCount = 24; return true;
                    case D3DFMT_A8R8G8B8: case D3DFMT_X8R8G8B8: layout.headerSize = 40; layout.bitCount = 32; return true;
                    case D3DFMT_X1R5G5B5: layout.headerSize = 40; layout.bitCount = 16; return true;
                    case D3DFMT_R5G6B5:
                        layout.headerSize = 52; layout.compression = 3; layout.bitCount = 16;
                        layout.masks[0] = 0xf800; layout.masks[1] = 0x7e0; layout.masks[2] = 0x1f;
                        return true;
                    case D3DFMT_A1R5G5B5:
                        layout.headerSize = 56; layout.compression = 3; layout.bitCount = 16;
                        layout.masks[0] = 0x7c00; layout.masks[1] = 0x3e0; layout.masks[2] = 0x1f; layout.masks[3] = 0x8000;
                        return true;
                    case D3DFMT_A4R4G4B4:
                        layout.headerSize = 56; layout.compression = 3; layout.bitCount = 16;
                        layout.masks[0] = 0xf00; layout.masks[1] = 0xf0; layout.masks[2] = 0xf; layout.masks[3] = 0xf000;
                        return true;
                    case D3DFMT_X4R4G4B4:
                        layout.headerSize = 52; layout.compression = 3; layout.bitCount = 16;
                        layout.masks[0] = 0xf00; layout.masks[1] = 0xf0; layout.masks[2] = 0xf;
                        return true;
                    default:
                        return false;
                }
            }

            void put32(std::vector<unsigned char> &out, unsigned v) { for (int i = 0; i < 4; ++i) out.push_back(static_cast<unsigned char>(v >> (8 * i))); }
            void put16(std::vector<unsigned char> &out, unsigned v) { out.push_back(static_cast<unsigned char>(v)); out.push_back(static_cast<unsigned char>(v >> 8)); }
        }

        HRESULT saveSurfaceToBmpFile(const char *fileName, IDirect3DSurface9 *surface, const RECT *rect)
        {
            if (!fileName || !surface)
                return kInvalidCall;
            SurfaceLocker locker;
            LockedImage image;
            HRESULT hr = locker.lock(image, surface, rect, kLockReadOnly);
            if (FAILED(hr))
                return hr;
            BmpLayout layout;
            if (!bmpLayoutOf(image.format, layout))
                return kNotImplemented;                                      // D3DX converts to the closest format of its table first; not reconstructed

            const int width = image.right - image.left, height = image.bottom - image.top;
            const unsigned bytesPerPixel = layout.bitCount >> 3;
            const unsigned rowBytes = static_cast<unsigned>(width) * bytesPerPixel;
            const unsigned rowStride = (rowBytes + 3) & ~3u;
            unsigned fileSize = static_cast<unsigned>(height) * rowStride + layout.headerSize + 14u;  // no palette in the formats supported here
            const unsigned trailing = ((fileSize + 3) & ~3u) - fileSize;
            fileSize += trailing;

            std::vector<unsigned char> file;
            file.reserve(fileSize);
            put16(file, 0x4d42);                                                                     // 'BM'
            put32(file, fileSize);
            put16(file, 0); put16(file, 0);
            put32(file, layout.headerSize + 14u);                                                    // bfOffBits
            put32(file, layout.headerSize);                                                          // BITMAPINFOHEADER (+ masks), written up to headerSize bytes
            put32(file, static_cast<unsigned>(width));
            put32(file, static_cast<unsigned>(height));
            put16(file, 1);
            put16(file, layout.bitCount);
            put32(file, layout.compression);
            put32(file, 0);                                                                          // biSizeImage
            put32(file, 2834); put32(file, 2834);                                                    // 72 dpi
            put32(file, 0); put32(file, 0);                                                          // biClrUsed, biClrImportant
            put32(file, layout.masks[0]); put32(file, layout.masks[1]); put32(file, layout.masks[2]); put32(file, layout.masks[3]);
            file.resize(14u + layout.headerSize);
            const unsigned char *base = image.bits + image.left * static_cast<int>(bytesPerPixel) + static_cast<ptrdiff_t>(image.top) * image.pitch;
            for (int y = height - 1; y >= 0; --y)
            {
                const unsigned char *row = base + static_cast<ptrdiff_t>(y) * image.pitch;
                file.insert(file.end(), row, row + rowBytes);
                file.insert(file.end(), rowStride - rowBytes, static_cast<unsigned char>(0));
            }
            file.insert(file.end(), trailing, static_cast<unsigned char>(0));

            HRESULT result = S_OK;
            HANDLE handle = CreateFileA(fileName, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
            if (handle == INVALID_HANDLE_VALUE)
                result = kInvalidData;
            else
            {
                size_t done = 0;
                while (done < file.size() && SUCCEEDED(result))
                {
                    DWORD written = 0;
                    const DWORD chunk = static_cast<DWORD>(file.size() - done > 0x10000 ? 0x10000 : file.size() - done);   // the original flushes 64 KiB at a time
                    if (!WriteFile(handle, file.data() + done, chunk, &written, nullptr))
                        result = kFail;
                    done += chunk;
                }
                CloseHandle(handle);
            }
            if (FAILED(result))
                return result;

            D3DSURFACE_DESC desc;
            surface->GetDesc(&desc);
            if (desc.Pool == D3DPOOL_DEFAULT)
            {
                IDirect3DDevice9 *device = nullptr;
                surface->GetDevice(&device);
                if (device)
                {
                    const HRESULT cooperative = device->TestCooperativeLevel();
                    device->Release();
                    if (cooperative != 0)
                        return kDeviceLost;
                }
            }
            return S_OK;
        }
    }
}
