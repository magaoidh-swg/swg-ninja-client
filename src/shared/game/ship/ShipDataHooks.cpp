// ShipDataHooks.cpp -- see ShipDataHooks.h.
#include "ShipDataHooks.h"

#include "UtilityDiag.h"

namespace
{
    ShipDataHooks::CrcUpdateFunction s_componentHook = 0;
    ShipDataHooks::CrcUpdateFunction s_chassisHook = 0;
    bool s_componentWarned = false;
    bool s_chassisWarned = false;
}

void ShipDataHooks::setComponentCrcUpdateHook(CrcUpdateFunction function)
{
    s_componentHook = function;
}

void ShipDataHooks::setChassisCrcUpdateHook(CrcUpdateFunction function)
{
    s_chassisHook = function;
}

void ShipDataHooks::updateComponentCrc(uint32_t oldCrc, uint32_t newCrc)
{
    if (s_componentHook)
        s_componentHook(oldCrc, newCrc);
    else if (!s_componentWarned)
    {
        s_componentWarned = true;
        UtilityDiag::unimplemented("ShipComponentAttachmentManager::updateComponentCrc is provided by the space managers package");
    }
}

void ShipDataHooks::updateChassisCrc(uint32_t oldCrc, uint32_t newCrc)
{
    if (s_chassisHook)
        s_chassisHook(oldCrc, newCrc);
    else if (!s_chassisWarned)
    {
        s_chassisWarned = true;
        UtilityDiag::unimplemented("ShipComponentAttachmentManager::updateChassisCrc is provided by the space managers package");
    }
}
