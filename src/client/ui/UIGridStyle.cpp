// UIGridStyle.cpp -- see UIGridStyle.h.
#include "UIGridStyle.h"

#include "UICanvas.h"
#include "UIImageStyle.h"
#include "UIUtils.h"

const char *const UIGridStyle::TypeName = "GridStyle";   // string pointer

// one static initialiser per name
const UILowerString UIGridStyle::PropertyName::NormalBackground("Normal.Background");
const UILowerString UIGridStyle::PropertyName::NormalJunction("Normal.Junction");
const UILowerString UIGridStyle::PropertyName::NormalVStartCap("Normal.VStartCap");
const UILowerString UIGridStyle::PropertyName::NormalVBackground("Normal.VBackground");
const UILowerString UIGridStyle::PropertyName::NormalVEndCap("Normal.VEndCap");
const UILowerString UIGridStyle::PropertyName::NormalHStartCap("Normal.HStartCap");
const UILowerString UIGridStyle::PropertyName::NormalHBackground("Normal.HBackground");
const UILowerString UIGridStyle::PropertyName::NormalHEndCap("Normal.HEndCap");
const UILowerString UIGridStyle::PropertyName::SelectedBackground("Selected.Background");
const UILowerString UIGridStyle::PropertyName::SelectedJunction("Selected.Junction");
const UILowerString UIGridStyle::PropertyName::SelectedVStartCap("Selected.VStartCap");
const UILowerString UIGridStyle::PropertyName::SelectedVBackground("Selected.VBackground");
const UILowerString UIGridStyle::PropertyName::SelectedVEndCap("Selected.VEndCap");
const UILowerString UIGridStyle::PropertyName::SelectedHStartCap("Selected.HStartCap");
const UILowerString UIGridStyle::PropertyName::SelectedHBackground("Selected.HBackground");
const UILowerString UIGridStyle::PropertyName::SelectedHEndCap("Selected.HEndCap");

namespace
{
    // in image order (the lookup compares against the sixteen names in this order and answers 16 for anything else)
    const UILowerString *const kNames[UIGridStyle::I_Count] = {
        &UIGridStyle::PropertyName::NormalBackground, &UIGridStyle::PropertyName::NormalJunction, &UIGridStyle::PropertyName::NormalVStartCap,
        &UIGridStyle::PropertyName::NormalVBackground, &UIGridStyle::PropertyName::NormalVEndCap, &UIGridStyle::PropertyName::NormalHStartCap,
        &UIGridStyle::PropertyName::NormalHBackground, &UIGridStyle::PropertyName::NormalHEndCap, &UIGridStyle::PropertyName::SelectedBackground,
        &UIGridStyle::PropertyName::SelectedJunction, &UIGridStyle::PropertyName::SelectedVStartCap, &UIGridStyle::PropertyName::SelectedVBackground,
        &UIGridStyle::PropertyName::SelectedVEndCap, &UIGridStyle::PropertyName::SelectedHStartCap, &UIGridStyle::PropertyName::SelectedHBackground,
        &UIGridStyle::PropertyName::SelectedHEndCap };

    // the image a missing one falls back to (Selected.X -> Normal.X)
    const int kFallback[UIGridStyle::I_Count] = { 0, 1, 2, 3, 4, 5, 6, 7, 0, 1, 2, 3, 4, 5, 6, 7 };

    int imageIndex(const UILowerString &name)
    {
        for (int i = 0; i < UIGridStyle::I_Count; ++i)
            if (name == *kNames[i])
                return i;
        return UIGridStyle::I_Count;
    }

    long widthOf(const UIImageStyle *image) { return image ? image->GetWidth() : 0; }
    long heightOf(const UIImageStyle *image) { return image ? image->GetHeight() : 0; }
}

UIGridStyle::UIGridStyle() : UIWidgetStyle()
{
    for (int i = 0; i < I_Count; ++i)
        mImages[i] = nullptr;
}

