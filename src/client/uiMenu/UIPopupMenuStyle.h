// UIPopupMenuStyle.h -- the look of a popup menu: item button style, label button style, item height, background opacity, submenu arrow icon.
#ifndef SWG_CLIENT_UIMENU_UIPOPUPMENUSTYLE_H
#define SWG_CLIENT_UIMENU_UIPOPUPMENUSTYLE_H

#include "UIWidgetStyle.h"

class UIButtonStyle;
class UIImageStyle;

class UIPopupMenuStyle : public UIWidgetStyle
{
public:
    static const char *const TypeName;   // "PopupMenuStyle"

    struct PropertyName
    {
        static const UILowerString ButtonStyle;
        static const UILowerString ButtonStyleLabel;
        static const UILowerString ItemHeight;
        static const UILowerString BackgroundOpacity;
        static const UILowerString IconSubmenu;
    };

    UIPopupMenuStyle();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual void Link();

    UIButtonStyle *GetButtonStyle() const { return mButtonStyle; }
    void SetButtonStyle(UIButtonStyle *);
    UIButtonStyle *GetButtonStyleLabel() const { return mButtonStyleLabel; }
    void SetButtonStyleLabel(UIButtonStyle *);
    long GetItemHeight() const { return mItemHeight; }
    float GetBackgroundOpacity() const { return mBackgroundOpacity; }
    UIImageStyle *GetIconSubmenu() const { return mIconSubmenu; }
    void SetIconSubmenu(UIImageStyle *);

protected:
    virtual ~UIPopupMenuStyle();

private:
    UIPopupMenuStyle(const UIPopupMenuStyle &);
    UIPopupMenuStyle &operator=(const UIPopupMenuStyle &);

    UIButtonStyle *mButtonStyle;
    UIButtonStyle *mButtonStyleLabel;
    long mItemHeight;
    float mBackgroundOpacity;
    UIImageStyle *mIconSubmenu;
};

#endif
