// UIUnknown.cpp -- see UIUnknown.h.
#include "UIUnknown.h"

#include "UIManager.h"

const UILowerString UIUnknown::PropertyName::TypeName("Type");

UIUnknown::UIUnknown() {}

UIUnknown::~UIUnknown() {}

bool UIUnknown::IsA(const UITypeID type) const { return type == TUIUnknown || type == TUIWidget || type == TUIObject; }

const char *UIUnknown::GetTypeName() const
{
    return mTypeName.empty() ? "Unknown" : mTypeName.c_str();
}

UIBaseObject *UIUnknown::Clone() const { return new UIUnknown; }

void UIUnknown::SetTypeName(const UINarrowString &name) { mTypeName = name; }

void UIUnknown::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    in.push_back(PropertyName::TypeName);
    UIWidget::GetPropertyNames(in, forCopy);
}

bool UIUnknown::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::TypeName)
    {
        SetTypeName(UIUnicode::wideToNarrow(value));
        return true;
    }
    return UIWidget::SetProperty(name, value);
}

bool UIUnknown::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::TypeName)
    {
        value = UIUnicode::narrowToWide(mTypeName);
        return true;
    }
    return UIWidget::GetProperty(name, value);
}

void UIUnknown::Render(UICanvas &) const { UIManager::reportUnimplemented("UIUnknown::Render"); }
