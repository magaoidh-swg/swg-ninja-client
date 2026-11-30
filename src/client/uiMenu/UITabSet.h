// UITabSet.h -- a stack of pages of which one (the active page) is drawn; the pages are its children (the older, simpler sibling of UITabbedPane).
#ifndef SWG_CLIENT_UIMENU_UITABSET_H
#define SWG_CLIENT_UIMENU_UITABSET_H

#include "UIWidget.h"

#include <list>

class UIPage;
class UITabSetStyle;

class UITabSet : public UIWidget
{
public:
    static const char *const TypeName;   // "UITabSet"

    struct PropertyName
    {
        static const UILowerString Style;
        static const UILowerString Template;
    };

    typedef std::list<UIPage *> UIPageList;

    UITabSet();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual bool AddChild(UIBaseObject *);
    virtual bool RemoveChild(UIBaseObject *);
    virtual void SelectChild(UIBaseObject *);
    virtual UIBaseObject *GetChild(const char *childName) const;
    virtual void GetChildren(UIObjectList &) const;
    virtual unsigned long GetChildCount() const;
    virtual bool CanChildMove(UIBaseObject *, ChildMovementDirection);
    virtual bool MoveChild(UIBaseObject *, ChildMovementDirection);
    virtual bool ProcessMessage(const UIMessage &);
    virtual UIStyle *GetStyle() const;
    virtual void Render(UICanvas &) const;

    void SetStyle(UITabSetStyle *);
    UITabSetStyle *GetTabSetStyle() const { return mStyle; }
    void SetTemplate(UIBaseObject *);
    UIPage *GetActivePage() const { return mActivePage; }
    const UIPageList &GetPages() const { return mPages; }

protected:
    virtual ~UITabSet();

private:
    UITabSet(const UITabSet &);
    UITabSet &operator=(const UITabSet &);

    UITabSetStyle *mStyle;
    UIBaseObject *mTemplate;
    UIPageList mPages;
    UIPage *mActivePage;
};

#endif
