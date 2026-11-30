// FileName.cpp -- see FileName.h.
#include "FileName.h"
#include <cstdio>
#include <cstring>
#include <vector>

namespace
{
    // {path, ext} per Path (read from the image's .data; the pointers target strings)
    const FileName::Table s_pathTable[FileName::P_COUNT] =
    {
        { "",              ""    },   // P_none
        { "animationmap/", "map" },   // P_animationMap
        { "camera/",       "iff" },   // P_camera
        { "inputmap/",     "iff" },   // P_inputmap
        { "appearance/",   ""    },   // P_appearance
        { "animation",     ""    },   // P_animation (no trailing slash in the binary)
        { "music/",        "mus" },   // P_music
        { "object/",       "iff" },   // P_object
        { "sample/",       "sam" },   // P_sample
        { "scene/",        "scn" },   // P_scene
        { "script/",       "iff" },   // P_script
        { "shader/",       "sht" },   // P_shader
        { "effect/",       "eft" },   // P_shaderEffect
        { "terrain/",      ""    },   // P_terrain
        { "texture/",      "dds" }    // P_texture
    };

    const size_t kLocalBuffer = 1000;   // size of the original's stack buffer in the stripping routines

    size_t slen(const char *s) { return std::strlen(s); }

    // the original uses a fixed 1000 byte stack buffer (overflowing for longer names); a vector avoids the overflow
    // and keeps the observable result identical for every name that fits.
    std::vector<char> makeLocal(int nameBufferLength)
    {
        const size_t need = static_cast<size_t>(nameBufferLength) + 1;
        return std::vector<char>(kLocalBuffer > need ? kLocalBuffer : need, '\0');
    }
}

const FileName::Table &FileName::getTableEntry(Path path)
{
    return s_pathTable[path];
}

FileName::FileName(const char *newName) : fullName(0)
{
    set(newName);
}

FileName::FileName(Path path, const char *filename, const char *ext) : fullName(0)
{
    const char *extension = ext;
    if (!extension)
        extension = s_pathTable[path].ext;

    // if the filename already begins with the path prefix, the prefix is dropped (strncmp over strlen(prefix))
    const char *prefix = s_pathTable[path].path;
    if (prefix && *prefix)
    {
        if (std::strncmp(filename, prefix, slen(prefix)) == 0)
            prefix = "";
    }

    // if the filename already ends in ".<ext>" the extension is dropped
    if (extension && *extension)
    {
        const int extLen = static_cast<int>(slen(extension));
        const int nameLen = static_cast<int>(slen(filename));
        if (extLen + 1 < nameLen)   // a signed comparison in the original too
        {
            int e = extLen - 1;
            int n = nameLen - 1;
            while (e >= 0 && extension[e] == filename[n])
            {
                --e;
                --n;
            }
            if (e == -1 && filename[n] == '.')
                extension = "";
        }
    }

    // allocation (operator new): strlen(prefix)+1 + strlen(filename)+1 + strlen(extension); then
    // sprintf(fullName, "%s%s%s%s", prefix, filename, strlen(extension) ? "." : "", extension)  (format string)
    const size_t size = slen(prefix) + 1 + slen(filename) + 1 + slen(extension);
    fullName = new char[size];
    std::sprintf(fullName, "%s%s%s%s", prefix, filename, slen(extension) ? "." : "", extension);
}

FileName::FileName(const char *path, const char *filename, const char *ext) : fullName(0)
{
    // allocation strlen(path)+1 + strlen(filename)+1 + strlen(ext) + 1, then
    // sprintf(fullName, "%s%s%s%s%s", path, "/" if strlen(path), filename, "." if ext non-empty, ext)  (format)
    const size_t extLen = ext ? slen(ext) : 0;
    const size_t size = slen(path) + 1 + slen(filename) + 1 + extLen + 1;
    fullName = new char[size];
    std::sprintf(fullName, "%s%s%s%s%s", path, slen(path) ? "/" : "", filename, (ext && slen(ext)) ? "." : "", ext ? ext : "");
}

FileName::~FileName()
{
    delete[] fullName;
    fullName = 0;
}

