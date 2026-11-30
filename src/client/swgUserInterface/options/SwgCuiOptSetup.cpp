// SwgCuiOptSetup.cpp -- see SwgCuiOptSetup.h.
#include "SwgCuiOptSetup.h"

#include "CuiMediatorFactory.h"
#include "SwgCuiOpt.h"

const char *const SwgCuiOptSetup::MediatorName = "WS_Opt";
const char *const SwgCuiOptSetup::PagePath = "/Opt.OptMain";

void SwgCuiOptSetup::installMediators()
{
    if (CuiMediatorFactory::findConstructor(MediatorName))
        return;
    CuiMediatorFactory::addConstructor(MediatorName, new CuiMediatorFactory::Constructor<SwgCuiOpt>(PagePath, true));
}
