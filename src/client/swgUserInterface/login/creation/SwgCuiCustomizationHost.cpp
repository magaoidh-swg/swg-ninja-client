// SwgCuiCustomizationHost.cpp -- see SwgCuiCustomizationHost.h.
#include "SwgCuiCustomizationHost.h"

namespace
{
    SwgCuiCustomizationHost::Services s_services;
}

SwgCuiCustomizationHost::Services &SwgCuiCustomizationHost::services()
{
    return s_services;
}

void SwgCuiCustomizationHost::reset()
{
    s_services = Services();
}
