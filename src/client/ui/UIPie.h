// UIPie.h -- the pie widget (the progress pie of the loading pages): "PieValue" (0 .. 1) of a full turn from "PieAngleStart", drawn as a fan of segment images
// around the centre (PieInnerRadiusType Center) or a ring of them outside an inner radius (Fixed / Proportional / Absolute), in the colour and opacity given.
#ifndef SWG_CLIENT_UI_UIPIE_H
#define SWG_CLIENT_UI_UIPIE_H

#include "UIWidget.h"

class UIPieStyle;

class UIPie : public UIWidget
{
public:
    static const char *const TypeName;   // "Pie"

    enum InnerRadiusType { IRT_Center = 0, IRT_Fixed, IRT_Proportional, IRT_Absolute };
    enum SegmentStretchType { SST_None = 0, SST_Stretch, SST_Shrink };
    enum Winding { W_ccw = 0, W_cw };

    struct PropertyName
    {
        static const UILowerString InnerRadiusType, SegmentStretchType, Winding, InnerRadius, InnerRadiusPackInfo, AngleStart, Value, Style, Color, Opacity;
    };

    UIPie();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual void Link();
    virtual UIStyle *GetStyle() const;
    virtual void Render(UICanvas &) const;

    void SetStyle(UIPieStyle *style);
    void SetAngleStart(float angle);
    void SetValue(float value);
    float GetValue() const { return mValue; }
    void SetInnerRadius(long radius, bool updatePackInfo);
    void SetInnerRadiusType(int type);
    void SetSegmentStretchType(int type);
    void SetWinding(int winding);
    int GetSegmentCount() const { return mSegmentCount; }

protected:
    virtual ~UIPie();

private:
    UIPie(const UIPie &);
    UIPie &operator=(const UIPie &);

    void updateAngles();
    void updatePackInfoFromRadius();
    void updateRadiusFromPackInfo();
    void renderFan(UICanvas &canvas) const;
    void renderRing(UICanvas &canvas) const;

    int mInnerRadiusType;
    int mSegmentStretchType;
    int mWinding;
    UIPieStyle *mStyle;
    long mInnerRadius;
    UIPoint mPackInfo;
    float mAngleStart;
    float mAngleEnd;
    float mValue;
    int mSegmentCount;
    float mSegmentAngle;
    UISize mLastSize;
    bool mPackInfoDirty;
    UIColor mColor;
    float mOpacity;
    bool mDirty;
};

#endif
