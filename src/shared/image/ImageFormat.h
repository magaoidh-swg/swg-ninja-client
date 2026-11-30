// ImageFormat.h -- abstract image file format.
#ifndef SWG_SHAREDIMAGE_IMAGEFORMAT_H
#define SWG_SHAREDIMAGE_IMAGEFORMAT_H

class Image;

class ImageFormat
{
public:
    ImageFormat() {}
    virtual ~ImageFormat() {}

    virtual const char *getName() const = 0;
    virtual bool        isValidImage(const char *filename) const = 0;
    virtual bool        loadImage(const char *filename, Image **image) const = 0;
    virtual int         getCommonExtensionCount() const = 0;
    virtual const char *getCommonExtension(int index) const = 0;

private:
    ImageFormat(const ImageFormat &);
    ImageFormat &operator=(const ImageFormat &);
};

#endif
