// TreeFileName.cpp -- see TreeFileName.h.  Moved unchanged from TreeFile::fixUpFileNameImpl (src/shared/sharedFile/TreeFile.cpp).
#include "TreeFileName.h"

namespace
{
    inline char lowerAscii(char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c; }
    inline bool isSlash(char c) { return c == '\\' || c == '/'; }
}

// exact state machine of the original
void TreeFileName::fixUp(char *output, const char *fileName)
{
    bool previousIsSlash = false;
    const char *p = fileName;
    while (*p == '\\' || *p == '/')
        ++p;

    char c = *p;
    bool inDotDotRun = false;
    while (c == '.')
    {
        if (!isSlash(p[1]))
        {
            inDotDotRun = true;     // *p == '.'
            break;
        }
        p += 2;
        c = *p;
    }
    while (inDotDotRun)
    {
        if (p[1] != '.')
            break;
        if (!isSlash(p[2]))
            break;
        p += 3;
        if (*p != '.')
            break;
    }

    c = *p;
    if (c == '\0')
    {
        *output = 0;
        return;
    }
    for (;;)
    {
        bool currentIsSlash;
        bool advance = true;
        if (isSlash(c))
        {
            *output = '/';
            currentIsSlash = true;
            if (previousIsSlash)
                advance = false;
        }
        else
        {
            *output = lowerAscii(c);
            currentIsSlash = false;
        }
        if (advance)
        {
            previousIsSlash = currentIsSlash;
            ++output;
        }
        c = *++p;
        if (c == '\0')
        {
            *output = 0;
            return;
        }
    }
}
