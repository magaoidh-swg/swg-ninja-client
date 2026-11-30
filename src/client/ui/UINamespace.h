// UINamespace.h -- a pure name container (<Namespace> in .ui/.inc files): ordered, named children, never a widget.
#ifndef SWG_CLIENT_UI_UINAMESPACE_H
#define SWG_CLIENT_UI_UINAMESPACE_H

#include "UIBaseObject.h"

class UINamespace : public UIBaseObject
{
public:
    static const char *const TypeName;

    UINamespace();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool AddChild(UIBaseObject *);
    virtual bool RemoveChild(UIBaseObject *);
    virtual UIBaseObject *GetChild(const char *childName) const;
    virtual void GetChildren(UIObjectList &) const;
    virtual unsigned long GetChildCount() const;
    virtual bool CanChildMove(UIBaseObject *, ChildMovementDirection);
    virtual bool MoveChild(UIBaseObject *, ChildMovementDirection);
    virtual void MinimizeResources();
    virtual void Link();
    virtual void ResetLocalizedStrings();
    UIBaseObject *GetChildByPositionLinear(int pos);
    const UIObjectList &GetChildrenRef() const { return mChildren; }

protected:
    virtual ~UINamespace();

private:
    UINamespace(const UINamespace &);
    UINamespace &operator=(const UINamespace &);
    UIObjectList mChildren;
};

#endif
