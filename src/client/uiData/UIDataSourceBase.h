// UIDataSourceBase.h -- common base of UIDataSource and UIDataSourceContainer: an object that listens to its children and is observed itself.
#ifndef SWG_CLIENT_UIDATA_UIDATASOURCEBASE_H
#define SWG_CLIENT_UIDATA_UIDATASOURCEBASE_H

#include "UIBaseObject.h"
#include "UINotification.h"

class UIDataSourceBase : public UIBaseObject, public UINotification, public UINotificationServer
{
public:
    static const char *const TypeName;   // "DataSourceBase"

    UIDataSourceBase();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual void Notify(UINotificationServer *notifyingObject, UIBaseObject *contextObject, UINotification::Code code);
    virtual void Clear() = 0;                                                 // [29]

protected:
    virtual ~UIDataSourceBase();

private:
    UIDataSourceBase(const UIDataSourceBase &);
    UIDataSourceBase &operator=(const UIDataSourceBase &);
};

#endif
