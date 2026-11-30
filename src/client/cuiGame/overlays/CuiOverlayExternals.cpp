// CuiOverlayExternals.cpp -- see CuiOverlayExternals.h.
#include "CuiOverlayExternals.h"

#include <cstdio>
#include <set>
#include <string>

namespace
{
    std::set<std::string> &logged()
    {
        static std::set<std::string> s;
        return s;
    }
    unsigned int s_count = 0;
}

void CuiOverlayExternals::unimplemented(const char *what)
{
    if (logged().insert(what).second)
    {
        ++s_count;
        std::fprintf(stderr, "UNIMPLEMENTED: %s\n", what);
    }
}

void CuiOverlayExternals::resetUnimplementedLog()
{
    logged().clear();
    s_count = 0;
}

unsigned int CuiOverlayExternals::getUnimplementedCount()
{
    return s_count;
}