UIGridStyle::~UIGridStyle()                                                     // each image is detached
{
    for (int i = 0; i < I_Count; ++i)
        SetImage(i, nullptr);
}

bool UIGridStyle::IsA(const UITypeID type) const { return type == TUIGridStyle || type == TUIWidgetStyle || type == TUIStyle || type == TUIObject; }
const char *UIGridStyle::GetTypeName() const { return TypeName; }
UIBaseObject *UIGridStyle::Clone() const { return new UIGridStyle; }

void UIGridStyle::SetImage(int index, UIImageStyle *image)
{
    if (image)
        image->Attach(this);
    if (mImages[index])
        mImages[index]->Detach(this);
    mImages[index] = image;
}

UIImageStyle *UIGridStyle::GetImage(int index) const
{
    UIImageStyle *const image = mImages[index];
    return image ? image : mImages[kFallback[index]];
}

void UIGridStyle::GetLinkPropertyNames(UIPropertyNameVector &in) const
{
    GetPropertyNames(in, false);
}

void UIGridStyle::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    for (int i = 0; i < I_Count; ++i)
        in.push_back(*kNames[i]);
    UIWidgetStyle::GetPropertyNames(in, forCopy);
}

// an image name takes the path of a UIImageStyle (type 0x2f); an empty value clears the image
bool UIGridStyle::SetProperty(const UILowerString &name, const UIString &value)
{
    const int index = imageIndex(name);
    if (index != I_Count)
    {
        UIBaseObject *const object = GetObjectFromPath(UIUnicode::wideToNarrow(value).c_str(), TUIImageStyle);
        if (object != nullptr || value.empty())
        {
            SetImage(index, static_cast<UIImageStyle *>(object));
            return true;
        }
    }
    return UIWidgetStyle::SetProperty(name, value);
}

bool UIGridStyle::GetProperty(const UILowerString &name, UIString &value) const
{
    const int index = imageIndex(name);
    if (index != I_Count && mImages[index])
    {
        GetPathTo(value, mImages[index]);
        return true;
    }
    return UIWidgetStyle::GetProperty(name, value);
}

