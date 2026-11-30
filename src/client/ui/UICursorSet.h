// UICursorSet.h -- the numbered cursors of a skin ("0", "1", ... plus "Count"); a widget's CursorSet property points at one.
#ifndef SWG_CLIENT_UI_UICURSORSET_H
#define SWG_CLIENT_UI_UICURSORSET_H

#include "UIBaseObject.h"

class UICursor;

class UICursorSet : public UIBaseObject
{
public:
    static const char *const TypeName;   // "CursorSet"

    struct PropertyName
    {
        static const UILowerString Count;
    };

    UICursorSet();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual void Link();

    UICursor *GetCursor(int index) const;                                      // null out of range
    void SetCursor(int index, UICursor *cursor);                               // ignored out of range
    void SetCount(int count);
    int GetCount() const { return mCount; }

protected:
    virtual ~UICursorSet();

private:
    UICursorSet(const UICursorSet &);
    UICursorSet &operator=(const UICursorSet &);

    UICursor **mCursors;
    int mCount;
};

#endif
