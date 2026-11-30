// UIUnknown.h -- placeholder widget the loader creates for any tag it has no loader for (keeps the tag as its type name).
#ifndef SWG_CLIENT_UI_UIUNKNOWN_H
#define SWG_CLIENT_UI_UIUNKNOWN_H

#include "UIWidget.h"

class UIUnknown : public UIWidget
{
public:
    struct PropertyName
    {
        static const UILowerString TypeName;   // "Type"
    };

    UIUnknown();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual void SetTypeName(const UINarrowString &);                                // vtable slot 57
    virtual UIStyle *GetStyle() const { return nullptr; }
    virtual void Render(UICanvas &) const;                                           // UNIMPLEMENTED (rendering)

protected:
    virtual ~UIUnknown();

private:
    UIUnknown(const UIUnknown &);
    UIUnknown &operator=(const UIUnknown &);
    UINarrowString mTypeName;
};

#endif
