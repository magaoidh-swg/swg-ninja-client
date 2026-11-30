// EnvironmentRampImage.h -- the 256x8 colour ramp image of an EnvironmentBlock (sharedImage Image + its Targa loader, ramp use only).
//
#ifndef SWG_CLIENT_ENVIRONMENT_ENVIRONMENTRAMPIMAGE_H
#define SWG_CLIENT_ENVIRONMENT_ENVIRONMENTRAMPIMAGE_H

#include "Colors.h"

#include <cstdint>
#include <memory>
#include <vector>

class EnvironmentRampImage
{
public:
    // numeric values of sharedImage's Image::PixelFormat as used by the binary (the getPixel switch above)
    enum PixelFormat
    {
        PF_bgra_8888 = 0,
        PF_bgr_888 = 1,
        PF_abgr_8888 = 2,
        PF_rgba_8888 = 3,
        PF_rgb_888 = 4,
        PF_argb_8888 = 5,
        PF_w_8 = 6,
        PF_nonStandard = 7
    };

    EnvironmentRampImage(int width, int height, int bytesPerPixel, PixelFormat format);

    int getWidth() const { return m_width; }
    int getHeight() const { return m_height; }
    int getBytesPerPixel() const { return m_bytesPerPixel; }
    int getStride() const { return m_stride; }
    PixelFormat getPixelFormat() const { return m_format; }
    uint8_t *data() { return m_pixels.data(); }
    const uint8_t *data() const { return m_pixels.data(); }

    bool isValidColorRamp() const;
    bool isValidStarRamp() const;
    PackedArgb getPixel(int x, int y) const;

    // Targa decoder (see the file comment); null when the file is not a supported Targa
    static std::unique_ptr<EnvironmentRampImage> loadTarga(const std::vector<uint8_t> &fileData);
    // ImageFormatList::loadImage(fileName, true) for ramps: reads through EnvironmentExternals::hooks.readFile then loadTarga
    static std::unique_ptr<EnvironmentRampImage> load(const char *fileName);

private:
    int m_width;
    int m_height;
    int m_bytesPerPixel;
    int m_stride;
    PixelFormat m_format;
    std::vector<uint8_t> m_pixels;
};

#endif
