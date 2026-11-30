// UICursor.h -- a mouse cursor: an image style plus the hot spot inside the picture.  UICursorSet.h holds the numbered cursors of a skin.
#ifndef SWG_CLIENT_UI_UICURSOR_H
#define SWG_CLIENT_UI_UICURSOR_H

#include "UIBaseObject.h"

class UICanvas;
class UIImageStyle;

class UICursor : public UIBaseObject
{
public:
    static const char *const TypeName;   // "Cursor"

    struct PropertyName
    {
        static const UILowerString ImageStyle;
        static const UILowerString HotSpot;
    };

    UICursor();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;

    void Render(UICanvas &canvas, const UIPoint &location) const;              // the image style drawn at time 0
    void SetImageStyle(UIImageStyle *style);
    UIImageStyle *GetImageStyle() const { return mImageStyle; }
    UISize GetSize() const;
    long GetWidth() const;
    long GetHeight() const;
    const UIPoint &GetHotSpot() const { return mHotSpot; }
    void SetHotSpot(const UIPoint &p) { mHotSpot = p; }

protected:
    virtual ~UICursor();

private:
    UICursor(const UICursor &);
    UICursor &operator=(const UICursor &);

    UIImageStyle *mImageStyle;
    UIPoint mHotSpot;
};

#endif
