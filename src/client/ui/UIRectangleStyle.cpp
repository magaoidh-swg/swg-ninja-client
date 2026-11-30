// UIRectangleStyle.cpp -- see UIRectangleStyle.h. The x87 sequences of the original run in 24-bit precision (the retail client sets it), which makes
// every int -> float -> divide chain below equal to the single precision expression written here.
#include "UIRectangleStyle.h"

#include "UICanvas.h"
#include "UIImageStyle.h"
#include "UIPalette.h"
#include "UIUtils.h"
#include "UIWidget.h"

#include <cstdlib>
#include <cwctype>

const char *const UIRectangleStyle::TypeName = "RectangleStyle";   // string pointer

// the static UILowerString initialisers..
#define UI_RS_NAME(n) const UILowerString UIRectangleStyle::PropertyName::n(#n)
UI_RS_NAME(North);
UI_RS_NAME(NorthStretch);
UI_RS_NAME(NorthShrink);
UI_RS_NAME(NorthEast);
UI_RS_NAME(NorthWest);
UI_RS_NAME(South);
UI_RS_NAME(SouthStretch);
UI_RS_NAME(SouthShrink);
UI_RS_NAME(SouthEast);
UI_RS_NAME(SouthWest);
UI_RS_NAME(East);
UI_RS_NAME(EastStretch);
UI_RS_NAME(EastShrink);
UI_RS_NAME(West);
UI_RS_NAME(WestStretch);
UI_RS_NAME(WestShrink);
UI_RS_NAME(Center);
UI_RS_NAME(CenterStretchH);
UI_RS_NAME(CenterStretchV);
UI_RS_NAME(CenterShrinkH);
UI_RS_NAME(CenterShrinkV);
UI_RS_NAME(Color);
UI_RS_NAME(Opacity);
UI_RS_NAME(RemainderVertical);
UI_RS_NAME(RemainderHorizontal);
UI_RS_NAME(OpacityRelativeMin);
#undef UI_RS_NAME

namespace
{
    typedef UIRectangleStyle::PropertyName StyleProperty;

    // property name -> fragment slot (F_Count when the name is not a fragment)
    int fragmentIndex(const UILowerString &n)
    {
        if (n == StyleProperty::North) return UIRectangleStyle::F_North;
        if (n == StyleProperty::NorthEast) return UIRectangleStyle::F_NorthEast;
        if (n == StyleProperty::NorthWest) return UIRectangleStyle::F_NorthWest;
        if (n == StyleProperty::South) return UIRectangleStyle::F_South;
        if (n == StyleProperty::SouthEast) return UIRectangleStyle::F_SouthEast;
        if (n == StyleProperty::SouthWest) return UIRectangleStyle::F_SouthWest;
        if (n == StyleProperty::East) return UIRectangleStyle::F_East;
        if (n == StyleProperty::West) return UIRectangleStyle::F_West;
        if (n == StyleProperty::Center) return UIRectangleStyle::F_Center;
        return UIRectangleStyle::F_Count;
    }

    // property name -> stretch bit (6 when the name is none of them)
    int stretchIndex(const UILowerString &n)
    {
        if (n == StyleProperty::NorthStretch) return 0;
        if (n == StyleProperty::SouthStretch) return 1;
        if (n == StyleProperty::EastStretch) return 2;
        if (n == StyleProperty::WestStretch) return 3;
        if (n == StyleProperty::CenterStretchH) return 4;
        if (n == StyleProperty::CenterStretchV) return 5;
        return 6;
    }

    // property name -> shrink bit (6 when the name is none of them)
    int shrinkIndex(const UILowerString &n)
    {
        if (n == StyleProperty::NorthShrink) return 0;
        if (n == StyleProperty::SouthShrink) return 1;
        if (n == StyleProperty::EastShrink) return 2;
        if (n == StyleProperty::WestShrink) return 3;
        if (n == StyleProperty::CenterShrinkH) return 4;
        if (n == StyleProperty::CenterShrinkV) return 5;
        return 6;
    }

    const char16_t *const kRemainderNames[3] = { u"None", u"Front", u"Back" };   // the UIString globals

