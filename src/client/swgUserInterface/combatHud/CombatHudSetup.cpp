// CombatHudSetup.cpp -- see CombatHudSetup.h.
#include "CombatHudSetup.h"

#include "CuiMediatorFactory.h"
#include "SwgCuiNetStatus.h"

void CombatHudSetup::registerMediators()
{
    if (CuiMediatorFactory::findConstructor(SwgCuiNetStatus::MediatorName))
        return;
    CuiMediatorFactory::addConstructor(SwgCuiNetStatus::MediatorName,
                                       new CuiMediatorFactory::Constructor<SwgCuiNetStatus>(SwgCuiNetStatus::PagePath, true));
}
