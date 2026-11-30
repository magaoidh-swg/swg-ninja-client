// SwgCuiMiscSetup.cpp -- see SwgCuiMiscSetup.h.
#include "SwgCuiMiscSetup.h"

#include "CuiMediatorFactory.h"
#include "SwgCuiIMEIndicator.h"
#include "SwgCuiNews.h"

const char *const SwgCuiMiscSetup::MediatorNames::News = "News";
const char *const SwgCuiMiscSetup::MediatorNames::IMEIndicator = "WS_IMEIndicator";
const char *const SwgCuiMiscSetup::MediatorNames::IMEIndicatorSpace = "WS_IMEIndicatorSpace";

namespace
{
    template <typename T> void add(const char *name, const char *path, bool duplicateOnly)
    {
        if (CuiMediatorFactory::findConstructor(name))
            return;
        CuiMediatorFactory::addConstructor(name, new CuiMediatorFactory::Constructor<T>(path, duplicateOnly));
    }
}

void SwgCuiMiscSetup::installMediators()
{
    add<SwgCuiNews>(MediatorNames::News, "/News", false);
    add<SwgCuiIMEIndicator>(MediatorNames::IMEIndicator, "/pda.ime", true);
    add<SwgCuiIMEIndicatorSpace>(MediatorNames::IMEIndicatorSpace, "/pda.imeSpace", true);
}
