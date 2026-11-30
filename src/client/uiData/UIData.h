// UIData.h -- one record of a data source: a bag of named string properties (every property "x" may have a localized twin "localx").
#ifndef SWG_CLIENT_UIDATA_UIDATA_H
#define SWG_CLIENT_UIDATA_UIDATA_H

#include "UIBaseObject.h"
#include "UINotification.h"

class UIData : public UIBaseObject, public UINotificationServer
{
public:
    static const char *const TypeName;   // "Data"

    UIData();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual bool RemoveProperty(const UILowerString &name);
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual void ResetLocalizedStrings();
    virtual void Link();

    void SetGUID(long guid) { mGUID = guid; }
    long GetGUID() const { return mGUID; }
    // while accumulating, property changes do not notify the listeners; switching it on clears the "changed" flag
    void setAccumulateNotifications(bool accumulate);
    bool getHasChanged() const { return mHasChanged; }

protected:
    virtual ~UIData();

private:
    UIData(const UIData &);
    UIData &operator=(const UIData &);

    long mGUID;
    bool mAccumulateNotifications;
    bool mHasChanged;
};

#endif
