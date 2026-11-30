// UIDataSourceContainer.h -- a data source whose children are themselves data sources (a tree of UIDataSource objects).
#ifndef SWG_CLIENT_UIDATA_UIDATASOURCECONTAINER_H
#define SWG_CLIENT_UIDATA_UIDATASOURCECONTAINER_H

#include "UIDataSourceBase.h"

#include <list>

class UIDataSourceContainer : public UIDataSourceBase
{
public:
    typedef std::list<UIDataSourceBase *> DataSourceBaseList;

    static const char *const TypeName;   // "DataSourceContainer"

    UIDataSourceContainer();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual void ResetLocalizedStrings();
    virtual bool AddChild(UIBaseObject *);
    virtual bool RemoveChild(UIBaseObject *);
    virtual UIBaseObject *GetChild(const char *name) const;
    virtual void GetChildren(UIObjectList &) const;
    virtual unsigned long GetChildCount() const;
    virtual bool CanChildMove(UIBaseObject *, ChildMovementDirection);
    virtual bool MoveChild(UIBaseObject *, ChildMovementDirection);
    virtual void Clear();

    UIDataSourceBase *GetChildByPositionLinear(unsigned long position) const;
    void AddChildByPosition(UIDataSourceBase *child, long position);

    const DataSourceBaseList &GetDataSourceBaseList() const { return *mDataSourceBaseList; }

protected:
    virtual ~UIDataSourceContainer();

private:
    UIDataSourceContainer(const UIDataSourceContainer &);
    UIDataSourceContainer &operator=(const UIDataSourceContainer &);

    DataSourceBaseList *mDataSourceBaseList;
};

#endif