    // the value must be a non-empty case-insensitive PREFIX of one of the three names (tested in the order None, Front, Back)
    bool parseRemainder(const UIString &value, int &out)
    {
        const size_t length = value.size();
        for (int i = 0; i < 3; ++i)
        {
            const UIString name(kRemainderNames[i]);
            if (length == 0 || length > name.size())
                continue;
            bool match = true;
            for (size_t c = 0; c < length && match; ++c)
                match = std::towlower(static_cast<wint_t>(value[c])) == std::towlower(static_cast<wint_t>(name[c]));
            if (match)
            {
                out = i;
                return true;
            }
        }
        return false;
    }

    // the value is left untouched for anything but 0, 1, 2; the result is always true
    bool formatRemainder(UIString &out, int remainder)
    {
        if (remainder >= 0 && remainder <= 2)
            out.assign(kRemainderNames[remainder]);
        return true;
    }

    inline void setBit(unsigned int &bits, int index, bool value)
    {
        if (value)
            bits |= (1u << index);
        else
            bits &= ~(1u << index);
    }

    inline int absInt(int v) { return v < 0 ? -v : v; }

    // draws `style` repeated over the rectangle (origin, size). countX / countY are the number of tiles per axis (0 = as many as fit
    // at least one); the remainder of the division is folded into the first or last tile, which is then scaled (shrink flags) or clipped by the
    // source scale. The canvas source scale selects what part / how much of the image style is drawn. remainderX / remainderY: 1 = the first tile
    // takes the remainder, 2 = the last one. (Like the original, the row height of a "first" remainder row stays in effect for the later rows.)
    void renderTiled(const UIImageStyle &style, UITime time, UICanvas &canvas, const UIPoint &origin, const UISize &size, int countX, int countY,
                     bool shrinkX, bool shrinkY, int remainderX, int remainderY)
    {
        const UISize &styleSize = style.GetSize();
        const int sw = styleSize.x, sh = styleSize.y;
        const int aw = absInt(sw), ah = absInt(sh);
        if (aw == 0 || ah == 0)
            return;
        const int W = size.x, H = size.y;
        if (W == 0 || H == 0)
            return;

        if (countX == 0)
        {
            const int fit = W / aw;
            countX = fit > 1 ? fit : 1;
        }
        if (countY == 0)
        {
            const int fit = H / ah;
            countY = fit > 1 ? fit : 1;
        }

        const int tileW = (W - W % countX) / countX;
        const int tileH = (H - H % countY) / countY;
        const int lastW = tileW + W % countX;     // the tile that takes the remainder
        const int lastH = tileH + H % countY;

        float scaleLastX = 1.0f, scaleLastY = 1.0f;   // [0x18] / [0x1c]
        float scaleTileX = 1.0f, scaleTileY = 1.0f;   // [0x30] / [0x34]
        if (sw < 0)
        {
            scaleTileX = -1.0f;
            scaleLastX = -1.0f;
        }
        else if (sh < 0)
        {
            scaleLastY = -1.0f;
            scaleTileY = -1.0f;
        }

        if (shrinkX ? (lastW != sw) : (lastW > aw))
            scaleLastX = static_cast<float>(sw) / static_cast<float>(lastW);
        if (shrinkY ? (lastH != sh) : (lastH > ah))
            scaleLastY = static_cast<float>(sh) / static_cast<float>(lastH);
        if (tileH != ah)
            scaleTileY = static_cast<float>(sh) / static_cast<float>(tileH);
        if (tileW != aw)
            scaleTileX = static_cast<float>(sw) / static_cast<float>(tileW);

        UIPoint location(origin.x, origin.y);
        UISize drawSize(tileW, tileH);
        float rowScaleY = scaleTileY;

        canvas.EnableFiltering(true);
        for (int y = 0; y < countY; ++y)
        {
            drawSize.x = tileW;
            if (remainderY == 1)
            {
                if (y == 0)
                {
                    drawSize.y = lastH;
                    rowScaleY = scaleLastY;
                }
            }
            else if (remainderY == 2 && y == countY - 1)
            {
                drawSize.y = lastH;
                rowScaleY = scaleLastY;
            }
            canvas.SetSourceScale(scaleTileX, rowScaleY);
            for (int x = 0; x < countX; ++x)
            {
                if (remainderX == 1)
                {
                    if (x == 0)
                    {
                        drawSize.x = lastW;
                        canvas.SetSourceScale(scaleLastX, rowScaleY);
                    }
                    else if (x == 1)
                    {
                        drawSize.x = tileW;
                        canvas.SetSourceScale(scaleTileX, rowScaleY);
                    }
                }
                else if (remainderX == 2 && x == countX - 1)
                {
                    drawSize.x = lastW;
                    canvas.SetSourceScale(scaleLastX, rowScaleY);
                }
                style.Render(time, canvas, location, drawSize);
                location.x += drawSize.x;
            }
            location.y += drawSize.y;
            location.x = origin.x;
        }
        canvas.SetSourceScale(1.0f, 1.0f);
        canvas.EnableFiltering(false);
    }

