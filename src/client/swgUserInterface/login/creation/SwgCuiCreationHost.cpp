// SwgCuiCreationHost.cpp -- see SwgCuiCreationHost.h.
#include "SwgCuiCreationHost.h"

#include "SwgCuiLoginHost.h"

namespace
{
    SwgCuiCreationHost::Services s_services;
}

SwgCuiCreationHost::Services &SwgCuiCreationHost::services()
{
    return s_services;
}

void SwgCuiCreationHost::reset()
{
    s_services = Services();
}

void SwgCuiCreationHost::unimplemented(const char *what)
{
    SwgCuiLoginHost::reportUnimplemented(what);
}
