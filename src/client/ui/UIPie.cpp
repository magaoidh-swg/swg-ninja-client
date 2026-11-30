// UIPie.cpp -- see UIPie.h.
#include "UIPie.h"

#include "UICanvas.h"
#include "UIImageStyle.h"
#include "UIPalette.h"
#include "UIPieStyle.h"
#include "UIUtils.h"

#include <cmath>
#include <cwctype>
#include <vector>

const char *const UIPie::TypeName = "Pie";   // string pointer

const UILowerString UIPie::PropertyName::InnerRadiusType("PieInnerRadiusType");
const UILowerString UIPie::PropertyName::SegmentStretchType("PieSegmentStretchType");
const UILowerString UIPie::PropertyName::Winding("PieWinding");
const UILowerString UIPie::PropertyName::InnerRadius("PieInnerRadius");
const UILowerString UIPie::PropertyName::InnerRadiusPackInfo("PieInnerRadiusPackInfo");
const UILowerString UIPie::PropertyName::AngleStart("PieAngleStart");
const UILowerString UIPie::PropertyName::Value("PieValue");
const UILowerString UIPie::PropertyName::Style("Style");
const UILowerString UIPie::PropertyName::Color("PieColor");
const UILowerString UIPie::PropertyName::Opacity("PieOpacity");

namespace
{
    const float kTwoPi = 2.0f * 3.1415927f;

    // the enum names: a value matches when the text is a case insensitive prefix of the name
    bool parseEnum(const UIString &value, const char *const *names, int count, int &out)
    {
        if (value.empty())
            return false;
        for (int i = 0; i < count; ++i)
        {
            const char *const name = names[i];
            size_t n = 0;
            while (name[n])
                ++n;
            if (value.size() > n)
                continue;
            bool same = true;
            for (size_t k = 0; k < value.size() && same; ++k)
                same = std::towlower(static_cast<wint_t>(value[k])) == std::towlower(static_cast<wint_t>(static_cast<unsigned char>(name[k])));
            if (same)
            {
                out = i;
                return true;
            }
        }
        return false;
    }

    const char *const kInnerRadiusTypes[] = { "Center", "Fixed", "Proportional", "Absolute" };
    const char *const kStretchTypes[] = { "None", "Stretch", "Shrink" };
    const char *const kWindings[] = { "ccw", "cw" };

    int smallerSide(const UISize &size) { return size.y <= size.x ? size.y : size.x; }
}

UIPie::UIPie()
: UIWidget(),
  mInnerRadiusType(IRT_Center),
  mSegmentStretchType(SST_None),
  mWinding(W_ccw),
  mStyle(nullptr),
  mInnerRadius(0),
  mPackInfo(1, 1),
  mAngleStart(0.0f),
  mAngleEnd(1.2f),                                                               // 0x3f99999a
  mValue(0.7f),                                                                  // 0x3f333333
  mSegmentCount(0),
  mSegmentAngle(0.0f),
  mLastSize(0, 0),
  mPackInfoDirty(false),
  mColor(UIColor::white),
  mOpacity(1.0f),
  mDirty(true)
{
}

UIPie::~UIPie()
{
    SetStyle(nullptr);
}

bool UIPie::IsA(const UITypeID type) const { return type == TUIPie || UIWidget::IsA(type); }   // 0x28, then the widget's 0x0b / 0
const char *UIPie::GetTypeName() const { return TypeName; }
UIBaseObject *UIPie::Clone() const { return new UIPie; }
UIStyle *UIPie::GetStyle() const { return mStyle; }

void UIPie::GetLinkPropertyNames(UIPropertyNameVector &in) const
{
    in.push_back(PropertyName::Style);
    UIWidget::GetLinkPropertyNames(in);
}

void UIPie::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    UIPalette::AppendPropertyNames(TUIPie, in);                                   // "PalPie"
    in.push_back(PropertyName::InnerRadiusType);
    in.push_back(PropertyName::SegmentStretchType);
    in.push_back(PropertyName::Winding);
    in.push_back(PropertyName::InnerRadius);
    in.push_back(PropertyName::InnerRadiusPackInfo);
    in.push_back(PropertyName::AngleStart);
    in.push_back(PropertyName::Value);
    in.push_back(PropertyName::Style);
    in.push_back(PropertyName::Color);
    in.push_back(PropertyName::Opacity);
    UIWidget::GetPropertyNames(in, forCopy);
}

