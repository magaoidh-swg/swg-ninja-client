// EnvironmentRampImage.cpp -- see EnvironmentRampImage.h.
#include "EnvironmentRampImage.h"

#include "EnvironmentExternals.h"

#include <cstring>
#include "../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

EnvironmentRampImage::EnvironmentRampImage(int width, int height, int bytesPerPixel, PixelFormat format) :
    m_width(width),
    m_height(height),
    m_bytesPerPixel(bytesPerPixel),
    m_stride(width * bytesPerPixel),
    m_format(format),
    m_pixels(static_cast<size_t>(width > 0 && height > 0 ? width : 0) * static_cast<size_t>(bytesPerPixel) * static_cast<size_t>(height > 0 ? height : 0))
{
}

bool EnvironmentRampImage::isValidColorRamp() const
{
    if (m_width != 256)
        return false;
    if (m_height != 8)
        return false;
    return m_format == PF_bgra_8888 || m_format == PF_abgr_8888 || m_format == PF_rgba_8888 || m_format == PF_argb_8888;
}

bool EnvironmentRampImage::isValidStarRamp() const
{
    if (m_width == 0)
        return false;
    return m_format == PF_bgra_8888 || m_format == PF_abgr_8888 || m_format == PF_rgba_8888 || m_format == PF_argb_8888;
}

PackedArgb EnvironmentRampImage::getPixel(int x, int y) const
{
    const uint8_t *p = m_pixels.data() + static_cast<size_t>(m_stride) * static_cast<size_t>(y) + static_cast<size_t>(m_bytesPerPixel) * static_cast<size_t>(x);
    switch (m_format)
    {
    case PF_bgra_8888:
        return PackedArgb((static_cast<uint32_t>(p[3]) << 24) | (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[1]) << 8) | p[0]);
    case PF_abgr_8888:      // identical to argb in the binary
    case PF_argb_8888:
        return PackedArgb((static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) | (static_cast<uint32_t>(p[2]) << 8) | p[3]);
    case PF_rgba_8888:
        return PackedArgb((static_cast<uint32_t>(p[3]) << 24) | (static_cast<uint32_t>(p[0]) << 16) | (static_cast<uint32_t>(p[1]) << 8) | p[2]);
    default:
        return PackedArgb::solidBlack;
    }
}

namespace
{
#pragma pack(push, 1)
    struct TargaHeader
    {
        uint8_t idLength;
        uint8_t colorMapType;
        uint8_t imageType;
        uint16_t colorMapStart;
        uint16_t colorMapLength;
        uint8_t colorMapDepth;
        uint16_t xOriginOffset;
        uint16_t yOriginOffset;
        uint16_t width;
        uint16_t height;
        uint8_t pixelDepth;
        uint8_t imageDescriptor;
    };
#pragma pack(pop)
    SWG_PORTABLE_LAYOUT(sizeof(TargaHeader) == 18, "Targa header is 18 bytes");
}

std::unique_ptr<EnvironmentRampImage> EnvironmentRampImage::loadTarga(const std::vector<uint8_t> &file)
{
    if (file.size() < sizeof(TargaHeader))
        return nullptr;
    TargaHeader h;
    std::memcpy(&h, file.data(), sizeof(h));

    const bool trueColor = h.imageType == 2 || h.imageType == 10;
    if (!trueColor)
    {
        EnvironmentExternals::unimplemented("TargaFormat: colour mapped / black and white Targa (ramp falls back to its default)");
        return nullptr;
    }
    if (h.colorMapStart != 0 || (h.colorMapDepth & 7) != 0)
        return nullptr;
    const int attributeBits = h.imageDescriptor & 0xf;
    if (attributeBits != 0 && attributeBits != 8)
        return nullptr;
    const bool topToBottom = (h.imageDescriptor & 0x20) != 0;
    const int diskBytesPerPixel = h.pixelDepth >> 3;
    PixelFormat format;
    if (h.pixelDepth == 32)
        format = PF_bgra_8888;
    else if (h.pixelDepth == 24)
        format = PF_bgr_888;
    else
    {
        EnvironmentExternals::unimplemented("TargaFormat: 8/15/16 bit true colour Targa (ramp falls back to its default)");
        return nullptr;
    }
    if (h.width == 0 || h.height == 0)
        return nullptr;

    const size_t colorMapSize = static_cast<size_t>(h.colorMapLength) * static_cast<size_t>(h.colorMapDepth >> 3);
    size_t cursor = sizeof(TargaHeader) + h.idLength + colorMapSize;
    std::unique_ptr<EnvironmentRampImage> image(new EnvironmentRampImage(h.width, h.height, diskBytesPerPixel, format));

    // rows are stored in file order; a bottom-up file is flipped so that image row 0 is the top row
    std::vector<uint8_t> line(static_cast<size_t>(h.width) * static_cast<size_t>(diskBytesPerPixel));
    int pendingRun = 0;
    bool pendingRaw = false;
    uint8_t runPixel[4] = {0, 0, 0, 0};
    for (int fileRow = 0; fileRow < h.height; ++fileRow)
    {
        if (h.imageType == 2)
        {
            if (cursor + line.size() > file.size())
                return nullptr;
            std::memcpy(line.data(), file.data() + cursor, line.size());
            cursor += line.size();
        }
        else
        {
            int x = 0;
            while (x < h.width)
            {
                if (pendingRun == 0)
                {
                    if (cursor >= file.size())
                        return nullptr;
                    const uint8_t packet = file[cursor++];
                    pendingRaw = (packet & 0x80) == 0;
                    pendingRun = (packet & 0x7f) + 1;
                    if (!pendingRaw)
                    {
                        if (cursor + static_cast<size_t>(diskBytesPerPixel) > file.size())
                            return nullptr;
                        std::memcpy(runPixel, file.data() + cursor, static_cast<size_t>(diskBytesPerPixel));
                        cursor += static_cast<size_t>(diskBytesPerPixel);
                    }
                }
                uint8_t *dest = line.data() + static_cast<size_t>(x) * static_cast<size_t>(diskBytesPerPixel);
                if (pendingRaw)
                {
                    if (cursor + static_cast<size_t>(diskBytesPerPixel) > file.size())
                        return nullptr;
                    std::memcpy(dest, file.data() + cursor, static_cast<size_t>(diskBytesPerPixel));
                    cursor += static_cast<size_t>(diskBytesPerPixel);
                }
                else
                    std::memcpy(dest, runPixel, static_cast<size_t>(diskBytesPerPixel));
                --pendingRun;
                ++x;
            }
        }
        const int destRow = topToBottom ? fileRow : h.height - 1 - fileRow;
        std::memcpy(image->data() + static_cast<size_t>(destRow) * static_cast<size_t>(image->getStride()), line.data(), line.size());
    }
    return image;
}

std::unique_ptr<EnvironmentRampImage> EnvironmentRampImage::load(const char *fileName)
{
    if (!fileName || !*fileName)
        return nullptr;
    std::vector<uint8_t> bytes;
    if (!EnvironmentExternals::hooks().readFile || !EnvironmentExternals::hooks().readFile(fileName, bytes))
        return nullptr;
    return loadTarga(bytes);
}
