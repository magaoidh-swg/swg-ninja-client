// TargaFormat.cpp -- see TargaFormat.h.
#include "TargaFormat.h"

#include "AbstractFile.h"
#include "Image.h"
#include "Report.h"
#include "TreeFile.h"

#include <cstring>

namespace
{
    // header layout at the start of the buffer (byte offsets used and the type loaders)
    enum
    {
        H_idLength = 0, H_colorMapType = 1, H_imageType = 2, H_colorMapStart = 3, H_colorMapLength = 5, H_colorMapDepth = 7,
        H_xOrigin = 8, H_yOrigin = 10, H_width = 12, H_height = 14, H_pixelDepth = 16, H_descriptor = 17, HEADER_SIZE = 18
    };

    unsigned u16(const uint8_t *p, int o) { return static_cast<unsigned>(p[o]) | (static_cast<unsigned>(p[o + 1]) << 8); }

    void logError(const char *format, unsigned a)
    {
        Report::setFlags(2);
        Report::printf(format, a);
    }

    // The retail code never checks the pixel data against the file size (it reads past the heap block on a truncated file).
    // This reconstruction refuses such files instead (the only deliberate deviation; valid files are unaffected).
    bool hasBytes(int size, long long offset, long long count)
    {
        return offset >= 0 && count >= 0 && offset + count <= static_cast<long long>(size);
    }

    bool truncated()
    {
        Report::setFlags(2);
        Report::printf("TargaFormat: truncated pixel data\n");
        return false;
    }

    bool loadType1(const uint8_t *h, int size, Image **out)
    {
        if (h[H_pixelDepth] != 8)
        {
            logError("Targa type 1 does not support image with pixel bit depth %u\n", h[H_pixelDepth]);
            return false;
        }
        if (h[H_colorMapType] != 1)
        {
            logError("Targa type 1 must have targaHeader->m_colorMapType == 1 (currently == %u)\n", h[H_pixelDepth]);   // sic: the original prints the pixel depth
            return false;
        }
        if (u16(h, H_colorMapStart) != 0)
        {
            logError("Targa type 1 must have targaHeader->m_colorMapStart == 0 (currently == %u)\n", u16(h, H_colorMapStart));
            return false;
        }
        if (u16(h, H_colorMapLength) != 256)
        {
            logError("Targa type 1 must have targaHeader->m_colorMapLength == 256 (currently == %u)\n", u16(h, H_colorMapLength));
            return false;
        }
        if (h[H_colorMapDepth] != 24)
        {
            logError("Targa type 1 must have targaHeader->m_colorMapDepth == 24 (currently == %u)\n", h[H_colorMapDepth]);
            return false;
        }

        const unsigned idLength = h[H_idLength];
        const unsigned width = u16(h, H_width);
        const unsigned height = u16(h, H_height);
        const long long paletteOffset = static_cast<long long>(idLength) + HEADER_SIZE;
        const long long pixelOffset = paletteOffset + 768;   // 256 palette entries of 3 bytes
        if (!hasBytes(size, pixelOffset, static_cast<long long>(width) * height))
            return truncated();

        Image *image = new Image();
        image->setDimensions(static_cast<int>(width), static_cast<int>(height), h[H_pixelDepth], (h[H_pixelDepth] + 7) >> 3);
        image->setPixelInformation(0, 0, 0, 0);
        uint8_t *dest = image->lock();

        const uint8_t *palette = h + paletteOffset;
        const uint8_t *source = h + pixelOffset + static_cast<long long>(height > 0 ? height - 1 : 0) * width;   // last row first: bottom-up file
        for (unsigned y = height; y != 0; --y)
        {
            for (unsigned x = 0; x < width; ++x)
                dest[x] = palette[static_cast<unsigned>(source[x]) * 3];   // first byte of the 3-byte palette entry
            source -= width;
            dest += width;
        }
        image->unlock();
        *out = image;
        return true;
    }

