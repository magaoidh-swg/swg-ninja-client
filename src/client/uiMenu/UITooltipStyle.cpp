// UITooltipStyle.cpp -- see UITooltipStyle.h.
#include "UITooltipStyle.h"
#include "UIGridStyle.h"

#include "UIData.h"
#include "UIPage.h"
#include "UITemplate.h"
#include "UIDataSource.h"
#include "UIDataSourceContainer.h"
#include "UIManager.h"
#include "UICanvas.h"
#include "UIPalette.h"
#include "UIRectangleStyle.h"
#include "UIWidgetRectangleStyles.h"
#include "UITextStyle.h"
#include "UITextStyleManager.h"
#include "UIUtils.h"

const char *const UITooltipStyle::TypeName = "TooltipStyle";   // string

static_assert(TUITooltipStyle == 0x3d && TUIGridStyle == 0x2e && TUITemplate == 9 && TUIDataSource == 7, "ids hard-coded in UITooltipStyle");

// the static UILowerString initialisers
const UILowerString UITooltipStyle::PropertyName::DataSource("DataSource");
const UILowerString UITooltipStyle::PropertyName::GridStyle("GridStyle");
const UILowerString UITooltipStyle::PropertyName::MaxWidth("MaxWidth");
const UILowerString UITooltipStyle::PropertyName::Template("Template");
const UILowerString UITooltipStyle::PropertyName::TextColor("TextColor");
const UILowerString UITooltipStyle::PropertyName::TextPadding("TextPadding");
const UILowerString UITooltipStyle::PropertyName::TextStyle("TextStyle");
const UILowerString UITooltipStyle::PropertyName::BackgroundOpacity("BackgroundOpacity");

typedef UITooltipStyle::PropertyName PN;

// the text colour starts as the global at = opaque white
UITooltipStyle::UITooltipStyle()
    : UIWidgetStyle(), mGridStyle(nullptr), mDataSource(nullptr), mItemInDataSource(0), mTemplate(nullptr), mCache(), mMaxWidth(-1), mTextPadding(0, 0, 0, 0),
      mTextColor(255, 255, 255, 255), mTextStyle(nullptr), mBackgroundOpacity(0.5f)
{
}

UITooltipStyle::~UITooltipStyle()
{
    SetGridStyle(nullptr);
    SetDataSource(nullptr);
    SetTemplate(nullptr);
    SetTextStyle(nullptr);
}

bool UITooltipStyle::IsA(const UITypeID type) const { return type == TUITooltipStyle || UIWidgetStyle::IsA(type); }
const char *UITooltipStyle::GetTypeName() const { return TypeName; }
UIBaseObject *UITooltipStyle::Clone() const { return new UITooltipStyle; }

void UITooltipStyle::SetGridStyle(UIBaseObject *style) { AttachMember(mGridStyle, style); }       // no equality test: Attach, then Detach
void UITooltipStyle::SetDataSource(UIDataSource *source) { AttachMember(mDataSource, source); }
void UITooltipStyle::SetTemplate(UIBaseObject *tmpl) { AttachMember(mTemplate, tmpl); }
void UITooltipStyle::SetTextStyle(UITextStyle *style) { AttachMember(mTextStyle, style); }

void UITooltipStyle::SetItemInDataSource(long item)
{
    if (item != mItemInDataSource)
    {
        mCache.Clear();
        mItemInDataSource = item;
    }
}

void UITooltipStyle::GetLinkPropertyNames(UIPropertyNameVector &out) const
{
    out.push_back(PN::DataSource);
    out.push_back(PN::GridStyle);
    out.push_back(PN::Template);
    out.push_back(PN::TextStyle);
    UIWidgetStyle::GetLinkPropertyNames(out);
}

// the palette properties registered for the type come first
void UITooltipStyle::GetPropertyNames(UIPropertyNameVector &out, bool forCopy) const
{
    UIPalette::AppendPropertyNames(TUITooltipStyle, out);
    out.push_back(PN::DataSource);
    out.push_back(PN::GridStyle);
    out.push_back(PN::MaxWidth);
    out.push_back(PN::Template);
    out.push_back(PN::TextColor);
    out.push_back(PN::TextPadding);
    out.push_back(PN::TextStyle);
    out.push_back(PN::BackgroundOpacity);
    UIWidgetStyle::GetPropertyNames(out, forCopy);
}

bool UITooltipStyle::SetProperty(const UILowerString &name, const UIString &value)
{
    if (name == PN::DataSource)
    {
        UIDataSource *const source = static_cast<UIDataSource *>(GetObjectFromPath(value, TUIDataSource));
        if (source || value.empty())
        {
            SetDataSource(source);
            return true;
        }
    }
    else if (name == PN::GridStyle)
    {
        UIBaseObject *const grid = GetObjectFromPath(value, TUIGridStyle);
        if (grid || value.empty())
        {
            SetGridStyle(grid);
            return true;
        }
    }
    else if (name == PN::MaxWidth)
        return UIUtils::ParseLong(value, mMaxWidth);
    else if (name == PN::Template)
    {
        UIBaseObject *const tmpl = GetObjectFromPath(value, TUITemplate);
        if (tmpl || value.empty())
        {
            SetTemplate(tmpl);
            return true;
        }
    }
    else if (name == PN::TextColor)
        return UIUtils::ParseColor(value, mTextColor);
    else if (name == PN::TextPadding)
        return UIUtils::ParseRect(value, mTextPadding);
    else if (name == PN::BackgroundOpacity)
        return UIUtils::ParseFloat(value, mBackgroundOpacity);
    else if (name == PN::TextStyle)
    {
        UITextStyle *const style = UITextStyleManager::GetInstance().GetTextStyle(value);
        if (style || value.empty())
        {
            SetTextStyle(style);
            return true;
        }
    }
    else
        UIPalette::TrySetProperty(*this, name, value);   // a palette property sets its target colour property
    return UIWidgetStyle::SetProperty(name, value);
}

