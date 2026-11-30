// FileNameUtils.cpp -- see FileNameUtils.h..
#include "FileNameUtils.h"
#include <cstdio>

std::string FileNameUtils::get(const std::string &path, int flags)
{
    std::string result;
    if (flags & drive)
        result += getDrive(path);
    if (flags & directory)
        result += getDirectory(path);
    if (flags & fileName)
        result += getFileName(path);
    if (flags & extension)
    {
        const std::string ext = getExtension(path);
        if (!ext.empty() && (flags & fileName))
            result += ".";
        result += ext;
    }
    return result;
}

bool FileNameUtils::isReadable(const std::string &path)
{
    bool result = false;
    if (!path.empty())
    {
        FILE *file = std::fopen(path.c_str(), "r");
        result = file != nullptr;
        if (file)
            std::fclose(file);
    }
    return result;
}

bool FileNameUtils::isWritable(const std::string &path)
{
    bool result = false;
    if (!path.empty())
    {
        FILE *file = std::fopen(path.c_str(), "w");
        result = file != nullptr;
        if (file)
            std::fclose(file);
    }
    return result;
}

// the original only closes the file when the tag matched (it leaks the handle otherwise); closed here in both cases
bool FileNameUtils::isIff(const std::string &path)
{
    bool result = false;
    FILE *file = std::fopen(path.c_str(), "rt");
    if (file)
    {
        result = std::getc(file) == 'F' && std::getc(file) == 'O' && std::getc(file) == 'R' && std::getc(file) == 'M';
        std::fclose(file);
    }
    return result;
}

std::string FileNameUtils::getDrive(const std::string &path)
{
    std::string drive;
    const size_t colon = path.find(':');
    if (colon != std::string::npos)
        drive = path.substr(0, colon + 1);
    else
    {
        std::string fixedUp(path);
        swapChar(fixedUp, '\\', '/');
        const size_t doubleSlash = fixedUp.find("//");
        if (doubleSlash != std::string::npos)
        {
            const size_t firstSlash = fixedUp.find('/', doubleSlash + 2);
            if (firstSlash != std::string::npos)
                drive = fixedUp.substr(doubleSlash, firstSlash - doubleSlash);
        }
    }
    return drive;
}

std::string FileNameUtils::getDirectory(const std::string &path)
{
    std::string fixedUp(path);
    swapChar(fixedUp, '\\', '/');
    std::string directory;
    const size_t lastSlash = fixedUp.rfind('/');
    const size_t doubleSlash = fixedUp.find("//");
    const size_t firstSlash = fixedUp.find('/', doubleSlash != std::string::npos ? doubleSlash + 2 : 0);
    if (firstSlash != std::string::npos)
        directory = fixedUp.substr(firstSlash, lastSlash - firstSlash + 1);
    return directory;
}

std::string FileNameUtils::getFileName(const std::string &path)
{
    std::string fixedUp(path);
    swapChar(fixedUp, '\\', '/');
    std::string name;
    const size_t dot = fixedUp.rfind('.');
    const size_t lastSlash = fixedUp.rfind('/');
    if (lastSlash != std::string::npos)
    {
        if (dot == std::string::npos)
            name = fixedUp.substr(lastSlash + 1);
        else
            name = fixedUp.substr(lastSlash + 1, dot - lastSlash - 1);
    }
    else
    {
        if (dot == std::string::npos)
            name = fixedUp;
        else
            name = fixedUp.substr(0, dot);
    }
    return name;
}

std::string FileNameUtils::getExtension(const std::string &path)
{
    std::string extension;
    const size_t dot = path.rfind('.');
    if (dot != std::string::npos)
        extension = path.substr(dot + 1);
    return extension;
}

void FileNameUtils::swapChar(std::string &path, char sourceCharacter, char destinationCharacter)
{
    for (std::string::iterator i = path.begin(); i != path.end(); ++i)
        if (*i == sourceCharacter)
            *i = destinationCharacter;
}