bool UIPie::SetProperty(const UILowerString &name, const UIString &value)
{
    int e = 0;
    if (name == PropertyName::InnerRadiusType)
    {
        if (!parseEnum(value, kInnerRadiusTypes, 4, e))
            return false;
        SetInnerRadiusType(e);
        return true;
    }
    if (name == PropertyName::SegmentStretchType)
    {
        if (!parseEnum(value, kStretchTypes, 3, e))
            return false;
        SetSegmentStretchType(e);
        return true;
    }
    if (name == PropertyName::Winding)
    {
        if (!parseEnum(value, kWindings, 2, e))
            return false;
        SetWinding(e);
        return true;
    }
    if (name == PropertyName::InnerRadius)
    {
        long radius = 0;
        if (!UIUtils::ParseLong(value, radius))
            return false;
        SetInnerRadius(radius, true);
        return true;
    }
    if (name == PropertyName::InnerRadiusPackInfo)
    {
        if (!UIUtils::ParsePoint(value, mPackInfo))
            return false;
        updateRadiusFromPackInfo();
        return true;
    }
    if (name == PropertyName::AngleStart)
    {
        float angle = 0.0f;
        if (!UIUtils::ParseFloat(value, angle))
            return false;
        SetAngleStart(angle);
        return true;
    }
    if (name == PropertyName::Value)
    {
        float v = 0.0f;
        if (!UIUtils::ParseFloat(value, v))
            return false;
        SetValue(v);
        return true;
    }
    if (name == PropertyName::Style)
    {
        UIBaseObject *const object = GetObjectFromPath(UIUnicode::wideToNarrow(value).c_str(), TUIPieStyle);
        if (object || value.empty())
        {
            SetStyle(static_cast<UIPieStyle *>(object));
            return UIWidget::SetProperty(name, value) || true;                    // keeps the link text
        }
        return UIWidget::SetProperty(name, value);
    }
    else if (name == PropertyName::Color)
        return UIUtils::ParseColor(value, mColor);
    else if (name == PropertyName::Opacity)
        return UIUtils::ParseFloat(value, mOpacity);
    UIPalette::TrySetProperty(*this, name, value);                                 // PalPie sets PieColor (the result is ignored)
    return UIWidget::SetProperty(name, value);
}

bool UIPie::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::InnerRadiusType)
    {
        value = UIUnicode::narrowToWide(kInnerRadiusTypes[mInnerRadiusType]);
        return true;
    }
    if (name == PropertyName::SegmentStretchType)
    {
        value = UIUnicode::narrowToWide(kStretchTypes[mSegmentStretchType]);
        return true;
    }
    if (name == PropertyName::Winding) { value = UIUnicode::narrowToWide(kWindings[mWinding]); return false; }   // the original writes the text but answers false
    if (name == PropertyName::InnerRadius) return UIUtils::FormatLong(value, mInnerRadius);
    if (name == PropertyName::InnerRadiusPackInfo) return UIUtils::FormatPoint(value, mPackInfo);
    if (name == PropertyName::AngleStart) return UIUtils::FormatFloat(value, mAngleStart);
    if (name == PropertyName::Value) return UIUtils::FormatFloat(value, mValue);
    if (name == PropertyName::Color) return UIUtils::FormatColor(value, mColor);
    if (name == PropertyName::Opacity) return UIUtils::FormatFloat(value, mOpacity);
    if (name == PropertyName::Style && mStyle)
    {
        GetPathTo(value, mStyle);
        return true;
    }
    return UIWidget::GetProperty(name, value);
}

void UIPie::Link()
{
    UIWidget::Link();
    if (mStyle)
    {
        mStyle->Link();
        mDirty = true;
    }
}

void UIPie::SetStyle(UIPieStyle *style)
{
    if (style == mStyle)
        return;
    if (style)
        style->Attach(this);
    if (mStyle)
        mStyle->Detach(this);
    mStyle = style;
    mDirty = true;
}

void UIPie::SetAngleStart(float angle)
{
    if (mAngleStart != angle)
    {
        mAngleStart = angle;
        mDirty = true;
    }
}

void UIPie::SetValue(float value)
{
    if (mValue != value)
    {
        mValue = value;
        mDirty = true;
    }
}

void UIPie::SetInnerRadius(long radius, bool updatePackInfo)
{
    if (mInnerRadius == radius)
        return;
    mInnerRadius = radius;
    if (updatePackInfo)
        mPackInfoDirty = true;
    mDirty = true;
}