    // the corner part of UIRectangleStyle::Render: the corner image style is drawn at `location` squeezed into `size`
    void renderCorner(const UIImageStyle &style, UITime time, UICanvas &canvas, const UIPoint &location, const UISize &size)
    {
        float scaleX = 1.0f, scaleY = 1.0f;
        if (size.x != style.GetWidth())
            scaleX = static_cast<float>(style.GetWidth()) / static_cast<float>(size.x);
        if (size.y != style.GetHeight())
            scaleY = static_cast<float>(style.GetHeight()) / static_cast<float>(size.y);
        canvas.SetSourceScale(scaleX, scaleY);
        style.Render(time, canvas, location, size);
    }
}

UIRectangleStyle::UIRectangleStyle()
    : mStretch(0x3f), mShrink(0x3f), mColor(UIColor::white), mOpacity(1.0f), mRemainderHorizontal(R_Back), mRemainderVertical(R_Back), mOpacityRelativeMin(0.0f)
{
    for (int i = 0; i < F_Count; ++i)
        mFragments[i] = nullptr;
}

UIRectangleStyle::~UIRectangleStyle()
{
    for (int i = 0; i < F_Count; ++i)
        SetFragment(i, nullptr);
}

bool UIRectangleStyle::IsA(const UITypeID type) const { return type == TUIRectangleStyle || type == TUIStyle || type == TUIObject; }
const char *UIRectangleStyle::GetTypeName() const { return TypeName; }
UIBaseObject *UIRectangleStyle::Clone() const { return new UIRectangleStyle; }

void UIRectangleStyle::SetFragment(int index, UIImageStyle *fragment)
{
    if (fragment)
        fragment->Attach(this);
    if (mFragments[index])
        mFragments[index]->Detach(this);
    mFragments[index] = fragment;
}

// the original lists the stretch / shrink names here too
void UIRectangleStyle::GetLinkPropertyNames(UIPropertyNameVector &in) const
{
    in.push_back(PropertyName::North);
    in.push_back(PropertyName::NorthStretch);
    in.push_back(PropertyName::NorthShrink);
    in.push_back(PropertyName::NorthEast);
    in.push_back(PropertyName::NorthWest);
    in.push_back(PropertyName::South);
    in.push_back(PropertyName::SouthStretch);
    in.push_back(PropertyName::SouthShrink);
    in.push_back(PropertyName::SouthEast);
    in.push_back(PropertyName::SouthWest);
    in.push_back(PropertyName::East);
    in.push_back(PropertyName::EastStretch);
    in.push_back(PropertyName::EastShrink);
    in.push_back(PropertyName::West);
    in.push_back(PropertyName::WestStretch);
    in.push_back(PropertyName::WestShrink);
    in.push_back(PropertyName::Center);
    in.push_back(PropertyName::CenterStretchH);
    in.push_back(PropertyName::CenterStretchV);
    in.push_back(PropertyName::CenterShrinkH);
    in.push_back(PropertyName::CenterShrinkV);
    UIStyle::GetLinkPropertyNames(in);
}