    bool loadType2(const uint8_t *h, int size, Image **out)
    {
        const unsigned depth = h[H_pixelDepth];
        if (depth != 24 && depth != 32)
        {
            logError("Targa type 2 does not support image with pixel bit depth %u\n", depth);
            return false;
        }
        const unsigned alphaBits = h[H_descriptor] & 0xf;
        if (depth == 32)
        {
            if (alphaBits != 8)
            {
                logError("TargaFormat does not support 32 bit images with alpha bit depth %u (should  be 8)\n", alphaBits);
                return false;
            }
        }
        else if (alphaBits != 0)
        {
            logError("TargaFormat does not support alpha bit depth %u on non-32-bit formats\n", alphaBits);
            return false;
        }

        long long dataOffset = static_cast<long long>(h[H_idLength]) + HEADER_SIZE;
        if (h[H_colorMapType] != 0)
            dataOffset += static_cast<long long>(u16(h, H_colorMapLength)) * ((h[H_colorMapDepth] + 7) >> 3);

        const unsigned width = u16(h, H_width);
        const unsigned height = u16(h, H_height);
        const unsigned bytesPerPixel = (depth + 7) >> 3;
        const unsigned rowBytes = bytesPerPixel * width;
        if (!hasBytes(size, dataOffset, static_cast<long long>(rowBytes) * height))
            return truncated();

        Image *image = new Image();
        image->setDimensions(static_cast<int>(width), static_cast<int>(height), static_cast<int>(depth), static_cast<int>(bytesPerPixel));
        image->setPixelInformation(0xff0000, 0xff00, 0xff, (alphaBits != 8) ? 0u : 0xff000000u);
        uint8_t *dest = image->lock();

        const uint8_t *source = h + dataOffset + static_cast<long long>(height > 0 ? height - 1 : 0) * rowBytes;
        for (unsigned y = height; y != 0; --y)
        {
            std::memcpy(dest, source, rowBytes);
            source -= rowBytes;
            dest += rowBytes;
        }
        image->unlock();
        *out = image;
        return true;
    }

    bool loadType3(const uint8_t *h, int size, Image **out)
    {
        if (h[H_pixelDepth] != 8)
        {
            logError("Targa type 3 does not support image with pixel bit depth %u\n", h[H_pixelDepth]);
            return false;
        }
        if (h[H_colorMapType] != 0)
        {
            logError("Targa type 3 must have targaHeader->m_colorMapType == 0 (currently == %u)\n", h[H_pixelDepth]);   // sic: prints the pixel depth
            return false;
        }
        if (u16(h, H_colorMapLength) != 0)
        {
            logError("Targa type 3 must have targaHeader->m_colorMapLength == 0 (currently == %u)\n", u16(h, H_colorMapLength));
            return false;
        }

        const unsigned width = u16(h, H_width);
        const unsigned height = u16(h, H_height);
        const long long dataOffset = static_cast<long long>(h[H_idLength]) + HEADER_SIZE;
        if (!hasBytes(size, dataOffset, static_cast<long long>(width) * height))
            return truncated();

        Image *image = new Image();
        image->setDimensions(static_cast<int>(width), static_cast<int>(height), h[H_pixelDepth], (h[H_pixelDepth] + 7) >> 3);
        image->setPixelInformation(0, 0, 0, 0);
        uint8_t *dest = image->lock();

        const uint8_t *source = h + dataOffset + static_cast<long long>(height > 0 ? height - 1 : 0) * width;
        for (unsigned y = height; y != 0; --y)
        {
            std::memcpy(dest, source, width);
            source -= width;
            dest += width;
        }
        image->unlock();
        *out = image;
        return true;
    }

