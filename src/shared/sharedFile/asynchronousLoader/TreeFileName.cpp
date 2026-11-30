// TreeFileName.cpp -- see TreeFileName.h.  The one implementation behind TreeFile::fixUpFileNameImpl (src/shared/sharedFile/TreeFile.cpp).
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
    const char *input = fileName;
    while (*input == '\\' || *input == '/')
        ++input;

    char c = *input;
    bool inDotDotRun = false;
    while (c == '.')
    {
        if (!isSlash(input[1]))
        {
            inDotDotRun = true;     // a '.' that does not start a "./" prefix
            break;
        }
        input += 2;
        c = *input;
    }
    while (inDotDotRun)
    {
        // skip "../" prefixes
        if (input[1] != '.')
            break;
        if (!isSlash(input[2]))
            break;
        input += 3;
        if (*input != '.')
            break;
    }

    // copy the rest
    c = *input;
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
        c = *++input;
        if (c == '\0')
        {
            *output = 0;
            return;
        }
    }
}
