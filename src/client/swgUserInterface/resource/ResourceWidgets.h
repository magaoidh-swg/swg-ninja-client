// ResourceWidgets.h -- the typed CodeData lookup of the UIPie (0x28) and UITreeView (0x25) widgets, which also accepts a placeholder for either.
// A page whose loader has no class for the "Pie" or "TreeView" tag holds it as a UIUnknown placeholder (UILoaderSetup: every
// tag without a loader becomes a UIUnknown, which IsA(TUIWidget) but not IsA(TUIPie) / IsA(TUITreeView)).  The original binds them with the typed CodeData lookup
// (CuiMediator::getCodeDataObject + the IsA call + the Fatal "Unable to find CodeData object '%s' from '%s'"); here the lookup accepts an object that
// IsA(id) or whose type name is the tag name of the class (the placeholder), with the same Fatal text when it is missing.
#ifndef SWG_CLIENT_SWGUSERINTERFACE_RESOURCE_RESOURCEWIDGETS_H
#define SWG_CLIENT_SWGUSERINTERFACE_RESOURCE_RESOURCEWIDGETS_H

#include "CuiMediator.h"
#include "Fatal.h"
#include "UIBaseObject.h"
#include "UIPage.h"
#include "UIWidget.h"

#include <cstring>

namespace ResourceWidgets
{
    inline UIWidget *findWidgetOfClass(const CuiMediator &mediator, UITypeID id, const char *tagName, const char *name, bool optional)
    {
        UIBaseObject *const result = mediator.getCodeDataObject(mediator.getCodeData(), TUIObject, name, optional);
        if (result && result->IsA(TUIWidget))
        {
            const char *const typeName = result->GetTypeName();
            if (result->IsA(id) || (typeName && std::strcmp(typeName, tagName) == 0))
                return static_cast<UIWidget *>(result);
        }
        if (!optional)
            Fatal("Unable to find CodeData object '%s' from '%s'", name, mediator.getPage().GetFullPath().c_str());
        return nullptr;
    }
}

#endif
