// ResourceWidgets.h -- the typed CodeData lookup of the widget classes the UI library does not have yet (UIPie 0x28, UITreeView 0x25).
// The UI library (src/client/ui*) has neither class: a page loaded from the installed assets holds the "Pie" and "TreeView" tags as UIUnknown placeholders (UILoaderSetup: every
// tag without a loader becomes a UIUnknown, which IsA(TUIWidget) but not IsA(TUIPie) / IsA(TUITreeView)).  The original binds them with the typed CodeData lookup
// (CuiMediator::getCodeDataObject + the vtable IsA call + the Fatal "Unable to find CodeData object '%s' from '%s'"); here the lookup accepts an object that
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