void UIGridStyle::Render(UITime time, UICanvas &canvas, const UISize &cellSize, const UISize &cellCount, const bool *selected) const
{
    const long cellWidth = cellSize.x;
    const long cellHeight = cellSize.y;
    if (cellWidth <= 0 || cellHeight <= 0)
        return;

    UIImageStyle *const background = GetImage(I_Background);
    UIImageStyle *const junction = GetImage(I_Junction);
    UIImageStyle *const vStartCap = GetImage(I_VStartCap);
    UIImageStyle *const vBackground = GetImage(I_VBackground);
    UIImageStyle *const vEndCap = GetImage(I_VEndCap);
    UIImageStyle *const hStartCap = GetImage(I_HStartCap);
    UIImageStyle *const hBackground = GetImage(I_HBackground);
    UIImageStyle *const hEndCap = GetImage(I_HEndCap);
    UIImageStyle *const selectedBackground = GetImage(I_SelectedBackground);

    const long junctionWidth = widthOf(junction);
    const long junctionHeight = heightOf(junction);
    const long backgroundWidth = widthOf(background);
    const long backgroundHeight = heightOf(background);
    const long hStartWidth = widthOf(hStartCap);
    const long hEndWidth = widthOf(hEndCap);
    const long hBackgroundWidth = widthOf(hBackground);
    const long vStartHeight = heightOf(vStartCap);
    const long vEndHeight = heightOf(vEndCap);
    const long vBackgroundHeight = heightOf(vBackground);

    // the cells under the clipping rectangle (canvas +0x64, in canvas space) relative to the translation (+0x38)
    const UIPoint &translation = canvas.GetTranslation();
    const UIRect &clip = canvas.GetClipRaw();
    long firstColumn = (clip.left - translation.x) / cellWidth;
    long firstRow = (clip.top - translation.y) / cellHeight;
    long lastColumn = (clip.right - translation.x + cellWidth) / cellWidth;
    long lastRow = (clip.bottom - translation.y + cellHeight) / cellHeight;
    if (firstColumn < 0)
        firstColumn = 0;
    if (cellCount.x < lastColumn)
        lastColumn = cellCount.x;
    if (firstRow < 0)
        firstRow = 0;
    if (cellCount.y < lastRow)
        lastRow = cellCount.y;

    canvas.PushState();

    // the cell backgrounds, each tiled inside its own cell (the Selected.Background image for a selected cell)
    if (background && selectedBackground && backgroundHeight > 0 && backgroundWidth > 0)
    {
        for (long row = firstRow; row < lastRow; ++row)
        {
            const long top = cellHeight * row + junctionHeight;
            const long bottom = cellHeight + top;
            for (long column = firstColumn; column < lastColumn; ++column)
            {
                const long left = cellWidth * column + junctionWidth;
                const long right = cellWidth + left;
                canvas.Clip(0, 0, right, bottom);
                const bool isSelected = selected && selected[cellCount.x * row + column];
                UIImageStyle *const image = isSelected ? selectedBackground : background;
                for (long y = top; y < bottom; y += backgroundHeight)
                    for (long x = left; x < right; x += backgroundWidth)
                        image->Render(time, canvas, UIPoint(x, y));
                canvas.RestoreClip();
            }
        }
    }

    // the horizontal lines: per column, the caps on every row line, then the tiled middle
    for (long column = firstColumn; column < lastColumn; ++column)
    {
        const long columnX = cellWidth * column;
        const long start = hStartWidth + junctionWidth + columnX;
        const long end = cellWidth - hEndWidth + columnX;
        for (long row = firstRow; row <= lastRow; ++row)
        {
            const long y = cellHeight * row;
            if (hStartWidth != 0)
                hStartCap->Render(time, canvas, UIPoint(columnX + junctionWidth, y));
            if (hEndWidth != 0)
                hEndCap->Render(time, canvas, UIPoint(end, y));
        }
        if (hBackgroundWidth > 0)
        {
            canvas.Clip(0, 0, end, cellCount.y * cellHeight + 1);
            for (long row = firstRow; row <= lastRow; ++row)
                for (long x = start; x < end; x += hBackgroundWidth)
                    hBackground->Render(time, canvas, UIPoint(x, cellHeight * row));
            canvas.RestoreClip();
        }
    }

    // the vertical lines: per row, the caps on every column line, then the tiled middle
    for (long row = firstRow; row < lastRow; ++row)
    {
        const long rowY = cellHeight * row;
        const long end = cellHeight - vEndHeight + rowY;
        const long start = vStartHeight + junctionHeight + rowY;
        for (long column = firstColumn; column <= lastColumn; ++column)
        {
            const long x = cellWidth * column;
            if (vStartHeight != 0)
                vStartCap->Render(time, canvas, UIPoint(x, rowY + junctionHeight));
            if (vEndHeight != 0)
                vEndCap->Render(time, canvas, UIPoint(x, end));
        }
        if (vBackgroundHeight > 0)
        {
            canvas.Clip(0, 0, cellWidth * cellCount.x + 1, end);
            for (long column = firstColumn; column <= lastColumn; ++column)
                for (long y = start; y < end; y += vBackgroundHeight)
                    vBackground->Render(time, canvas, UIPoint(cellWidth * column, y));
            canvas.RestoreClip();
        }
    }

    // the junctions where the lines cross
    if (junctionWidth != 0)
        for (long column = firstColumn; column <= lastColumn; ++column)
            for (long row = firstRow; row <= lastRow; ++row)
                junction->Render(time, canvas, UIPoint(cellWidth * column, cellHeight * row));

    canvas.PopState();
}
