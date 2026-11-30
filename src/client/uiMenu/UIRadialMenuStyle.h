// UIRadialMenuStyle.h -- the look of a radial menu: eight button styles, eight popup-menu styles (one per compass direction) and the geometry.
#ifndef SWG_CLIENT_UIMENU_UIRADIALMENUSTYLE_H
#define SWG_CLIENT_UIMENU_UIRADIALMENUSTYLE_H

#include "UIWidgetStyle.h"

class UIButtonStyle;
class UIPopupMenuStyle;

class UIRadialMenuStyle : public UIWidgetStyle
{
public:
    static const char *const TypeName;   // "RadialMenuStyle"

    enum ButtonStyleType { BST_NW = 0, BST_N, BST_NE, BST_E, BST_SE, BST_S, BST_SW, BST_W, BST_NumButtonStyles };

    struct PropertyName
    {
        static const UILowerString ButtonStyle_NW, ButtonStyle_N, ButtonStyle_NE, ButtonStyle_E, ButtonStyle_SE, ButtonStyle_S, ButtonStyle_SW,
            ButtonStyle_W;                                        // "ButtonStyleNW" ... "ButtonStyleW"
        static const UILowerString PopupStyle_NW, PopupStyle_N, PopupStyle_NE, PopupStyle_E, PopupStyle_SE, PopupStyle_S, PopupStyle_SW,
            PopupStyle_W;                                         // "PopupStyleNW" ... "PopupStyleW"
        static const UILowerString ItemHeight, ItemMargin, ItemRadius, ItemPopupTimeout;
    };

    UIRadialMenuStyle();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual void Link();

    UIButtonStyle *GetButtonStyle(ButtonStyleType type) const { return mButtonStyles[type]; }
    void SetButtonStyle(ButtonStyleType type, UIButtonStyle *style);
    UIPopupMenuStyle *GetPopupStyle(ButtonStyleType type) const { return mPopupStyles[type]; }
    void SetPopupStyle(ButtonStyleType type, UIPopupMenuStyle *style);
    long GetItemHeight() const { return mItemHeight; }
    const UISize &GetItemMargin() const { return mItemMargin; }
    unsigned long GetItemPopupTimeout() const { return mItemPopupTimeout; }
    void SetItemPopupTimeout(unsigned long t) { mItemPopupTimeout = t; }
    long GetItemRadius() const { return mItemRadius; }

protected:
    virtual ~UIRadialMenuStyle();

private:
    UIRadialMenuStyle(const UIRadialMenuStyle &);
    UIRadialMenuStyle &operator=(const UIRadialMenuStyle &);

    // property name -> slot; isButton tells a ButtonStyle* name from a PopupStyle* name; BST_NumButtonStyles for any other name
    static ButtonStyleType LookupButtonStyleType(const UILowerString &name, bool &isButton);

    UIButtonStyle *mButtonStyles[BST_NumButtonStyles];
    long mItemHeight;
    UISize mItemMargin;
    unsigned long mItemPopupTimeout;
    UIPopupMenuStyle *mPopupStyles[BST_NumButtonStyles];
    long mItemRadius;
};

#endif
