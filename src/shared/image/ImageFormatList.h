// ImageFormatList.h -- registry of ImageFormat implementations keyed by file extension.
#ifndef SWG_SHAREDIMAGE_IMAGEFORMATLIST_H
#define SWG_SHAREDIMAGE_IMAGEFORMATLIST_H

class Image;
class ImageFormat;

class ImageFormatList
{
public:
    static void install();
    static void remove();
    static bool isInstalled();

    static void addImageFormat(ImageFormat *format);
    static void removeImageFormat(ImageFormat *format);
    static ImageFormat *getImageFormat(int index);
    static int getImageFormatCount();

    static Image *loadImage(const char *filename, bool markReadOnly);
    static Image *loadImage(const char *filename, int formatIndex, bool markReadOnly);
};

#endif
