// Image.cpp -- see Image.h.
#include "Image.h"

#include "Fatal.h"
#include "Report.h"

#include <cstddef>

Image::Image()
: m_width(0), m_height(0), m_bitsPerPixel(0), m_bytesPerPixel(0), m_stride(0),
  m_redMask(0), m_greenMask(0), m_blueMask(0), m_alphaMask(0),
  m_ownBuffer(true), m_buffer(0), m_bufferSize(0),
  m_readOnly(false), m_isLocked(false), m_formatDirty(true), m_format(PF_nonStandard)
{
}

Image::Image(uint8_t *pixelBuffer, int pixelBufferSize, int width, int height, int bitsPerPixel, int bytesPerPixel, int strideInBytes,
             unsigned redMask, unsigned greenMask, unsigned blueMask, unsigned alphaMask)
: m_width(width), m_height(height), m_bitsPerPixel(bitsPerPixel), m_bytesPerPixel(bytesPerPixel), m_stride(strideInBytes),
  m_redMask(redMask), m_greenMask(greenMask), m_blueMask(blueMask), m_alphaMask(alphaMask),
  m_ownBuffer(false), m_buffer(pixelBuffer), m_bufferSize(pixelBufferSize),
  m_readOnly(false), m_isLocked(false), m_formatDirty(true), m_format(PF_nonStandard)
{
}

Image::~Image()
{
    if (m_ownBuffer)
        delete[] m_buffer;
    else
        m_buffer = 0;
}

void Image::setDimensions(int width, int height, int bitsPerPixel, int bytesPerPixel)
{
    if (m_isLocked)
        Fatal("image is locked");
    setDimensions(width, height, bitsPerPixel, bytesPerPixel, width * bytesPerPixel);
}

void Image::setDimensions(int width, int height, int bitsPerPixel, int bytesPerPixel, int strideInBytes)
{
    if (m_isLocked)
        Fatal("image is locked");

    m_bitsPerPixel = bitsPerPixel;
    m_bytesPerPixel = bytesPerPixel;
    m_width = width;
    m_height = height;
    m_stride = strideInBytes;

    m_bufferSize = height * strideInBytes;
    if (strideInBytes < 0)
        m_bufferSize = -(height * strideInBytes);
    if (m_bufferSize < 0)
        Fatal("bad buffer size [%d], width=[%d], height=[%d], stride=[%d]", m_bufferSize, width, height, strideInBytes);

    delete[] m_buffer;   // the original frees unconditionally (even a caller-supplied buffer)
    m_buffer = new uint8_t[static_cast<size_t>(m_bufferSize)];
    m_formatDirty = true;
}

void Image::setPixelInformation(unsigned redMask, unsigned greenMask, unsigned blueMask, unsigned alphaMask)
{
    if (m_isLocked)
        Fatal("image is locked");
    m_redMask = redMask;
    m_greenMask = greenMask;
    m_blueMask = blueMask;
    m_alphaMask = alphaMask;
    m_formatDirty = true;
}

uint8_t *Image::lock(bool optional)
{
    if (!optional)
    {
        if (m_isLocked)
            Fatal("tried to lock() already locked image\n");
        if (m_readOnly)
            Fatal("tried to lock() read-only image\n");
    }
    else
    {
        if (m_isLocked)
        {
            Report::setFlags(2);
            Report::printf("tried to lock() already locked image\n");
            return m_buffer;
        }
        if (m_readOnly)
        {
            Report::setFlags(2);
            Report::printf("tried to lock() read-only image\n");
            return 0;
        }
    }
    m_isLocked = true;
    return m_buffer;
}

const uint8_t *Image::lockReadOnly(bool optional) const
{
    if (!optional)
    {
        if (m_isLocked)
            Fatal("tried to lockReadOnly() already locked image\n");
    }
    else if (m_isLocked)
    {
        Report::setFlags(2);
        Report::printf("tried to lockReadOnly() already locked image\n");
        return m_buffer;
    }
    m_isLocked = true;
    return m_buffer;
}

void Image::unlock() const
{
    if (!m_isLocked)
        Fatal("image not locked");
    m_isLocked = false;
}

Image::PixelFormat Image::getPixelFormat() const
{
    if (m_formatDirty)
    {
        m_format = calculatePixelFormat();
        m_formatDirty = false;
    }
    return m_format;
}

namespace
{
    int lowestSetBit(unsigned mask)
    {
        if (mask == 0)
            return -1;
        int shift = 0;
        for (; (mask & 1) == 0; mask >>= 1)
            ++shift;
        return shift;
    }
    int popCount(unsigned mask)
    {
        int n = 0;
        for (; mask != 0; mask &= mask - 1)
            ++n;
        return n;
    }
}

Image::PixelFormat Image::calculatePixelFormat() const
{
    const int r = lowestSetBit(m_redMask);
    const int g = lowestSetBit(m_greenMask);
    const int b = lowestSetBit(m_blueMask);
    const int a = lowestSetBit(m_alphaMask);
    const int rc = popCount(m_redMask);
    const int gc = popCount(m_greenMask);
    const int bc = popCount(m_blueMask);
    const int ac = popCount(m_alphaMask);

    if (b < g && g < r)
    {
        if (m_alphaMask == 0)
        {
            if (rc == 8 && gc == 8 && bc == 8)
                return PF_bgr_888;
        }
        else if (r < a)
        {
            if (rc == 8 && gc == 8 && bc == 8 && ac == 8)
                return PF_bgra_8888;
        }
        else if (a < b && rc == 8 && gc == 8 && bc == 8 && ac == 8)
            return PF_abgr_8888;
    }
    else if (r < g && g < b)
    {
        if (m_alphaMask == 0)
        {
            if (rc == 8 && gc == 8 && bc == 8)
                return PF_rgb_888;
        }
        else if (b < a)
        {
            if (rc == 8 && gc == 8 && bc == 8 && ac == 8)
                return PF_rgba_8888;
        }
        else if (a < r && rc == 8 && gc == 8 && bc == 8 && ac == 8)
            return PF_argb_8888;
    }
    else if (m_redMask == 0 && m_greenMask == 0 && m_blueMask == 0 && m_alphaMask == 0 && m_bitsPerPixel == 8)
        return PF_w_8;
    return PF_nonStandard;
}
