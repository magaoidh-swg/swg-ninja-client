// UIEllipse.cpp -- see UIEllipse.h for the layout.
#include "UIEllipse.h"

#include "UIImageFragment.h"
#include "UIImageFrame.h"
#include "UIImageStyle.h"
#include "UIManager.h"
#include "UIUtils.h"

#include <cmath>

const char *const UIEllipse::TypeName = "Ellipse";                                       // string
const UILowerString UIEllipse::PropertyName::ArcBegin("ArcBegin");
const UILowerString UIEllipse::PropertyName::ArcEnd("ArcEnd");
const UILowerString UIEllipse::PropertyName::InnerRadiusColor("InnerRadiusColor");
const UILowerString UIEllipse::PropertyName::InnerRadiusOpacity("InnerRadiusOpacity");
const UILowerString UIEllipse::PropertyName::Thickness("Thickness");
const UILowerString UIEllipse::PropertyName::OuterThickness("ThicknessOuter");
const UILowerString UIEllipse::PropertyName::CircleSegments("CircleSegments");
const UILowerString UIEllipse::PropertyName::LineSegments("LineSegments");

namespace
{
    const float kPiTwo = 6.2831855f;
    const float kOpacityMin = 0.001953125f;
    const float kAlphaScale = 255.5f;
    const int kDefaultCircleSegments = 0x30;

    // fcos / fsin of an x87 operand: the result keeps the 64 bit mantissa until the next store; a double is the closest host value
    double cosd(float x) { return std::cos(static_cast<double>(x)); }
    double sind(float x) { return std::sin(static_cast<double>(x)); }
    float rounded(double v) { return static_cast<float>(v); }

    // the 24 bit precision x87 arithmetic of the retail client: every operation rounds to a float
    unsigned char alphaByte(float v) { return static_cast<unsigned char>(static_cast<int>(v)); }   // _ftol, the low byte
}

UIEllipse::UIEllipse()
    : mArcBegin(0.0f), mArcEnd(1.0f), mThickness(1.0f), mOuterThickness(0.0f), mHasInnerRadiusColor(false), mInnerRadiusColor(0xff, 0xff, 0xff, 0xff),
      mInnerRadiusOpacity(1.0f), mPercent(1.0f), mLineSegments(0), mCircleSegments(kDefaultCircleSegments), mPointsDirty(true)
{
    mPoints.reserve(static_cast<size_t>(mCircleSegments));
}

UIEllipse::~UIEllipse() {}   // the two vectors, then ~UIImage

bool UIEllipse::IsA(const UITypeID type) const { return type == TUIEllipse || UIImage::IsA(type); }
const char *UIEllipse::GetTypeName() const { return TypeName; }
UIBaseObject *UIEllipse::Clone() const { return new UIEllipse; }

void UIEllipse::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    in.push_back(PropertyName::ArcBegin);
    in.push_back(PropertyName::ArcEnd);
    in.push_back(PropertyName::InnerRadiusColor);
    in.push_back(PropertyName::InnerRadiusOpacity);
    in.push_back(PropertyName::Thickness);
    in.push_back(PropertyName::OuterThickness);
    in.push_back(PropertyName::CircleSegments);
    in.push_back(PropertyName::LineSegments);
    UIImage::GetPropertyNames(in, forCopy);
}

