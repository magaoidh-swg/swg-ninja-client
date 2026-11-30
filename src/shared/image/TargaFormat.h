// TargaFormat.h -- Truevision Targa loader.
#ifndef SWG_SHAREDIMAGE_TARGAFORMAT_H
#define SWG_SHAREDIMAGE_TARGAFORMAT_H

#include "ImageFormat.h"

#include <cstdint>

class TargaFormat : public ImageFormat
{
public:
    TargaFormat() {}
    virtual ~TargaFormat() {}

    virtual const char *getName() const;
    virtual bool        isValidImage(const char *filename) const;
    virtual bool        loadImage(const char *filename, Image **image) const;
    virtual int         getCommonExtensionCount() const;
    virtual const char *getCommonExtension(int index) const;

    // parse an in-memory Targa (exposed so tests can feed buffers); returns false and leaves *image untouched on failure
    static bool loadFromBuffer(const uint8_t *buffer, int size, Image **image);
};

#endif
