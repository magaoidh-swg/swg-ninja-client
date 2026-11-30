// UITabSetStyle.h -- the images a UITabSet draws with: active / inactive tab start cap, background and end cap, and the nine body pieces.
#ifndef SWG_CLIENT_UIMENU_UITABSETSTYLE_H
#define SWG_CLIENT_UIMENU_UITABSETSTYLE_H

#include "UIWidgetStyle.h"

class UIImageStyle;

class UITabSetStyle : public UIWidgetStyle
{
public:
    static const char *const TypeName;   // "UITabSetStyle"

    enum Image
    {
        ActiveTabStartCap = 0, ActiveTabBackground, ActiveTabEndCap, InactiveTabStartCap, InactiveTabBackground, InactiveTabEndCap,
        BodyTopLeft, BodyTop, BodyTopRight, BodyRight, BodyBottomRight, BodyBottom, BodyBottomLeft, BodyLeft, BodyFill,
        LastImage
    };

    struct PropertyName
    {
        static const UILowerString ActiveTabStartCap, ActiveTabBackground, ActiveTabEndCap, InactiveTabStartCap, InactiveTabBackground,
            InactiveTabEndCap, BodyTopLeft, BodyTop, BodyTopRight, BodyRight, BodyBottomRight, BodyBottom, BodyBottomLeft, BodyLeft, BodyFill, Layout;
    };

    UITabSetStyle();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;

    void SetImage(Image, UIImageStyle *);
    UIImageStyle *GetImage(Image image) const { return mImages[image]; }

protected:
    virtual ~UITabSetStyle();

private:
    UITabSetStyle(const UITabSetStyle &);
    UITabSetStyle &operator=(const UITabSetStyle &);

    static bool LookupImageByName(const UILowerString &name, Image &image);

    UIImageStyle *mImages[LastImage];
};

#endif
