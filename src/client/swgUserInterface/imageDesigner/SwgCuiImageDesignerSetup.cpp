// SwgCuiImageDesignerSetup.cpp -- see SwgCuiImageDesignerSetup.h.
#include "SwgCuiImageDesignerSetup.h"

#include "CuiMediatorFactory.h"
#include "SwgCuiImageDesignerDesigner.h"
#include "SwgCuiImageDesignerRecipient.h"

const char *const SwgCuiImageDesignerSetup::MediatorNames::Designer = "WS_ImageDesignerDesigner";
const char *const SwgCuiImageDesignerSetup::MediatorNames::Recipient = "WS_ImageDesignerRecipient";

namespace
{
    template <typename T> void add(const char *name, const char *path, bool duplicateOnly)
    {
        if (CuiMediatorFactory::findConstructor(name))
            return;
        CuiMediatorFactory::addConstructor(name, new CuiMediatorFactory::Constructor<T>(path, duplicateOnly));
    }
}

void SwgCuiImageDesignerSetup::installMediators()
{
    add<SwgCuiImageDesignerDesigner>(MediatorNames::Designer, "/pda.imagedesigner.designer", true);
    add<SwgCuiImageDesignerRecipient>(MediatorNames::Recipient, "/pda.imagedesigner.recipient", true);
}