// the points are rebuilt after every property write, handled or not
bool UIEllipse::SetProperty(const UILowerString &name, const UIString &value)
{
    mPointsDirty = true;
    float f = 0.0f;
    if (name == PropertyName::ArcBegin)
    {
        if (!UIUtils::ParseFloat(value, f))
            return false;
        mPointsDirty = true;
        mArcBegin = f;
        return true;
    }
    if (name == PropertyName::ArcEnd)
    {
        if (!UIUtils::ParseFloat(value, f))
            return false;
        mPointsDirty = true;
        mArcEnd = f;
        return true;
    }
    if (name == PropertyName::Thickness)
    {
        if (!UIUtils::ParseFloat(value, f))
            return false;
        mPointsDirty = true;
        mThickness = f;
        return true;
    }
    if (name == PropertyName::OuterThickness)
    {
        if (!UIUtils::ParseFloat(value, f))
            return false;
        mOuterThickness = f;
        return true;
    }
    if (name == PropertyName::InnerRadiusColor)
    {
        mHasInnerRadiusColor = UIUtils::ParseColor(value, mInnerRadiusColor);
        return mHasInnerRadiusColor;
    }
    if (name == PropertyName::InnerRadiusOpacity)
        return UIUtils::ParseFloat(value, mInnerRadiusOpacity);
    if (name == PropertyName::LineSegments)
    {
        int i = 0;
        if (!UIUtils::ParseInteger(value, i))
            return false;
        mLineSegments = i;
        return true;
    }
    if (name == PropertyName::CircleSegments)
    {
        int i = 0;
        if (!UIUtils::ParseInteger(value, i))
            return false;
        mCircleSegments = i;
        return true;
    }
    return UIImage::SetProperty(name, value);
}

bool UIEllipse::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::ArcBegin)
        return UIUtils::FormatFloat(value, mArcBegin);
    if (name == PropertyName::ArcEnd)
        return UIUtils::FormatFloat(value, mArcEnd);
    if (name == PropertyName::Thickness)
        return UIUtils::FormatFloat(value, mThickness);
    if (name == PropertyName::OuterThickness)
        return UIUtils::FormatFloat(value, mOuterThickness);
    if (name == PropertyName::InnerRadiusColor)
        return UIUtils::FormatColor(value, mInnerRadiusColor);
    if (name == PropertyName::InnerRadiusOpacity)
        return UIUtils::FormatFloat(value, mInnerRadiusOpacity);
    if (name == PropertyName::LineSegments)
        return UIUtils::FormatInteger(value, mLineSegments);
    if (name == PropertyName::CircleSegments)
        return UIUtils::FormatInteger(value, mCircleSegments);
    return UIImage::GetProperty(name, value);
}

bool UIEllipse::CanSelect() const { return false; }
bool UIEllipse::WantsMessage(const UIMessage &) const { return false; }
bool UIEllipse::ProcessMessage(const UIMessage &) { return true; }

float UIEllipse::GetArcLength() const { return std::fabs(mArcEnd - mArcBegin); }

// nothing happens only when the widget colour and the inner colour both already equal the new one
void UIEllipse::SetAllColors(const UIColor &c)
{
    if (GetColor() == c && mInnerRadiusColor == c)
        return;
    SetColor(c, false);
    mInnerRadiusColor = c;
    mHasInnerRadiusColor = true;
    mPointsDirty = true;
}

void UIEllipse::SetAllOpacity(float opacity)
{
    if (GetOpacity() != opacity || mInnerRadiusOpacity != opacity)
    {
        SetOpacity(opacity);
        mInnerRadiusOpacity = opacity;
        mPointsDirty = true;
    }
}

void UIEllipse::SetPercent(float percent)
{
    if (mPercent != percent)
    {
        mPercent = percent;
        mPointsDirty = true;
    }
}

void UIEllipse::SetLineSegments(int count)
{
    if (mLineSegments != count)
    {
        mLineSegments = count;
        mPointsDirty = true;
    }
}

// the (empty) UIWidget handlers, then the geometry is stale
void UIEllipse::OnSizeChanged(const UISize &newSize, const UISize &oldSize)
{
    UIWidget::OnSizeChanged(newSize, oldSize);
    mPointsDirty = true;
}

void UIEllipse::OnLocationChanged(const UIPoint &newLocation, const UIPoint &oldLocation)
{
    UIWidget::OnLocationChanged(newLocation, oldLocation);
    mPointsDirty = true;
}

