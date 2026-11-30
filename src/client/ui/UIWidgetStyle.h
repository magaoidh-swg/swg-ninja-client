// UIWidgetStyle.h -- common base of the control styles (button, checkbox, textbox, list, tab, ... styles): the per-state background rectangle styles
// (RStyle*), the "MarginHotSpot" rectangle and an observer list that is told when the margin changes.
#ifndef SWG_CLIENT_UI_UIWIDGETSTYLE_H
#define SWG_CLIENT_UI_UIWIDGETSTYLE_H

#include "UINotification.h"
#include "UIStyle.h"

class UIWidgetRectangleStyles;

class UIWidgetStyle : public UIStyle, public UINotificationServer
{
public:
    struct PropertyName
    {
        static const UILowerString MarginHotSpot;   // "MarginHotSpot"
    };

    UIWidgetStyle();

    virtual bool IsA(const UITypeID) const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;

    UIWidgetRectangleStyles *GetRectangleStyles() const { return mRectangleStyles; }
    const UIRect &GetMarginHotSpot() const { return mMarginHotSpot; }
    // sets the margin and tells the observers (code 0) when it changed
    void SetMarginHotSpot(const UIRect &margin);

    // copies "OnShowEffector", "OnHideEffector", "OnEnableEffector", "OnDisableEffector", "MarginHotSpot" and the RStyle references of this
    // style into `target` (SetProperty with the values this style reports) and then links `target`.
    void ApplyToWidget(UIBaseObject &target) const;

protected:
    UIWidgetStyle(const UIWidgetStyle &rhs);                                    // copies the RStyle set, not the margin
    virtual ~UIWidgetStyle();
    // tells the observers (widgets showing this style) that the style changed: ObjectChanged (0), context this, not repeating
    void FireStyleChanged() { SendNotification(UINotification::ObjectChanged, this); }

    UIWidgetRectangleStyles *mRectangleStyles;
    UIRect mMarginHotSpot;

private:
    UIWidgetStyle &operator=(const UIWidgetStyle &);
};

#endif
