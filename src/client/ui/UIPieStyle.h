// UIPieStyle.h -- the style of UIPie: the segment image (a trapezoid, wide at the outer edge, "ImageBottomWidth" pixels wide at the inner edge) and the angle one
// segment covers ("ImageSegmentAngle", or derived from the image when "ImageAutoAngle" is on); the four texture corners of the segment follow from the image.
#ifndef SWG_CLIENT_UI_UIPIESTYLE_H
#define SWG_CLIENT_UI_UIPIESTYLE_H

#include "UITypes.h"
#include "UIWidgetStyle.h"

class UICanvas;
class UIImageStyle;

class UIPieStyle : public UIWidgetStyle
{
public:
    static const char *const TypeName;   // "PieStyle"

    struct PropertyName
    {
        static const UILowerString ImageStyle, ImageBottomWidth, ImageSegmentAngle, ImageUvs, ImageAutoAngle;
    };

    UIPieStyle();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;

    void SetImageStyle(UIImageStyle *image);
    void SetImageBottomWidth(long width);
    UIImageStyle *GetImageStyle() const { return mImage; }
    float GetSegmentAngle() const { return mSegmentAngle; }

    // when dirty: the segment angle (auto) and the corners
    void UpdateIfDirty();
    // the texture corners, valid after UpdateIfDirty
    const UIFloatPoint &GetInnerLeft() const { return mCorners[0]; }              // +0x50
    const UIFloatPoint &GetOuterLeft() const { return mCorners[1]; }              // +0x58
    const UIFloatPoint &GetOuterRight() const { return mCorners[2]; }             // +0x60
    const UIFloatPoint &GetInnerRight() const { return mCorners[3]; }             // +0x68

protected:
    virtual ~UIPieStyle();

private:
    UIPieStyle(const UIPieStyle &);
    UIPieStyle &operator=(const UIPieStyle &);

    UIImageStyle *mImage;
    float mSegmentAngle;
    long mBottomWidth;
    UIFloatPoint mCorners[4];
    bool mAutoAngle;
    bool mDirty;
};

#endif
