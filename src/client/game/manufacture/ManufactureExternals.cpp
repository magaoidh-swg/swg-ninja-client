// ManufactureExternals.cpp -- default implementations of the manufacture seams (see ManufactureExternals.h).
#include "ManufactureExternals.h"

#include "ClientObjectExternals.h"
#include "SharedTangibleObjectTemplate.h"
#include "TangibleCustomization.h"

namespace
{
    // the template virtual of the tangible or of the creature template, chosen by the dynamic type of the custom template; implemented in TangibleCustomization
    void defaultCreateCustomizationDataProperty(Object &target, const SharedTangibleObjectTemplate &customTemplate)
    {
        TangibleCustomization::createCustomizationData(target, customTemplate);
    }

    ManufactureExternals::Hooks makeDefaults()
    {
        ManufactureExternals::Hooks h;
        h.createCustomizationDataPropertyAsNeeded = &defaultCreateCustomizationDataProperty;
        return h;
    }

    ManufactureExternals::Hooks s_hooks = makeDefaults();
}

ManufactureExternals::Hooks &ManufactureExternals::hooks() { return s_hooks; }

void ManufactureExternals::resetHooks() { s_hooks = makeDefaults(); }