bool UITooltipStyle::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PN::DataSource)
    {
        if (mDataSource)
        {
            GetPathTo(value, mDataSource);
            return true;
        }
    }
    else if (name == PN::GridStyle)
    {
        if (mGridStyle)
        {
            GetPathTo(value, mGridStyle);
            return true;
        }
    }
    else if (name == PN::MaxWidth)
        return UIUtils::FormatLong(value, mMaxWidth);
    else if (name == PN::Template)
    {
        if (mTemplate)
        {
            GetPathTo(value, mTemplate);
            return true;
        }
    }
    else if (name == PN::TextColor)
        return UIUtils::FormatColor(value, mTextColor);
    else if (name == PN::TextPadding)
        return UIUtils::FormatRect(value, mTextPadding);
    else if (name == PN::BackgroundOpacity)
        return UIUtils::FormatFloat(value, mBackgroundOpacity);
    else if (name == PN::TextStyle)
    {
        if (mTextStyle)
        {
            value = mTextStyle->GetFontName();
            return true;
        }
    }
    return UIWidgetStyle::GetProperty(name, value);
}

// the template's size (zero without a template)
UISize UITooltipStyle::Measure() const
{
    if (mTemplate)
        return static_cast<const UITemplate *>(mTemplate)->GetSize();   // +0x30 / +0x34 of the template
    return UISize(0, 0);
}

// the text size (wrapped at mMaxWidth when positive) plus the padding
UISize UITooltipStyle::Measure(const UIString &tooltipText) const
{
    if (!mTextStyle)
        return UISize(0, 0);
    int width = 0, height = 0;
    if (mMaxWidth < 1)
    {
        int leading = 0;
        mTextStyle->GetTextExtent(tooltipText, width, leading, true, true);   // UITextStyle::MeasureText
        height = leading;
    }
    else
        mTextStyle->GetTextSize(tooltipText, static_cast<int>(mMaxWidth), width, height, true, true);   // MeasureWrappedText
    return UISize(width + mTextPadding.right + mTextPadding.left, height + mTextPadding.bottom + mTextPadding.top);
}

// the template tooltip.  The template's size frames the grid style (one cell); the instance of the template made for the
// data source record numbered mItemInDataSource (made on first use and cached) is drawn on top of it.
void UITooltipStyle::Render(UICanvas &canvas, UITime animationState) const
{
    const UISize size = Measure();
    if (size.x <= 0 || size.y <= 0)
        return;
    if (mGridStyle)
        static_cast<const UIGridStyle *>(mGridStyle)->Render(animationState, canvas, size, UIPoint::one, nullptr);   // one cell
    if (!mTemplate || !mDataSource)
        return;

    // the record: the walk of the list stops at the end (an empty list, a negative or too large index draw nothing)
    const UIDataSource::UIDataList &records = mDataSource->GetDataList();
    UIDataSource::UIDataList::const_iterator record = records.begin();
    if (record == records.end())
        return;
    for (long skip = mItemInDataSource; skip != 0; --skip)
    {
        ++record;
        if (record == records.end())
            return;
    }

    UIData *const data = *record;
    UITemplateCache::WidgetVector *instance = mCache.Get(data);
    if (!instance)
    {
        mCache.Add(data, static_cast<UITemplate *>(mTemplate), const_cast<UITooltipStyle *>(this));
        instance = mCache.Get(data);
        if (!instance)
            return;
    }
    UIPage::RenderObjects(canvas, *instance, nullptr);
}

// live2 fixes 3: the text tooltip.  The measured box gets the grid style frame, then (with a text style) the default rectangle style of the
// widget style as the background at the background opacity, and the text in the text colour at the padding, wrapped at the maximum width when it is positive
void UITooltipStyle::Render(UICanvas &canvas, const UIString &tooltipText, UITime animationState) const
{
    const UISize size = Measure(tooltipText);
    if (size.x <= 0 || size.y <= 0)
        return;
    if (mGridStyle && mGridStyle->IsA(TUIGridStyle))
        static_cast<const UIGridStyle *>(mGridStyle)->Render(animationState, canvas, size, UIPoint::one, nullptr);      // one cell (UIPoint::one)
    if (!mTextStyle)
        return;
    canvas.PushState();
    if (const UIWidgetRectangleStyles *const styles = GetRectangleStyles())
    {
        if (const UIRectangleStyle *const background = styles->GetStyleAt(UIWidgetRectangleStyles::S_Default))   // +4
        {
            canvas.ModifyOpacity(mBackgroundOpacity);                                  // opacity * +0x80, the colour alpha follows
            background->Render(animationState, canvas, size);
            canvas.RestoreState();
        }
    }
    canvas.Translate(mTextPadding.left, mTextPadding.top);
    canvas.SetColor(mTextColor);                                                       // +0x78 rgb
    const int maxWidth = static_cast<int>(mMaxWidth);
    mTextStyle->RenderText(0, tooltipText, canvas, UIPoint(0, 0), maxWidth > 0 ? &maxWidth : nullptr, -1, false, false);
    canvas.PopState();
}
