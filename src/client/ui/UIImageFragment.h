// UIImageFragment.h -- a rectangle of a source canvas (texture) plus placement offsets; the unit UIImageStyle / UIImageFrame draw.
#ifndef SWG_CLIENT_UI_UIIMAGEFRAGMENT_H
#define SWG_CLIENT_UI_UIIMAGEFRAGMENT_H

#include "UIBaseObject.h"

class UICanvas;

class UIImageFragment : public UIBaseObject
{
public:
    static const char *const TypeName;   // "ImageFragment"

    struct PropertyName
    {
        static const UILowerString Offset;
        static const UILowerString OffsetProportional;
        static const UILowerString SourceRect;
        static const UILowerString SourceResource;      // the string "Source"
    };

    UIImageFragment();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual void Render(UICanvas &) const;
    virtual void Render(UICanvas &, const UISize &size) const;

    const UISize &GetSize() const { return mSize; }
    void SetSize(const UIPoint &s) { mSize = s; }
    void SetSize(UIScalar x, UIScalar y) { mSize.x = x; mSize.y = y; }
    long GetWidth() const { return mSize.x; }
    long GetHeight() const { return mSize.y; }
    void SetOffset(const UIPoint &o) { mOffset = o; }
    UIPoint GetOffset() const { return mOffset; }
    UICanvas *GetCanvas() const { return mSourceCanvas; }
    UIRect GetSourceRect() const { return UIRect(mOffset + mSourcePoint, mSize); }

    void SetCanvas(UICanvas *);
    void SetSourceRect(const UIRect &);
    bool SetSourceResource(const UIString &);
    bool IsReadyToRender() const { return mSourceCanvas && mSourceRectSet; }

protected:
    virtual ~UIImageFragment();

private:
    UIImageFragment(const UIImageFragment &);
    UIImageFragment &operator=(const UIImageFragment &);

    UICanvas *mSourceCanvas;
    UIPoint mSourcePoint;
    UISize mSize;
    UIPoint mOffset;
    UIPoint mOffsetProportional;
    bool mSourceRectSet;
};

#endif
