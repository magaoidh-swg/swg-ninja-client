// UITabbedPaneStyle.h -- the look of a tabbed pane: the button styles of the left, middle and right tab.
#ifndef SWG_CLIENT_UIMENU_UITABBEDPANESTYLE_H
#define SWG_CLIENT_UIMENU_UITABBEDPANESTYLE_H

#include "UIWidgetStyle.h"

class UIButtonStyle;

class UITabbedPaneStyle : public UIWidgetStyle
{
public:
    static const char *const TypeName;   // "TabbedPaneStyle"

    enum ButtonStyleType { BST_left = 0, BST_middle, BST_right, BST_numTypes };

    struct PropertyName
    {
        static const UILowerString ButtonStyle;        // the middle tab
        static const UILowerString ButtonStyleLeft;
        static const UILowerString ButtonStyleRight;
    };

    UITabbedPaneStyle();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual void Link();

    UIButtonStyle *GetButtonStyle(ButtonStyleType type) const { return mButtonStyle[type]; }
    void SetButtonStyle(ButtonStyleType type, UIButtonStyle *);

protected:
    virtual ~UITabbedPaneStyle();

private:
    UITabbedPaneStyle(const UITabbedPaneStyle &);
    UITabbedPaneStyle &operator=(const UITabbedPaneStyle &);

    UIButtonStyle *mButtonStyle[BST_numTypes];
};

#endif
