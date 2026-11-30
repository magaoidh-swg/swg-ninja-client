// ImageFormatList.cpp -- see ImageFormatList.h.
#include "ImageFormatList.h"

#include "ExitChain.h"
#include "Image.h"
#include "ImageFormat.h"

#include <cctype>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace
{
    std::vector<ImageFormat *> *ms_formats;
    std::map<std::string, ImageFormat *> *ms_formatMap;
    bool ms_installed;

    std::string lowerCase(const char *s)
    {
        std::string out(s);
        for (std::string::iterator it = out.begin(); it != out.end(); ++it)
            *it = static_cast<char>(std::tolower(static_cast<unsigned char>(*it)));
        return out;
    }
}

void ImageFormatList::install()
{
    ms_installed = true;
    ExitChain::add(ImageFormatList::remove, "ImageFormatList", 0, false);
    ms_formats = new std::vector<ImageFormat *>();
    ms_formatMap = new std::map<std::string, ImageFormat *>();
}

void ImageFormatList::remove()
{
    delete ms_formatMap;
    ms_formatMap = 0;
    delete ms_formats;
    ms_formats = 0;
    ms_installed = false;
}

bool ImageFormatList::isInstalled() { return ms_installed; }

void ImageFormatList::addImageFormat(ImageFormat *format)
{
    ms_formats->push_back(format);
    const int count = format->getCommonExtensionCount();
    for (int i = 0; i < count; ++i)
        ms_formatMap->insert(std::make_pair(lowerCase(format->getCommonExtension(i)), format));
}

void ImageFormatList::removeImageFormat(ImageFormat *format)
{
    for (std::map<std::string, ImageFormat *>::iterator it = ms_formatMap->begin(); it != ms_formatMap->end();)
    {
        if (it->second == format)
            ms_formatMap->erase(it++);
        else
            ++it;
    }
    for (std::vector<ImageFormat *>::iterator it = ms_formats->begin(); it != ms_formats->end(); ++it)
    {
        if (*it == format)
        {
            ms_formats->erase(it);
            break;
        }
    }
}

ImageFormat *ImageFormatList::getImageFormat(int index) { return (*ms_formats)[static_cast<size_t>(index)]; }

int ImageFormatList::getImageFormatCount() { return static_cast<int>(ms_formats->size()); }

Image *ImageFormatList::loadImage(const char *filename, bool markReadOnly)
{
    const char *dot = std::strrchr(filename, '.');
    if (dot)
    {
        const std::string extension = lowerCase(dot + 1);
        std::map<std::string, ImageFormat *>::const_iterator it = ms_formatMap->find(extension);
        if (it != ms_formatMap->end())
        {
            Image *image = 0;
            if (it->second->loadImage(filename, &image))
            {
                if (markReadOnly)
                    image->setReadOnly();
                return image;
            }
        }
    }

    const size_t count = ms_formats->size();
    for (size_t i = 0; i < count; ++i)
    {
        ImageFormat *format = (*ms_formats)[i];
        if (format->isValidImage(filename))
        {
            Image *image = 0;
            if (format->loadImage(filename, &image))
            {
                if (markReadOnly)
                    image->setReadOnly();
                return image;
            }
        }
    }
    return 0;
}

Image *ImageFormatList::loadImage(const char *filename, int formatIndex, bool markReadOnly)
{
    ImageFormat *format = getImageFormat(formatIndex);
    Image *image = 0;
    if (format->loadImage(filename, &image))
    {
        if (markReadOnly)
            image->setReadOnly();
        return image;
    }
    return 0;
}
