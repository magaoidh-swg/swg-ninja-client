// ToolbarWidgets.cpp -- see ToolbarWidgets.h.
#include "ToolbarWidgets.h"

#include "CuiMediator.h"
#include "Fatal.h"
#include "UIBaseObject.h"
#include "UIPage.h"

#include <cstring>

bool SwgCuiToolbarWidgets::isEffector(const UIBaseObject &object)
{
    if (object.IsA(TUIEffector))
        return true;
    const char *const name = object.GetTypeName();
    const size_t length = name ? std::strlen(name) : 0;
    return length >= 8 && std::strcmp(name + length - 8, "Effector") == 0;
}

UIBaseObject *SwgCuiToolbarWidgets::findEffector(const CuiMediator &mediator, const char *name, bool optional)
{
    UIBaseObject *const result = mediator.getCodeDataObject(mediator.getCodeData(), TUIObject, name, optional);
    if (result && isEffector(*result))
        return result;
    if (!optional)
        Fatal("Unable to find CodeData object '%s' from '%s'", name, mediator.getPage().GetFullPath().c_str());
    return nullptr;
}