    // read a whole TreeFile into a new buffer
    bool readFile(const char *filename, uint8_t **buffer, int *size)
    {
        if (*filename == '\0')
        {
            Report::setFlags(2);
            Report::printf("empty filename\n");
            return false;
        }
        AbstractFile *file = TreeFile::open(filename, AbstractFile::PriorityData, true);
        if (!file)
        {
            Report::setFlags(2);
            Report::printf("failed to open file [%s]\n", filename);
            return false;
        }
        *size = file->length();
        *buffer = new uint8_t[static_cast<size_t>(*size < 0 ? 0 : *size)];
        const int bytesRead = file->read(*buffer, *size);
        delete file;
        if (bytesRead != *size)
        {
            Report::setFlags(2);
            Report::printf("error: reported file size = %d, we read %d\n", *size, bytesRead);
            delete[] *buffer;   // the original leaks the buffer here
            *buffer = 0;
            return false;
        }
        return true;
    }
}

const char *TargaFormat::getName() const { return "Targa"; }

bool TargaFormat::isValidImage(const char *filename) const
{
    if (!filename || !*filename)
    {
        Report::setFlags(2);
        Report::printf("TargaFormat::isValidImage(): bad filename\n");
    }
    return false;
}

int TargaFormat::getCommonExtensionCount() const { return 1; }

const char *TargaFormat::getCommonExtension(int) const { return "tga"; }

bool TargaFormat::loadImage(const char *filename, Image **image) const
{
    if (!filename || !*filename)
    {
        Report::setFlags(2);
        Report::printf("TargaFormat::loadImage(): bad filename\n");
        return false;
    }
    if (!image)
    {
        Report::setFlags(2);
        Report::printf("TargaFormat::loadImage(): null image pointer\n");
        return false;
    }
    *image = 0;

    uint8_t *buffer = 0;
    int size = 0;
    if (!readFile(filename, &buffer, &size))
    {
        Report::setFlags(2);
        Report::printf("TargaFormat failed to load file [%s]\n", filename);
        return false;
    }
    const bool ok = loadFromBuffer(buffer, size, image);
    delete[] buffer;
    return ok;
}

bool TargaFormat::loadFromBuffer(const uint8_t *h, int size, Image **image)
{
    if (size < HEADER_SIZE)
    {
        Report::setFlags(2);
        Report::printf("buffer cannot be a targa, smaller than header size\n");
        return false;
    }
    if ((h[H_descriptor] & 0x30) != 0)
    {
        Report::setFlags(2);
        Report::printf("TargaFormat only supports lower left origin, currently (%s %s)\n",
                       (h[H_descriptor] & 0x20) ? "upper" : "lower", (h[H_descriptor] & 0x10) ? "right" : "left");
        return false;
    }
    if (u16(h, H_xOrigin) != 0 || u16(h, H_yOrigin) != 0)
    {
        Report::setFlags(2);
        Report::printf("TargaFormat does not support non-zero x or y origin offset (%u %u)\n", u16(h, H_xOrigin), u16(h, H_yOrigin));
        return false;
    }

    switch (h[H_imageType])
    {
    case 0:
        Report::setFlags(2);
        Report::printf("Targa type 0 not supported yet.\n");
        return false;
    case 1: return loadType1(h, size, image);
    case 2: return loadType2(h, size, image);
    case 3: return loadType3(h, size, image);
    case 9:
        Report::setFlags(2);
        Report::printf("Targa type 9 not supported yet.\n");
        return false;
    case 10:
        Report::setFlags(2);
        Report::printf("Targa type 10 not supported yet.\n");
        return false;
    case 11:
        Report::setFlags(2);
        Report::printf("Targa type 11 not supported yet.\n");
        return false;
    case 32:
        Report::setFlags(2);
        Report::printf("Targa type 32 not supported yet.\n");
        return false;
    case 33:
        Report::setFlags(2);
        Report::printf("Targa type 33not supported yet.\n");   // sic (missing space in the original string)
        return false;
    default:
        logError("TargaFormat does not support image type %u\n", h[H_imageType]);
        return false;
    }
}