void UIRectangleStyle::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    UIPalette::AppendPropertyNames(TUIRectangleStyle, in);   // PalColor
    in.push_back(PropertyName::North);
    in.push_back(PropertyName::NorthStretch);
    in.push_back(PropertyName::NorthShrink);
    in.push_back(PropertyName::NorthEast);
    in.push_back(PropertyName::NorthWest);
    in.push_back(PropertyName::South);
    in.push_back(PropertyName::SouthStretch);
    in.push_back(PropertyName::SouthShrink);
    in.push_back(PropertyName::SouthEast);
    in.push_back(PropertyName::SouthWest);
    in.push_back(PropertyName::East);
    in.push_back(PropertyName::EastStretch);
    in.push_back(PropertyName::EastShrink);
    in.push_back(PropertyName::West);
    in.push_back(PropertyName::WestStretch);
    in.push_back(PropertyName::WestShrink);
    in.push_back(PropertyName::Center);
    in.push_back(PropertyName::CenterStretchH);
    in.push_back(PropertyName::CenterStretchV);
    in.push_back(PropertyName::CenterShrinkH);
    in.push_back(PropertyName::CenterShrinkV);
    in.push_back(PropertyName::Color);
    in.push_back(PropertyName::Opacity);
    in.push_back(PropertyName::OpacityRelativeMin);
    in.push_back(PropertyName::RemainderVertical);
    in.push_back(PropertyName::RemainderHorizontal);
    UIStyle::GetPropertyNames(in, forCopy);
}

bool UIRectangleStyle::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PropertyName::RemainderHorizontal)
        return parseRemainder(value, mRemainderHorizontal);
    if (name == PropertyName::RemainderVertical)
        return parseRemainder(value, mRemainderVertical);

    const int fragment = fragmentIndex(name);
    if (fragment != F_Count)
    {
        UIBaseObject *object = GetObjectFromPath(UIUnicode::wideToNarrow(value).c_str(), TUIImageStyle);
        if (object != nullptr || value.empty())
        {
            SetFragment(fragment, static_cast<UIImageStyle *>(object));
            return true;
        }
    }

    bool flag = false;
    const int stretch = stretchIndex(name);
    if (stretch != 6 && UIUtils::ParseBoolean(value, flag))
    {
        setBit(mStretch, stretch, flag);
        return true;
    }
    const int shrink = shrinkIndex(name);
    if (shrink != 6 && UIUtils::ParseBoolean(value, flag))
    {
        setBit(mShrink, shrink, flag);
        return true;
    }

    if (name == PropertyName::Color)
        return UIUtils::ParseColor(value, mColor);
    if (name == PropertyName::Opacity)
        return UIUtils::ParseFloat(value, mOpacity);
    if (name == PropertyName::OpacityRelativeMin)
        return UIUtils::ParseFloat(value, mOpacityRelativeMin);

    UIPalette::TrySetProperty(*this, name, value);   // PalColor sets Color from the active palette (the result is ignored)
    return UIStyle::SetProperty(name, value);
}

bool UIRectangleStyle::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::RemainderHorizontal)
        return formatRemainder(value, mRemainderHorizontal);
    if (name == PropertyName::RemainderVertical)
        return formatRemainder(value, mRemainderVertical);

    const int fragment = fragmentIndex(name);
    if (fragment != F_Count && mFragments[fragment])
    {
        GetPathTo(value, mFragments[fragment]);
        return true;
    }

    const int stretch = stretchIndex(name);
    if (stretch != 6 && UIUtils::FormatBoolean(value, (mStretch & (1u << stretch)) != 0))
        return true;
    const int shrink = shrinkIndex(name);
    if (shrink != 6 && UIUtils::FormatBoolean(value, (mShrink & (1u << shrink)) != 0))
        return true;

    if (name == PropertyName::Color)
        return UIUtils::FormatColor(value, mColor);
    if (name == PropertyName::Opacity)
        return UIUtils::FormatFloat(value, mOpacity);
    if (name == PropertyName::OpacityRelativeMin)
        return UIUtils::FormatFloat(value, mOpacityRelativeMin);

    return UIStyle::GetProperty(name, value);
}