void UIPie::SetInnerRadiusType(int type)
{
    if (mInnerRadiusType != type)
    {
        mInnerRadiusType = type;
        mPackInfoDirty = true;
        mDirty = true;
    }
}

void UIPie::SetSegmentStretchType(int type)
{
    if (mSegmentStretchType != type)
    {
        mSegmentStretchType = type;
        mDirty = true;
    }
}

void UIPie::SetWinding(int winding)
{
    if (mWinding != winding)
    {
        mWinding = winding;
        mDirty = true;
    }
}

// the end angle, the segment count and the angle of one segment
void UIPie::updateAngles()
{
    mDirty = false;
    float sweep = mValue * 3.1415927f;
    sweep = sweep + sweep;
    mAngleEnd = mWinding == W_ccw ? sweep + mAngleStart : mAngleStart - sweep;
    if (!mStyle)
        return;
    mStyle->UpdateIfDirty();                                                       // when the style is dirty
    const float segment = mStyle->GetSegmentAngle();
    if (!(0.0f < segment))
        return;
    const float range = mAngleEnd - mAngleStart;
    const int count = UIFtol(static_cast<double>(std::fabs(range)) / static_cast<double>(segment));
    switch (mSegmentStretchType)
    {
    case SST_None:
        mSegmentCount = count;
        mSegmentAngle = segment;
        break;
    case SST_Stretch:
        mSegmentCount = count;
        mSegmentAngle = count ? range / static_cast<float>(count) : 0.0f;
        break;
    case SST_Shrink:
        mSegmentCount = count + 1;
        mSegmentAngle = range / static_cast<float>(count + 1);
        break;
    default:
        break;
    }
}

// the pack info follows the inner radius of the type
void UIPie::updatePackInfoFromRadius()
{
    UISize size(0, 0);
    GetScrollExtent(size);
    switch (mInnerRadiusType)
    {
    case IRT_Center: mPackInfo = UIPoint(1, 1); break;
    case IRT_Fixed: mPackInfo.x = mInnerRadius; break;
    case IRT_Proportional: mPackInfo = UIPoint(mInnerRadius, smallerSide(size) / 2); break;
    case IRT_Absolute: mPackInfo.x = smallerSide(size) / 2 - mInnerRadius; break;
    default: break;
    }
}

// the inner radius follows the pack info of the type
void UIPie::updateRadiusFromPackInfo()
{
    UISize size(0, 0);
    GetScrollExtent(size);
    switch (mInnerRadiusType)
    {
    case IRT_Center: SetInnerRadius(0, false); break;
    case IRT_Fixed: SetInnerRadius(mPackInfo.x, false); break;
    case IRT_Proportional:
        if (mPackInfo.y != 0)
            SetInnerRadius(((smallerSide(size) / 2) * mPackInfo.x) / mPackInfo.y, false);
        break;
    case IRT_Absolute: SetInnerRadius(smallerSide(size) / 2 - mPackInfo.x, false); break;
    default: break;
    }
}

void UIPie::Render(UICanvas &canvas) const
{
    UIPie *const self = const_cast<UIPie *>(this);
    if (mDirty)
        self->updateAngles();
    RenderDefault(canvas);
    UISize size(0, 0);
    GetScrollExtent(size);
    if (mPackInfoDirty)
    {
        self->updatePackInfoFromRadius();
        self->mPackInfoDirty = true;                                               // the original leaves the flag set
    }
    if (mLastSize.x != size.x || mLastSize.y != size.y)
    {
        self->mLastSize = size;
        self->updateRadiusFromPackInfo();
    }
    // the pie's opacity and colour on top of the canvas state (restored by the caller's state stack)
    canvas.PushState();
    canvas.ModifyOpacity(mOpacity);
    canvas.ModifyColor(mColor);
    if (mInnerRadiusType == IRT_Center)
        renderFan(canvas);
    else
        renderRing(canvas);
    canvas.PopState();
}

namespace
{
    UIFloatPoint onCircle(const UICanvas &canvas, float cx, float cy, float radius, float angle)
    {
        float x = std::cos(angle) * radius + cx;
        float y = std::sin(angle) * radius + cy;
        canvas.Transform(x, y);
        return UIFloatPoint(x, y);
    }
}

