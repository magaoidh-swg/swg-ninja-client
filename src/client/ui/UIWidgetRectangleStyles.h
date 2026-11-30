// UIWidgetRectangleStyles.h -- the per-widget set of background rectangle styles, one per visual state.
#ifndef SWG_CLIENT_UI_UIWIDGETRECTANGLESTYLES_H
#define SWG_CLIENT_UI_UIWIDGETRECTANGLESTYLES_H

#include "UIBaseObject.h"

class UIRectangleStyle;
class UIWidget;

class UIWidgetRectangleStyles
{
public:
    // the slot order of the property names RStyleDefault ... RStyleText
    enum Slot { S_Default = 0, S_Disabled, S_Selected, S_MouseOver, S_MouseOverSelected, S_Activated, S_MouseOverActivated, S_Text, S_Count };

    UIWidgetRectangleStyles();
    ~UIWidgetRectangleStyles();

    static int GetSlotForPropertyName(const UILowerString &name);                      // S_Count when the name is none of the eight
    static const UILowerString &GetPropertyName(int slot);
    static void GetLinkPropertyNames(UIBaseObject::UIPropertyNameVector &out);

    bool GetProperty(const UIBaseObject &widget, const UILowerString &name, UIString &value) const;   // the base object only supplies the path context
    bool SetProperty(const UIBaseObject &widget, const UILowerString &name, const UIString &value);   // also called with a UIWidgetStyle as the context
    void SetStyle(int slot, UIRectangleStyle *style);
    UIRectangleStyle *GetStyleAt(int slot) const { return mStyles[slot]; }

    // the style to draw `widget`'s background with, given the widget's state bits; `fallback` is consulted first and any local style that matches
    // the state overrides it
    UIRectangleStyle *GetStyle(const UIWidget &widget, const UIWidgetRectangleStyles *fallback) const;

private:
    UIWidgetRectangleStyles(const UIWidgetRectangleStyles &);
    UIWidgetRectangleStyles &operator=(const UIWidgetRectangleStyles &);

    UIRectangleStyle *mStyles[S_Count];
};

#endif
