// ImageManipulation.h -- box-filter mipmap generation between Images of the standard pixel formats.
#ifndef SWG_SHAREDIMAGE_IMAGEMANIPULATION_H
#define SWG_SHAREDIMAGE_IMAGEMANIPULATION_H

class Image;

class ImageManipulation
{
public:
    typedef void (*MipmapFunction)(const Image &source, Image &dest);

    struct Data
    {
        Data() : mipmap(0), reserved() {}                                   // six zeroed dwords
        MipmapFunction mipmap;
        int            reserved[5];
    };

    static void install(const Data &data);
    static void remove();
    static bool isInstalled();

    static void mipmap(const Image &source, Image &dest);
    static void defaultMipmap(const Image &source, Image &dest);
};

#endif