void FileName::set(const char *newName)
{
    if (fullName)
    {
        delete[] fullName;
        fullName = 0;
    }
    if (newName)
    {
        const size_t n = slen(newName) + 1;
        fullName = new char[n];
        std::memcpy(fullName, newName, n);
    }
}

void FileName::stripPathAndExt()
{
    stripPathAndExt(fullName, static_cast<int>(slen(fullName)));
}

void FileName::stripSpecificPathAndExt(Path path)
{
    stripSpecificPathAndExt(path, fullName, static_cast<int>(slen(fullName)));
}

// keeps the text between the last path separator and the FIRST '.' after it; the result is written back
// with strncpy semantics (zero padded up to nameBufferLength).  A separator at index 0 is examined only by the
// post-loop test (the scan stops at the buffer start), exactly like the original.
void FileName::stripPathAndExt(char *nameBuffer, int nameBufferLength)
{
    std::vector<char> local = makeLocal(nameBufferLength);

    const char *end = nameBuffer + slen(nameBuffer);
    const char *p = end;
    for (; p != nameBuffer; --p)
    {
        if (*p == '\\' || *p == '/')
            break;
    }
    if (*p == '\\' || *p == '/')
        ++p;
    const char *start = p;
    for (; p < end && *p != '.'; ++p) {}

    int count = 0;
    const int span = static_cast<int>(p - start);
    if (0 < span)
    {
        int i = 0;
        do
        {
            count = i;
            if (nameBufferLength <= i)
                break;
            count = i + 1;
            local[static_cast<size_t>(i)] = start[i];
            i = count;
        } while (count < span);
    }
    local[static_cast<size_t>(count)] = '\0';
    std::strncpy(nameBuffer, local.data(), static_cast<size_t>(nameBufferLength));
}

// keeps everything after the last separator (a separator at index 0 is not considered).
void FileName::stripPath(char *nameBuffer, int nameBufferLength)
{
    std::vector<char> local = makeLocal(nameBufferLength);

    const char *end = nameBuffer + slen(nameBuffer);
    const char *p = end;
    for (; p != nameBuffer; --p)
    {
        if (*p == '\\' || *p == '/')
        {
            if (p != nameBuffer)
                ++p;
            break;
        }
    }
    const int span = static_cast<int>(end - p);
    int i = 0;
    bool full = false;
    if (0 < span)
    {
        do
        {
            if (nameBufferLength <= i)
            {
                full = true;
                break;
            }
            local[static_cast<size_t>(i)] = *p++;
            ++i;
        } while (i < span);
    }
    if (full || nameBufferLength <= i)
        --i;
    local[static_cast<size_t>(i)] = '\0';
    std::strncpy(nameBuffer, local.data(), static_cast<size_t>(nameBufferLength));
    nameBuffer[nameBufferLength - 1] = '\0';
}

// if nameBuffer starts with the path prefix (all but its last character) and ends in ".<ext>" (or has no
// extension when the table extension is empty), strip both.
void FileName::stripSpecificPathAndExt(Path path, char *nameBuffer, int nameBufferLength)
{
    const char *prefix = s_pathTable[path].path;
    const size_t prefixLen = slen(prefix);
    if (std::strncmp(nameBuffer, prefix, prefixLen - 1) != 0)      // count == strlen - 1 (size_t wrap for the empty prefix)
        return;

    const char *ext = s_pathTable[path].ext;
    if (slen(ext) == 0)
    {
        if (std::strrchr(nameBuffer, '.') != 0)
            return;
    }
    else
    {
        char *dot = std::strrchr(nameBuffer, '.');
        if (!dot)
            return;
        if (std::strncmp(dot + 1, ext, slen(ext)) != 0)
            return;
        *dot = '\0';
    }

    const char *q = nameBuffer + prefixLen;
    while (*q == '\\' || *q == '/')
        ++q;

    std::vector<char> local(kLocalBuffer + 1, '\0');
    std::strncpy(local.data(), q, kLocalBuffer);
    std::strncpy(nameBuffer, local.data(), static_cast<size_t>(nameBufferLength));
}
