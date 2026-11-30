// UIDataSourceBase.cpp -- see UIDataSourceBase.h.
#include "UIDataSourceBase.h"

const char *const UIDataSourceBase::TypeName = "DataSourceBase";

UIDataSourceBase::UIDataSourceBase() {}

UIDataSourceBase::~UIDataSourceBase() {}

bool UIDataSourceBase::IsA(const UITypeID type) const { return type == TUIDataSourceBase || UIBaseObject::IsA(type); }

const char *UIDataSourceBase::GetTypeName() const { return TypeName; }

// a child reported a change -> tell the own listeners (code ChildChanged, not repeating)
void UIDataSourceBase::Notify(UINotificationServer *, UIBaseObject *contextObject, UINotification::Code)
{
    SendNotification(UINotification::ChildChanged, contextObject);
}
