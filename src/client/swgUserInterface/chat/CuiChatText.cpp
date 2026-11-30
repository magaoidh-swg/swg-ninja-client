// CuiChatText.cpp -- see CuiChatText.h.
#include "CuiChatText.h"

bool CuiChatText::caseInsensitiveCompare(const Unicode::String &a, const Unicode::String &b, unsigned int pos, unsigned int length)
{
    const unsigned int sizeA = static_cast<unsigned int>(a.size());
    const unsigned int sizeB = static_cast<unsigned int>(b.size());
    if (pos < sizeA && pos < sizeB)
    {
        const unsigned int end = length + pos;
        if (end <= sizeA && end <= sizeB)
        {
            for (; pos < end; ++pos)
            {
                if (crtToLower(a[pos]) != crtToLower(b[pos]))
                    return false;
            }
            return true;
        }
    }
    return false;
}
