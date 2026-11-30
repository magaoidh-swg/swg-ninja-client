// CuiMediatorHost.cpp -- see CuiMediatorHost.h.
#include "CuiMediatorHost.h"

#include <cstdio>

namespace
{
    CuiMediatorHost::Services s_services;
    std::set<std::string> s_unimplemented;
}

CuiMediatorHost::Services &CuiMediatorHost::services()
{
    return s_services;
}

void CuiMediatorHost::reset()
{
    s_services = Services();
    s_unimplemented.clear();
}

void CuiMediatorHost::reportUnimplemented(const char *what)
{
    if (s_unimplemented.insert(what).second)
        std::fprintf(stderr, "UNIMPLEMENTED: %s\n", what);
}

const std::set<std::string> &CuiMediatorHost::unimplementedReports()
{
    return s_unimplemented;
}

void CuiMediatorHost::clearUnimplementedReports()
{
    s_unimplemented.clear();
}
