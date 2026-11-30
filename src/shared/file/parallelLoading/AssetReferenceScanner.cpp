// AssetReferenceScanner.cpp -- see AssetReferenceScanner.h (improvement, no original counterpart).
#include "AssetReferenceScanner.h"

#include <cstring>

namespace
{
    bool isPathCharacter(unsigned char c)
    {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.' || c == '/' || c == '\\';
    }

    // the extensions of the files the scene's objects load (no sound: Miles streams those itself)
    const char *const kExtensions[] = { "iff", "apt", "sat", "lod", "msh", "mgn", "lmg", "skt", "lat", "ash", "ans", "cmp", "sht", "dds", "eft", "pob",
                                        "cdf", "prt", "pal", "trt", "lsb", "vsh", "psh", "flr", "ltr", "pln", "spr", "sfp", "ptr", "lay", "inl", "pst" };

    // the top directories of the archives: a run of path characters that starts with a chunk size byte ('/', '.', a letter) is cut at the first of these
    const char *const kTopDirectories[] = { "appearance/", "shader/", "texture/", "object/", "effect/", "clientdata/", "terrain/", "datatables/", "abstract/",
                                            "creation/", "customization/", "footprint/", "interiorlayout/", "misc/", "camera/", "vertex_program/",
                                            "pixel_program/", "fx/", "sky/", "lightsaber/" };

    bool hasKnownExtension(const std::string &name)
    {
        const std::string::size_type dot = name.rfind('.');
        if (dot == std::string::npos || dot + 1 >= name.size())
            return false;
        const char *const extension = name.c_str() + dot + 1;
        for (size_t i = 0; i < sizeof(kExtensions) / sizeof(kExtensions[0]); ++i)
            if (std::strcmp(extension, kExtensions[i]) == 0)
                return true;
        return false;
    }
}

bool AssetReferenceScanner::isIff(const uint8_t *data, size_t length)
{
    return length >= 12 && data[0] == 'F' && data[1] == 'O' && data[2] == 'R' && data[3] == 'M';
}

void AssetReferenceScanner::scan(const uint8_t *data, size_t length, std::vector<std::string> &names, size_t maximumNames, size_t maximumBytes)
{
    if (length > maximumBytes)
        length = maximumBytes;
    size_t found = 0;
    size_t i = 0;
    while (i < length && found < maximumNames)
    {
        if (!isPathCharacter(data[i]))
        {
            ++i;
            continue;
        }
        const size_t start = i;
        while (i < length && isPathCharacter(data[i]))
            ++i;
        // a reference is a NUL terminated string
        if (i >= length || data[i] != 0)
            continue;
        const size_t runLength = i - start;
        if (runLength < 6 || runLength > 255)
            continue;
        std::string run(reinterpret_cast<const char *>(data + start), runLength);
        for (size_t k = 0; k < run.size(); ++k)
        {
            char &c = run[k];
            if (c >= 'A' && c <= 'Z')
                c = static_cast<char>(c + 32);
            else if (c == '\\')
                c = '/';
        }
        std::string::size_type cut = std::string::npos;
        for (size_t d = 0; d < sizeof(kTopDirectories) / sizeof(kTopDirectories[0]); ++d)
        {
            const std::string::size_type at = run.find(kTopDirectories[d]);
            if (at != std::string::npos && (cut == std::string::npos || at < cut))
                cut = at;
        }
        if (cut != std::string::npos && cut > 0)
            run.erase(0, cut);
        if (run.find('/') == std::string::npos || run[0] == '/' || run[0] == '.' || !hasKnownExtension(run))
            continue;
        names.push_back(run);
        ++found;
    }
}
