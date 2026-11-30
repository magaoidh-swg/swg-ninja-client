// ToolbarWidgets.h -- the effector lookup shared by the toolbar library.
// The original binds a page's effectors with the typed CodeData lookup
// (CuiMediator::getCodeDataObject with UITypeID TUIEffector 0x42, wrapper) and keeps the pointer; here the lookup accepts an object that IsA(TUIEffector)
// or whose type name ends in "Effector" (the UIUnknown placeholder of a tag without a loader), with the same Fatal text as the original when it is missing.
// Executing / cancelling the effector goes through SwgCuiToolbarHost (UIEffector::Execute / Cancel).
#ifndef SWG_CLIENT_SWGUSERINTERFACE_TOOLBAR_TOOLBARWIDGETS_H
#define SWG_CLIENT_SWGUSERINTERFACE_TOOLBAR_TOOLBARWIDGETS_H

class CuiMediator;
class UIBaseObject;

namespace SwgCuiToolbarWidgets
{
    // true when `object` IsA(TUIEffector) or is a placeholder whose GetTypeName() ends with "Effector"
    bool isEffector(const UIBaseObject &object);
    // the TUIEffector instantiation of the typed CodeData lookup: the CodeData object `name` of `mediator`; Fatal "Unable to find CodeData object" when
    // it is missing (or not an effector) and not optional
    UIBaseObject *findEffector(const CuiMediator &mediator, const char *name, bool optional);
}

#endif
