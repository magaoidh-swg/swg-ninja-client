// CuiWidgetGroundRadarSetup.cpp -- see CuiWidgetGroundRadarSetup.h.
#include "CuiWidgetGroundRadarSetup.h"

#include "CuiWidgetGroundRadar.h"
#include "UILoaderSetup.h"

#include <cstring>

namespace
{
    // the static UIStandardLoader<CuiWidgetGroundRadar>
    const UIStandardLoader<CuiWidgetGroundRadar> s_loader;

    bool alreadyRegistered(const char *tag)
    {
        const std::vector<std::pair<const char *, const UILoaderExtension *> > &all = UILoaderSetup::registeredExtensions();
        for (size_t i = 0; i < all.size(); ++i)
            if (std::strcmp(all[i].first, tag) == 0)
                return true;
        return false;
    }
}

void CuiWidgetGroundRadarSetup::install()
{
    if (!alreadyRegistered(CuiWidgetGroundRadar::TypeName))
        UILoaderSetup::registerExtension(CuiWidgetGroundRadar::TypeName, &s_loader);
}
