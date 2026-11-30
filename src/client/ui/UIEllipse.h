// UIEllipse.h -- the ring / pie widget: an image widget that additionally draws a ring (or a pie) as a strip of quads, or as a fan of lines, between an
// inner and an outer ellipse inscribed in the widget rectangle, over an arc of the circle.  The installed UI uses it for the HUD gauges (health / action /
// mind bars of the radar and the target window) and the radial cooldown rings.
#ifndef SWG_CLIENT_UI_UIELLIPSE_H
#define SWG_CLIENT_UI_UIELLIPSE_H

#include "UICanvas.h"
#include "UIImage.h"

#include <vector>

class UIEllipse : public UIImage
{
public:
    static const char *const TypeName;   // "Ellipse"

    struct PropertyName
    {
        static const UILowerString ArcBegin;
        static const UILowerString ArcEnd;
        static const UILowerString InnerRadiusColor;
        static const UILowerString InnerRadiusOpacity;
        static const UILowerString Thickness;
        static const UILowerString OuterThickness;
        static const UILowerString CircleSegments;
        static const UILowerString LineSegments;
    };

    UIEllipse();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual bool CanSelect() const;
    virtual bool WantsMessage(const UIMessage &) const;
    virtual bool ProcessMessage(const UIMessage &);
    virtual void Render(UICanvas &) const;
    virtual void OnSizeChanged(const UISize &newSize, const UISize &oldSize);
    virtual void OnLocationChanged(const UIPoint &newLocation, const UIPoint &oldLocation);

    float GetArcBegin() const { return mArcBegin; }                               // units are 0 - 1, 12 o'clock = 0 (the arc runs clockwise in widget space)
    void SetArcBegin(float v) { mArcBegin = v; mPointsDirty = true; }
    float GetArcEnd() const { return mArcEnd; }
    void SetArcEnd(float v) { mArcEnd = v; mPointsDirty = true; }
    float GetArcLength() const;                                                   // end - begin
    float GetThickness() const { return mThickness; }
    void SetThickness(float v) { mThickness = v; mPointsDirty = true; }
    float GetOuterThickness() const { return mOuterThickness; }
    void SetOuterThickness(float v) { mOuterThickness = v; mPointsDirty = true; }
    const UIColor &GetInnerRadiusColor() const { return mInnerRadiusColor; }
    void SetInnerRadiusColor(const UIColor &c) { mInnerRadiusColor = c; mHasInnerRadiusColor = true; }
    float GetInnerRadiusOpacity() const { return mInnerRadiusOpacity; }
    void SetInnerRadiusOpacity(float v) { mInnerRadiusOpacity = v; }
    void SetAllColors(const UIColor &c);
    void SetAllOpacity(float opacity);
    void SetPercent(float percent);                                               // purely dynamic: not a property
    float GetPercent() const { return mPercent; }
    void SetLineSegments(int count);
    int GetLineSegments() const { return mLineSegments; }
    int GetCircleSegments() const { return mCircleSegments; }

    // the vertices / lines built by the last Render (tests)
    const std::vector<UIFloatPoint> &GetPoints() const { return mPoints; }
    const std::vector<UILine> &GetLines() const { return mLines; }

protected:
    virtual ~UIEllipse();

private:
    UIEllipse(const UIEllipse &);
    UIEllipse &operator=(const UIEllipse &);

    float mArcBegin;
    float mArcEnd;
    float mThickness;
    float mOuterThickness;
    bool mHasInnerRadiusColor;
    UIColor mInnerRadiusColor;
    float mInnerRadiusOpacity;
    float mPercent;
    int mLineSegments;
    int mCircleSegments;
    mutable bool mPointsDirty;
    mutable std::vector<UIFloatPoint> mPoints;
    mutable std::vector<UILine> mLines;
};

#endif
