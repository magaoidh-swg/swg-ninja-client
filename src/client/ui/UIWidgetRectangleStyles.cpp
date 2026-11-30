// UIWidgetRectangleStyles.cpp -- see UIWidgetRectangleStyles.h.
#include "UIWidgetRectangleStyles.h"

#include "UIRectangleStyle.h"
#include "UIWidget.h"

namespace
{
    // the static UILowerString initialisers..
    const UILowerString *slotNames()
    {
        static const UILowerString names[UIWidgetRectangleStyles::S_Count] = {
            UILowerString("RStyleDefault"),          UILowerString("RStyleDisabled"),  UILowerString("RStyleSelected"),
            UILowerString("RStyleMouseOver"),        UILowerString("RStyleMouseOverSelected"), UILowerString("RStyleActivated"),
            UILowerString("RStyleMouseOverActivated"), UILowerString("RStyleText")
        };
        return names;
    }
}

UIWidgetRectangleStyles::UIWidgetRectangleStyles()
{
    for (int i = 0; i < S_Count; ++i)
        mStyles[i] = nullptr;
}

UIWidgetRectangleStyles::~UIWidgetRectangleStyles()
{
    for (int i = 0; i < S_Count; ++i)
        SetStyle(i, nullptr);
}

int UIWidgetRectangleStyles::GetSlotForPropertyName(const UILowerString &name)
{
    for (int i = 0; i < S_Count; ++i)
        if (name == slotNames()[i])
            return i;
    return S_Count;
}

const UILowerString &UIWidgetRectangleStyles::GetPropertyName(int slot) { return slotNames()[slot]; }

void UIWidgetRectangleStyles::GetLinkPropertyNames(UIBaseObject::UIPropertyNameVector &out)
{
    for (int i = 0; i < S_Count; ++i)
        out.push_back(slotNames()[i]);
}

// the references are taken without an owner object
void UIWidgetRectangleStyles::SetStyle(int slot, UIRectangleStyle *style)
{
    if (style)
        style->Attach(nullptr);
    if (mStyles[slot])
        mStyles[slot]->Detach(nullptr);
    mStyles[slot] = style;
}

bool UIWidgetRectangleStyles::GetProperty(const UIBaseObject &widget, const UILowerString &name, UIString &value) const
{
    const int slot = GetSlotForPropertyName(name);
    if (slot != S_Count && mStyles[slot])
    {
        widget.GetPathTo(value, mStyles[slot]);
        return true;
    }
    return false;
}

bool UIWidgetRectangleStyles::SetProperty(const UIBaseObject &widget, const UILowerString &name, const UIString &value)
{
    const int slot = GetSlotForPropertyName(name);
    if (slot == S_Count)
        return false;
    UIBaseObject *object = widget.GetObjectFromPath(value, TUIRectangleStyle);
    if (object != nullptr || value.empty())
    {
        SetStyle(slot, static_cast<UIRectangleStyle *>(object));
        return true;
    }
    return false;
}

UIRectangleStyle *UIWidgetRectangleStyles::GetStyle(const UIWidget &widget, const UIWidgetRectangleStyles *fallback) const
{
    UIRectangleStyle *result = fallback ? fallback->GetStyle(widget, nullptr) : nullptr;

    const bool enabled = widget.HasAttribute(UIWidget::BF_Enabled);
    const bool activated = widget.HasAttribute(UIWidget::BF_Activated);
    const bool underMouse = widget.HasAttribute(UIWidget::BF_UnderMouse);
    const bool selected = widget.HasAttribute(UIWidget::BF_Selected);

    UIRectangleStyle *s;
    // the original is one chain of short-circuit tests that assign the candidate they test; the first non-null candidate in this order wins
    if (!enabled && ((activated && (s = mStyles[S_Activated]) != nullptr) || (s = mStyles[S_Disabled]) != nullptr))
        return s;
    if (underMouse && ((activated && ((s = mStyles[S_MouseOverActivated]) != nullptr || (s = mStyles[S_Activated]) != nullptr)) ||
                       (selected && (s = mStyles[S_MouseOverSelected]) != nullptr) || (s = mStyles[S_MouseOver]) != nullptr))
        return s;
    if ((activated && (s = mStyles[S_Activated]) != nullptr) || (selected && (s = mStyles[S_Selected]) != nullptr) ||
        (s = mStyles[S_Default]) != nullptr)
        return s;
    return result;
}