void UIEllipse::Render(UICanvas &canvas) const
{
    RenderDefault(canvas);
    canvas.EnableFiltering(true);       // canvas vtable +0xb0

    // the image style underneath (the same frame / fragment selection as UIImage::Render)
    const UITime animationState = UIManager::gUIManager().GetAnimationState();
    if (const UIImageStyle *const style = GetImageStyle())
    {
        UIImageFrame *frame = nullptr;
        const UIImageFragment *fragment = nullptr;
        if (style->GetFrame(animationState, frame))
            fragment = frame;
        else
            fragment = style->GetFragmentSelf();
        if (fragment && !fragment->IsReadyToRender())
        {
            fragment = nullptr;
            frame = nullptr;
        }
        if (fragment && frame)
            style->Render(*frame, canvas, UIPoint::zero, GetSize());
        else
            style->Render(animationState, canvas, UIPoint::zero, GetSize());
    }

    const float scaleX = static_cast<float>(GetSize().x) * 0.5f;
    const float scaleY = static_cast<float>(GetSize().y) * 0.5f;

    // the visible part of the arc
    float arcBegin, arcEnd;
    const float arcDiff = std::fabs(mArcEnd - mArcBegin);
    if (mArcBegin < mArcEnd)
    {
        arcBegin = mArcBegin;
        arcEnd = arcDiff * mPercent + mArcBegin;
    }
    else
    {
        arcEnd = mArcBegin;
        arcBegin = (1.0f - mPercent) * arcDiff + mArcEnd;
    }

    if (mPointsDirty)
    {
        mPoints.clear();
        mLines.clear();

        if (mCircleSegments != 0)
        {
            const float step = (1.0f / static_cast<float>(mCircleSegments)) * kPiTwo;
            const float innerX = scaleX - mThickness;
            const float innerY = scaleY - mThickness;
            const float outerX = scaleX - mOuterThickness;
            const float outerY = scaleY - mOuterThickness;
            float theta = arcBegin * kPiTwo;
            while (theta < arcEnd * kPiTwo)
            {
                const float ct = rounded(cosd(theta));
                const float st = rounded(sind(theta));
                mPoints.push_back(UIFloatPoint(ct * innerX + scaleX, st * innerY + scaleY));
                mPoints.push_back(UIFloatPoint(ct * outerX + scaleX, st * outerY + scaleY));
                theta = theta + step;
            }
            const float endTheta = kPiTwo * arcEnd;
            const float ct = rounded(cosd(endTheta));
            const float st = rounded(sind(endTheta));
            mPoints.push_back(UIFloatPoint(ct * innerX + scaleX, st * innerY + scaleY));
            mPoints.push_back(UIFloatPoint(ct * outerX + scaleX, st * outerY + scaleY));
        }

        if (mLineSegments != 0)
        {
            const float step = (1.0f / static_cast<float>(mLineSegments * 2)) * kPiTwo;
            const float innerX = scaleX - mThickness;
            const float innerY = scaleY - mThickness;
            const float outerX = scaleX - mOuterThickness;
            const float outerY = scaleY - mOuterThickness;
            // the cosine / sine stay extended (not rounded to a float) until they are multiplied
            float theta = arcBegin * kPiTwo;
            while (theta < arcEnd * kPiTwo)
            {
                const double c = cosd(theta);
                const double s = sind(theta);
                const float p2x = rounded(rounded(c * static_cast<double>(outerX)) + static_cast<double>(scaleX));
                const float p2y = rounded(rounded(static_cast<double>(outerY) * s) + static_cast<double>(scaleY));
                const float p1x = rounded(rounded(c * static_cast<double>(innerX)) + static_cast<double>(scaleX));
                const float p1y = rounded(rounded(s * static_cast<double>(innerY)) + static_cast<double>(scaleY));
                mLines.push_back(UILine(UIFloatPoint(p1x, p1y), UIFloatPoint(p2x, p2y)));
                theta = theta + step;
            }
            const float endTheta = kPiTwo * arcEnd;
            const double c = cosd(endTheta);
            const float s = rounded(sind(endTheta));          // stored as a float before its use
            const float p2x = rounded(rounded(static_cast<double>(outerX) * c) + static_cast<double>(scaleX));
            const float p2y = s * outerY + scaleY;
            const float p1x = rounded(rounded(c * static_cast<double>(innerX)) + static_cast<double>(scaleX));
            const float p1y = s * innerY + scaleY;
            mLines.push_back(UILine(UIFloatPoint(p1x, p1y), UIFloatPoint(p2x, p2y)));
        }
        mPointsDirty = false;
    }

    const size_t pointCount = mPoints.size();
    if (pointCount >= 4)
    {
        const float inverseOpacity = GetOpacity() > kOpacityMin ? 1.0f / GetOpacity() : 0.0f;
        const unsigned char outerAlpha = alphaByte(canvas.GetOpacity() * kAlphaScale);
        const unsigned char innerAlpha = alphaByte(canvas.GetOpacity() * mInnerRadiusOpacity * inverseOpacity * kAlphaScale);
        const UIFloatPoint nullUVs[4] = { UIFloatPoint(0.0f, 0.0f), UIFloatPoint(1.0f, 0.0f), UIFloatPoint(0.0f, 1.0f), UIFloatPoint(1.0f, 1.0f) };
        const UIColor innerBase = mHasInnerRadiusColor ? mInnerRadiusColor : GetColor();

        if (mLineSegments != 0)
        {
            // Colors1: the inner colour; Colors2: the widget colour at the outer alpha
            UIColor colors1[2] = { innerBase, innerBase };
            colors1[0].a = innerAlpha;
            colors1[1].a = innerAlpha;
            UIColor colors2[2] = { GetColor(), GetColor() };
            colors2[0].a = outerAlpha;
            colors2[1].a = outerAlpha;

            for (size_t i = 0; i + 1 < (pointCount >> 1); ++i)
            {
                const UIFloatPoint *p = &mPoints[i * 2];
                float x[4], y[4];
                for (int k = 0; k < 4; ++k)
                {
                    x[k] = p[k].x;
                    y[k] = p[k].y;
                    canvas.Transform(x[k], y[k]);
                }
                const UILine line1(UIFloatPoint(x[0], y[0]), UIFloatPoint(x[2], y[2]));
                canvas.RenderLines(GetCanvas(), 1, &line1, nullUVs, colors2);
                const UILine line2(UIFloatPoint(x[3], y[3]), UIFloatPoint(x[1], y[1]));
                canvas.RenderLines(GetCanvas(), 1, &line2, nullUVs, colors1);
            }

            if (!mLines.empty())
            {
                const UIColor colorsLine[2] = { colors2[0], colors1[0] };
                for (size_t i = 0; i < mLines.size(); ++i)
                {
                    float x1 = mLines[i].p1.x, y1 = mLines[i].p1.y;
                    canvas.Transform(x1, y1);
                    float x2 = mLines[i].p2.x, y2 = mLines[i].p2.y;
                    canvas.Transform(x2, y2);
                    const UILine line(UIFloatPoint(x1, y1), UIFloatPoint(x2, y2));
                    canvas.RenderLines(GetCanvas(), 1, &line, nullUVs, colorsLine);
                }
            }
        }
        else
        {
            // inner, outer, inner, outer
            UIColor colors[4] = { innerBase, GetColor(), innerBase, GetColor() };
            colors[0].a = innerAlpha;
            colors[2].a = innerAlpha;
            colors[1].a = outerAlpha;
            colors[3].a = outerAlpha;

            for (size_t i = 0; i + 1 < (pointCount >> 1); ++i)
            {
                const UIFloatPoint *p = &mPoints[i * 2];
                UIFloatPoint quad[4];
                for (int k = 0; k < 4; ++k)
                {
                    quad[k] = p[k];
                    canvas.Transform(quad[k].x, quad[k].y);
                }
                canvas.RenderQuad(GetCanvas(), quad, nullUVs, colors);
            }
        }
    }
    canvas.EnableFiltering(false);
}
