// Image.h -- sharedImage Image: a locked pixel buffer with channel masks.
#ifndef SWG_SHAREDIMAGE_IMAGE_H
#define SWG_SHAREDIMAGE_IMAGE_H

#include <cstdint>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Image
{
public:
    enum PixelFormat
    {
        PF_bgra_8888,
        PF_bgr_888,
        PF_abgr_8888,
        PF_rgba_8888,
        PF_rgb_888,
        PF_argb_8888,
        PF_w_8,
        PF_nonStandard
    };

    Image();
    Image(uint8_t *pixelBuffer, int pixelBufferSize, int width, int height, int bitsPerPixel, int bytesPerPixel, int strideInBytes,
          unsigned redMask, unsigned greenMask, unsigned blueMask, unsigned alphaMask);
    ~Image();

    void setDimensions(int width, int height, int bitsPerPixel, int bytesPerPixel);
    void setDimensions(int width, int height, int bitsPerPixel, int bytesPerPixel, int strideInBytes);
    void setPixelInformation(unsigned redMask, unsigned greenMask, unsigned blueMask, unsigned alphaMask);
    uint8_t *lock(bool optional = false);
    void setReadOnly() { m_readOnly = true; }

    int getWidth() const { return m_width; }
    int getHeight() const { return m_height; }
    int getBitsPerPixel() const { return m_bitsPerPixel; }
    int getBytesPerPixel() const { return m_bytesPerPixel; }
    int getStride() const { return m_stride; }
    int getBufferSize() const { return m_bufferSize; }
    unsigned getRedMask() const { return m_redMask; }
    unsigned getGreenMask() const { return m_greenMask; }
    unsigned getBlueMask() const { return m_blueMask; }
    unsigned getAlphaMask() const { return m_alphaMask; }
    bool isReadOnly() const { return m_readOnly; }
    bool isLocked() const { return m_isLocked; }

    const uint8_t *lockReadOnly(bool optional = false) const;
    PixelFormat getPixelFormat() const;                                                           // cached; recomputes when dirty
    void unlock() const;

    // passes (buffer, bufferSize) to the sharedFoundation byte hasher; not reconstructed here (UNIMPLEMENTED: calculateCrc).

private:
    PixelFormat calculatePixelFormat() const;

    int            m_width;          // +0x00
    int            m_height;         // +0x04
    int            m_bitsPerPixel;   // +0x08
    int            m_bytesPerPixel;  // +0x0c
    int            m_stride;         // +0x10
    unsigned       m_redMask;        // +0x14
    unsigned       m_greenMask;      // +0x18
    unsigned       m_blueMask;       // +0x1c
    unsigned       m_alphaMask;      // +0x20
    bool           m_ownBuffer;      // +0x24
    uint8_t       *m_buffer;         // +0x28
    int            m_bufferSize;     // +0x2c
    bool           m_readOnly;       // +0x30
    mutable bool   m_isLocked;       // +0x31
    mutable bool   m_formatDirty;    // +0x32
    mutable PixelFormat m_format;    // +0x34

    Image(const Image &);
    Image &operator=(const Image &);
};

SWG_ORIGINAL_LAYOUT(sizeof(Image) == 0x38, "Image is operator new(0x38) in the original");

#endif
