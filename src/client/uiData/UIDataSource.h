// UIDataSource.h -- an ordered list of UIData records that a list / table / combo box displays.
#ifndef SWG_CLIENT_UIDATA_UIDATASOURCE_H
#define SWG_CLIENT_UIDATA_UIDATASOURCE_H

#include "UIDataSourceBase.h"

#include <list>

class UIData;

class UIDataSource : public UIDataSourceBase
{
public:
    typedef std::list<UIData *> UIDataList;

    static const char *const TypeName;   // "DataSource"

    UIDataSource();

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

    void UpdateChild(UIData *child, const UIData *newData);
    UIData *GetChildByPosition(unsigned long position) const;
    bool SetChildPositionByGUID(long guid, long position);
    void AddChildByPosition(UIData *data, long position);

    const UIDataList &GetDataList() const { return *mData; }

protected:
    virtual ~UIDataSource();

private:
    UIDataSource(const UIDataSource &);
    UIDataSource &operator=(const UIDataSource &);

    UIDataList *mData;
};

#endif
