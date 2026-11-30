// ImageManipulation.cpp -- see ImageManipulation.h.
#include "ImageManipulation.h"

#include "ExitChain.h"
#include "Fatal.h"
#include "Image.h"

#include <cstdint>

namespace
{
    bool ms_installed;
    ImageManipulation::MipmapFunction ms_mipmap;

    // The six per-format function families differ only in the number of bytes per pixel (3 or 4); every channel is treated alike.
    // box 2x2
    template <int N>
    void boxHalfBoth(const Image &source, Image &dest)
    {
        const uint8_t *src = source.lockReadOnly();
        const int destWidth = dest.getWidth();
        const int srcStride = source.getStride();
        int rows = dest.getHeight();
        uint8_t *dst = dest.lock();
        const int destStride = dest.getStride();
        for (; rows > 0; --rows)
        {
            if (destWidth > 0)
            {
                const uint8_t *s = src;
                uint8_t *d = dst;
                for (int x = destWidth; x != 0; --x)
                {
                    for (int c = 0; c < N; ++c)
                        d[c] = static_cast<uint8_t>((s[c] >> 2) + (s[N + c] >> 2));
                    s += 2 * N;
                    d += N;
                }
            }
            if (destWidth > 0)
            {
                const uint8_t *s = src + srcStride;
                uint8_t *d = dst;
                for (int x = destWidth; x != 0; --x)
                {
                    for (int c = 0; c < N; ++c)
                        d[c] = static_cast<uint8_t>(d[c] + (s[c] >> 2) + (s[N + c] >> 2));
                    s += 2 * N;
                    d += N;
                }
            }
            dst += destStride;
            src += 2 * srcStride;
        }
        dest.unlock();
        source.unlock();
    }

    // vertical: dest width == source width, dest height == source height / 2
    template <int N>
    void boxVertical(const Image &source, Image &dest)
    {
        const uint8_t *src = source.lockReadOnly();
        const int destWidth = dest.getWidth();
        const int srcStride = source.getStride();
        int rows = dest.getHeight();
        uint8_t *dst = dest.lock();
        const int destStride = dest.getStride();
        for (; rows > 0; --rows)
        {
            if (destWidth > 0)
            {
                const uint8_t *s = src;
                uint8_t *d = dst;
                for (int x = destWidth; x != 0; --x)
                {
                    for (int c = 0; c < N; ++c)
                        d[c] = static_cast<uint8_t>(s[c] >> 1);
                    s += N;
                    d += N;
                }
            }
            src += srcStride;
            if (destWidth > 0)
            {
                const uint8_t *s = src;
                uint8_t *d = dst;
                for (int x = destWidth; x != 0; --x)
                {
                    for (int c = 0; c < N; ++c)
                        d[c] = static_cast<uint8_t>(d[c] + (s[c] >> 1));
                    s += N;
                    d += N;
                }
            }
            dst += destStride;
            src += srcStride;
        }
        dest.unlock();
        source.unlock();
    }

    // horizontal: dest width == source width / 2, same height
    template <int N>
    void boxHorizontal(const Image &source, Image &dest)
    {
        const uint8_t *src = source.lockReadOnly();
        const int destWidth = dest.getWidth();
        const int srcStride = source.getStride();
        int rows = dest.getHeight();
        uint8_t *dst = dest.lock();
        const int destStride = dest.getStride();
        for (; rows > 0; --rows)
        {
            if (destWidth > 0)
            {
                const uint8_t *s = src;
                uint8_t *d = dst;
                for (int x = destWidth; x != 0; --x)
                {
                    for (int c = 0; c < N; ++c)
                        d[c] = static_cast<uint8_t>((s[c] >> 1) + (s[N + c] >> 1));
                    s += 2 * N;
                    d += N;
                }
            }
            dst += destStride;
            src += srcStride;
        }
        dest.unlock();
        source.unlock();
    }

    int channelsOf(Image::PixelFormat f)
    {
        switch (f)
        {
        case Image::PF_bgra_8888:
        case Image::PF_abgr_8888:
        case Image::PF_rgba_8888:
        case Image::PF_argb_8888:
            return 4;
        case Image::PF_bgr_888:
        case Image::PF_rgb_888:
            return 3;
        default:
            return 0;
        }
    }
}

void ImageManipulation::install(const Data &data)
{
    ms_installed = true;
    ExitChain::add(ImageManipulation::remove, "ImageManipulation", 0, false);
    ms_mipmap = data.mipmap;
    if (!ms_mipmap)
        ms_mipmap = &ImageManipulation::defaultMipmap;
}

void ImageManipulation::remove()
{
    ms_mipmap = 0;
    ms_installed = false;
}

bool ImageManipulation::isInstalled() { return ms_installed; }

void ImageManipulation::mipmap(const Image &source, Image &dest)
{
    ms_mipmap(source, dest);
}

void ImageManipulation::defaultMipmap(const Image &source, Image &dest)
{
    const Image::PixelFormat format = source.getPixelFormat();   // the original also refreshes the cached format here
    const int sw = source.getWidth();
    const int sh = source.getHeight();
    const int dw = dest.getWidth();
    const int dh = dest.getHeight();

    enum { HalfBoth, Vertical, Horizontal } mode;
    if (dw == sw / 2 && dh == sh / 2)
        mode = HalfBoth;
    else if (dw == sw && dh == sh / 2)
        mode = Vertical;
    else if (dw == sw / 2 && dh == sh)
        mode = Horizontal;
    else
    {
        Fatal("Unexpected error: mipmap generation failing [source w=%d,h=%d], [dest w=%d,h=%d].", sw, sh, dw, dh);
        return;
    }

    switch (channelsOf(format))
    {
    case 3:
        if (mode == HalfBoth) boxHalfBoth<3>(source, dest);
        else if (mode == Vertical) boxVertical<3>(source, dest);
        else boxHorizontal<3>(source, dest);
        return;
    case 4:
        if (mode == HalfBoth) boxHalfBoth<4>(source, dest);
        else if (mode == Vertical) boxVertical<4>(source, dest);
        else boxHorizontal<4>(source, dest);
        return;
    default:
        Fatal("unsupported format for conversion");
        return;
    }
}