void UIRectangleStyle::Render(UITime time, UICanvas &canvas, const UISize &size) const
{
    canvas.PushState();
    canvas.ModifyOpacity(mOpacity);
    canvas.ModifyColor(mColor);
    canvas.SetOpacity(UIWidget::ComputeRelativeOpacity(canvas.GetOpacity(), mOpacityRelativeMin));

    // the absolute size of every fragment
    int fragW[F_Count], fragH[F_Count];
    for (int i = 0; i < F_Count; ++i)
    {
        fragW[i] = mFragments[i] ? absInt(mFragments[i]->GetWidth()) : 0;
        fragH[i] = mFragments[i] ? absInt(mFragments[i]->GetHeight()) : 0;
    }

    int innerRight = size.x;    // [0x48]: the east column starts here
    int innerBottom = size.y;   // [0x4c]: the south row starts here
    int leftInset = 0;          // [0x40]: width of the west column
    int topInset = 0;           // [0x44]: height of the north row

    const bool hasWest = mFragments[F_West] && fragW[F_West] > 0;
    if (hasWest)
        leftInset = fragW[F_West];
    const bool hasEast = mFragments[F_East] && fragW[F_East] > 0;
    if (hasEast)
        innerRight -= fragW[F_East];
    const bool hasSouth = mFragments[F_South] && fragH[F_South] > 0;
    if (hasSouth)
        innerBottom -= fragH[F_South];
    const bool hasNorth = mFragments[F_North] && fragH[F_North] > 0;
    if (hasNorth)
        topInset = fragH[F_North];

    if (mFragments[F_Center])
    {
        const UIPoint origin(leftInset, topInset);
        const UISize centerSize(innerRight - leftInset, innerBottom - topInset);
        renderTiled(*mFragments[F_Center], time, canvas, origin, centerSize, (mStretch >> 4) & 1, (mStretch >> 5) & 1, ((mShrink >> 4) & 1) != 0,
                    ((mShrink >> 5) & 1) != 0, mRemainderHorizontal, mRemainderVertical);
    }

    canvas.EnableFiltering(true);

    bool drewNorthEast = false, drewNorthWest = false, drewSouthEast = false, drewSouthWest = false;
    if (mFragments[F_NorthEast] && hasNorth && hasEast)
    {
        drewNorthEast = true;
        renderCorner(*mFragments[F_NorthEast], time, canvas, UIPoint(innerRight, 0), UISize(fragW[F_East], fragH[F_North]));
    }
    if (mFragments[F_NorthWest] && hasNorth && hasWest)
    {
        drewNorthWest = true;
        renderCorner(*mFragments[F_NorthWest], time, canvas, UIPoint(0, 0), UISize(fragW[F_West], fragH[F_North]));
    }
    if (mFragments[F_SouthEast] && hasSouth && hasEast)
    {
        drewSouthEast = true;
        renderCorner(*mFragments[F_SouthEast], time, canvas, UIPoint(innerRight, innerBottom), UISize(fragW[F_East], fragH[F_South]));
    }
    if (mFragments[F_SouthWest] && hasSouth && hasWest)
    {
        drewSouthWest = true;
        renderCorner(*mFragments[F_SouthWest], time, canvas, UIPoint(0, innerBottom), UISize(fragW[F_West], fragH[F_South]));
    }

    if (hasWest)
    {
        const int bottom = drewSouthWest ? innerBottom : size.y;
        const int offset = drewNorthWest ? topInset : 0;
        renderTiled(*mFragments[F_West], time, canvas, UIPoint(0, offset), UISize(leftInset, bottom - offset), 1, (mStretch >> 3) & 1, true,
                    ((mShrink >> 3) & 1) != 0, mRemainderHorizontal, mRemainderVertical);
    }
    if (hasEast)
    {
        const int bottom = drewSouthEast ? innerBottom : size.y;
        const int offset = drewNorthEast ? topInset : 0;
        renderTiled(*mFragments[F_East], time, canvas, UIPoint(innerRight, offset), UISize(size.x - innerRight, bottom - offset), 1,
                    (mStretch >> 2) & 1, true, ((mShrink >> 2) & 1) != 0, mRemainderHorizontal, mRemainderVertical);
    }
    if (hasNorth)
    {
        const int right = drewNorthEast ? innerRight : size.x;
        const int offset = drewNorthWest ? leftInset : 0;
        renderTiled(*mFragments[F_North], time, canvas, UIPoint(offset, 0), UISize(right - offset, topInset), mStretch & 1, 1, (mShrink & 1) != 0,
                    true, mRemainderHorizontal, mRemainderVertical);
    }
    if (hasSouth)
    {
        const int right = drewSouthEast ? innerRight : size.x;
        const int offset = drewSouthWest ? leftInset : 0;
        renderTiled(*mFragments[F_South], time, canvas, UIPoint(offset, innerBottom), UISize(right - offset, size.y - innerBottom),
                    (mStretch >> 1) & 1, 1, ((mShrink >> 1) & 1) != 0, true, mRemainderHorizontal, mRemainderVertical);
    }

    canvas.EnableFiltering(false);
    canvas.PopState();
}
