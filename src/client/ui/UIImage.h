// UIImage.h -- the image widget: draws a UIImageStyle (or a plain source canvas) stretched to the widget rectangle.
#ifndef SWG_CLIENT_UI_UIIMAGE_H
#define SWG_CLIENT_UI_UIIMAGE_H

#include "UIWidget.h"

class UIImageStyle;

class UIImage : public UIWidget
{
public:
    static const char *const TypeName;   // "Image"

    struct PropertyName
    {
        static const UILowerString SourceRect;
        static const UILowerString SourceResource;
        static const UILowerString Stretch;
        static const UILowerString Style;
    };

    UIImage();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual UIStyle *GetStyle() const;
    virtual void Render(UICanvas &) const;

    void SetStretch(bool stretch) { mStretch = stretch; }
    bool GetStretch() const { return mStretch; }
    const UICanvas *GetCanvas() const { return mSourceCanvas; }
    void SetSourceRect(const UIRect *);
    bool GetSourceRect(UIRect &) const;
    void SetStyle(UIImageStyle *);
    const UIImageStyle *GetImageStyle() const { return mStyle; }
    void SetCanvas(UICanvas *);
    bool SetSourceResource(const UIString &);
    void AutoSetCanvasRect() const;

protected:
    virtual ~UIImage();

private:
    UIImage(const UIImage &);
    UIImage &operator=(const UIImage &);

    UIImageStyle *mStyle;
    bool mStretch;
    mutable bool mSourceRectSet;
    UICanvas *mSourceCanvas;
    mutable UIPoint mSourcePoint;
    mutable UISize mSourceSize;
    mutable bool mCanvasRectDirty;
};

#endif