// one triangle per segment from the centre; the texture is the segment image with the centre at the middle of its inner edge
void UIPie::renderFan(UICanvas &canvas) const
{
    if (!mStyle || mSegmentCount == 0 || !mStyle->GetImageStyle())
        return;
    UISize size(0, 0);
    GetScrollExtent(size);
    const float cx = static_cast<float>(size.x / 2);
    const float cy = static_cast<float>(size.y / 2);
    const float radius = static_cast<float>(smallerSide(size) / 2);
    mStyle->UpdateIfDirty();

    float angle = mAngleStart;
    UIFloatPoint previous = onCircle(canvas, cx, cy, radius, angle);
    float ccx = cx, ccy = cy;
    canvas.Transform(ccx, ccy);
    const UIFloatPoint center(ccx, ccy);
    const UIFloatPoint centerUv((mStyle->GetOuterLeft().x + mStyle->GetOuterRight().x) * 0.5f, mStyle->GetInnerLeft().y);

    std::vector<UITriangle> triangles;
    std::vector<UITriangle> uvs;
    for (int i = 0; i < mSegmentCount; ++i)
    {
        angle = angle - mSegmentAngle;
        const UIFloatPoint current = onCircle(canvas, cx, cy, radius, angle);
        UITriangle t;
        UITriangle uv;
        t.p1 = center;
        uv.p1 = centerUv;
        if (mWinding == W_ccw)
        {
            t.p2 = current;
            t.p3 = previous;
            uv.p2 = mStyle->GetOuterLeft();
            uv.p3 = mStyle->GetOuterRight();
        }
        else
        {
            t.p2 = previous;
            t.p3 = current;
            uv.p2 = mStyle->GetOuterRight();
            uv.p3 = mStyle->GetOuterLeft();
        }
        previous = current;
        triangles.push_back(t);
        uvs.push_back(uv);
    }
    canvas.RenderTriangles(mStyle->GetImageStyle()->GetSourceCanvas(), static_cast<int>(triangles.size()), &triangles[0], &uvs[0]);
}

// two triangles per segment between the inner radius and the outer edge
void UIPie::renderRing(UICanvas &canvas) const
{
    if (!mStyle || !mStyle->GetImageStyle() || mSegmentCount <= 0)
        return;
    UISize size(0, 0);
    GetScrollExtent(size);
    const float cx = static_cast<float>(size.x / 2);
    const float cy = static_cast<float>(size.y / 2);
    const float outer = static_cast<float>(smallerSide(size) / 2);
    const float inner = static_cast<float>(mInnerRadius);
    mStyle->UpdateIfDirty();

    float angle = mAngleStart;
    UIFloatPoint outerPrevious = onCircle(canvas, cx, cy, outer, angle);
    UIFloatPoint innerPrevious = onCircle(canvas, cx, cy, inner, angle);
    const UIFloatPoint &il = mStyle->GetInnerLeft();
    const UIFloatPoint &ol = mStyle->GetOuterLeft();
    const UIFloatPoint &orr = mStyle->GetOuterRight();
    const UIFloatPoint &ir = mStyle->GetInnerRight();

    std::vector<UITriangle> triangles;
    std::vector<UITriangle> uvs;
    for (int i = 0; i < mSegmentCount; ++i)
    {
        angle = angle - mSegmentAngle;
        const UIFloatPoint outerCurrent = onCircle(canvas, cx, cy, outer, angle);
        const UIFloatPoint innerCurrent = onCircle(canvas, cx, cy, inner, angle);
        UITriangle a, b, ua, ub;
        if (mWinding == W_ccw)
        {
            a.p1 = innerPrevious; a.p2 = outerPrevious; a.p3 = outerCurrent;
            ua.p1 = ir;           ua.p2 = orr;          ua.p3 = ol;
            b.p1 = innerPrevious; b.p2 = outerCurrent;  b.p3 = innerCurrent;
            ub.p1 = ir;           ub.p2 = ol;           ub.p3 = il;
        }
        else
        {
            a.p1 = innerPrevious; a.p2 = outerCurrent;  a.p3 = outerPrevious;
            ua.p1 = il;           ua.p2 = orr;          ua.p3 = ol;
            b.p1 = innerPrevious; b.p2 = innerCurrent;  b.p3 = outerCurrent;
            ub.p1 = il;           ub.p2 = ir;           ub.p3 = orr;
        }
        triangles.push_back(a);
        uvs.push_back(ua);
        triangles.push_back(b);
        uvs.push_back(ub);
        outerPrevious = outerCurrent;
        innerPrevious = innerCurrent;
    }
    canvas.RenderTriangles(mStyle->GetImageStyle()->GetSourceCanvas(), static_cast<int>(triangles.size()), &triangles[0], &uvs[0]);
}
