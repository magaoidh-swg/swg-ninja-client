// UIListboxStyle.h -- the look of a UIListbox: the row layout (vertical rows / horizontal columns) and an optional grid style drawn behind the rows.
#ifndef SWG_CLIENT_UIMENU_UILISTBOXSTYLE_H
#define SWG_CLIENT_UIMENU_UILISTBOXSTYLE_H

#include "UIUtils.h"
#include "UIWidgetStyle.h"

class UIListboxStyle : public UIWidgetStyle
{
public:
    static const char *const TypeName;   // "ListboxStyle"

    struct PropertyName
    {
        static const UILowerString GridStyle, Layout;
    };

    UIListboxStyle();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;

    void SetGridStyle(UIBaseObject *gridStyle);
    UIBaseObject *GetGridStyle() const { return mGridStyle; }
    void SetLayout(UIUtils::Layout layout) { mLayout = layout; }
    UIUtils::Layout GetLayout() const { return mLayout; }

protected:
    virtual ~UIListboxStyle();

private:
    UIListboxStyle(const UIListboxStyle &);
    UIListboxStyle &operator=(const UIListboxStyle &);

    UIUtils::Layout mLayout;
    UIBaseObject *mGridStyle;
};

#endif
