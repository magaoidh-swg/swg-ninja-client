// UIText.cpp -- see UIText.h. Floating point: the retail client runs x87 in 24-bit precision, i.e. single precision here.
#include "UIText.h"

#include "UICanvas.h"
#include "UIClipboard.h"
#include "UIClock.h"
#include "UIIMEManager.h"
#include "UIManager.h"
#include "UIMessage.h"
#include "UIOutputStream.h"
#include "UIPalette.h"
#include "UIPage.h"
#include "UIRectangleStyle.h"
#include "UITextStyle.h"
#include "UITextStyleManager.h"
#include "UIUtils.h"
#include "UIWidgetRectangleStyles.h"

#include <cctype>
#include <cwctype>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

const char *const UIText::TypeName = "Text";   // string pointer

#define UI_TEXT_NAME(n) const UILowerString UIText::PropertyName::n(#n)
UI_TEXT_NAME(ColorCarat);
UI_TEXT_NAME(ColorSelection);
UI_TEXT_NAME(CursorMark);
UI_TEXT_NAME(CursorPoint);
UI_TEXT_NAME(Editable);
UI_TEXT_NAME(EditableUnicode);
UI_TEXT_NAME(LocalText);
UI_TEXT_NAME(Margin);
UI_TEXT_NAME(MaxLines);
UI_TEXT_NAME(OpacityCarat);
UI_TEXT_NAME(OpacitySelection);
UI_TEXT_NAME(PreLocalized);
UI_TEXT_NAME(Font);
UI_TEXT_NAME(Text);
UI_TEXT_NAME(TextAlignment);
UI_TEXT_NAME(TextAlignmentVertical);
UI_TEXT_NAME(TextColor);
UI_TEXT_NAME(TextCapital);
UI_TEXT_NAME(TextUnroll);
UI_TEXT_NAME(TextUnrollOnce);
UI_TEXT_NAME(TextUnrollSpeed);
UI_TEXT_NAME(TextUnrollSound);
UI_TEXT_NAME(TruncateElipsis);
UI_TEXT_NAME(TextSelectable);
UI_TEXT_NAME(IME);
#undef UI_TEXT_NAME

namespace
{
    const float kOneOver255 = 1.0f / 255.0f;

    const wchar_t *const kVerticalNames[3] = { L"Top", L"Center", L"Bottom" };

    // same prefix rule as the horizontal alignment
    bool parseVerticalAlignment(const UIString &value, int &out)
    {
        for (int i = 0; i < 3; ++i)
        {
            const std::wstring name(kVerticalNames[i]);
            if (value.empty() || value.size() > name.size())
                continue;
            bool match = true;
            for (size_t c = 0; c < value.size() && match; ++c)
                match = std::towlower(static_cast<wint_t>(value[c])) == std::towlower(static_cast<wint_t>(name[c]));
            if (match)
            {
                out = i;
                return true;
            }
        }
        return false;
    }

    void formatVerticalAlignment(UIString &out, int alignment)
    {
        const wchar_t *name = alignment == 0 ? kVerticalNames[0] : (alignment == 1 ? kVerticalNames[1] : kVerticalNames[2]);
        out.clear();
        for (const wchar_t *c = name; *c; ++c)
            out.push_back(static_cast<char16_t>(*c));
    }

    UIString toUpper(const UIString &s)
    {
        UIString out(s);
        for (size_t i = 0; i < out.size(); ++i)
            if (out[i] < 0x100)
                out[i] = static_cast<char16_t>(std::towupper(static_cast<wint_t>(out[i])));
        return out;
    }

    void modulate(UIColor &target, const UIColor &saved, const UIColor &by)
    {
        target.r = static_cast<unsigned char>(static_cast<float>(by.r) * static_cast<float>(saved.r) * kOneOver255);
        target.g = static_cast<unsigned char>(static_cast<float>(by.g) * static_cast<float>(saved.g) * kOneOver255);
        target.b = static_cast<unsigned char>(static_cast<float>(by.b) * static_cast<float>(saved.b) * kOneOver255);
    }

    // the caret blink period in clock ticks (1/60 s): GetCaretBlinkTime (milliseconds) * 60 / 1000, cached
    unsigned int caretBlinkTicks()
    {
        static bool known = false;
        static unsigned int ticks = 0;
        if (!known)
        {
            known = true;
            ticks = (GetCaretBlinkTime() * 60u) / 1000u;
        }
        return ticks;
    }

    void setOpacityAndAlpha(UICanvas &canvas, float opacity) { canvas.SetOpacity(opacity); }
}

UIString UIText::ToUpper(const UIString &text) { return toUpper(text); }
bool UIText::ParseVerticalAlignment(const UIString &value, int &out) { return parseVerticalAlignment(value, out); }
void UIText::FormatVerticalAlignment(UIString &out, int alignment) { formatVerticalAlignment(out, alignment); }

UIText::UIText()
    : mTextStyle(nullptr), mLines(new Lines), mAlignment(0), mMargin(0, 0, 0, 0), mTextSize(0, 0), mTextColor(UIColor::white), mColorCarat(255, 255, 0, 0xaa),
      mColorSelection(0xaa, 0x88, 0x55, 0x88), mMaxLines(-1), mVerticalAlignment(0), mCursorMark(0), mCursorPoint(0),
      mFlags(F_LayoutDirty | F_TruncateEllipsis | F_TextSelectable), mNextBlinkTime(0), mUnrollSpeed(180.0f), mUnrollCount(0), mLastTime(0), mUnrollStartTime(0),
      mMaxLength(0x1000000), mMouseDown(false), mResendCharacter(false), mCompositionAttrs(nullptr)
{
    SetGetsInput(false);
}

UIText::~UIText()
{
    SetTextStyle(nullptr);
    delete mLines;
    mLines = nullptr;
}

bool UIText::IsA(const UITypeID type) const { return type == TUIText || type == TUIWidget || type == TUIObject; }
const char *UIText::GetTypeName() const { return TypeName; }
UIBaseObject *UIText::Clone() const { return new UIText; }
UIStyle *UIText::GetStyle() const { return mTextStyle; }

bool UIText::SetFlag(unsigned int mask, bool value) const
{
    if (!value)
    {
        if ((mFlags & mask) != 0)
        {
            mFlags &= ~mask;
            return true;
        }
        return false;
    }
    if ((mFlags & mask) == 0)
    {
        mFlags |= mask;
        return true;
    }
    return false;
}

void UIText::SetTextStyle(UITextStyle *style)
{
    if (style)
        style->Attach(this);
    if (mTextStyle)
        mTextStyle->Detach(this);
    mTextStyle = style;
    SetFlag(F_LayoutDirty, true);
}

void UIText::ResetUnroll()
{
    mUnrollStartTime = UIClock::gUIClock().GetTime();
    mUnrollCount = 0;
}

void UIText::ConvertSpecialCharacters(UIString &text)
{
    static const unsigned short kReplacements[10][2] = {
        { 0x8b, 0x3c }, { 0x9b, 0x3e }, { 0x2018, 0x27 }, { 0x2019, 0x27 }, { 0x201d, 0x22 },
        { 0x201c, 0x22 }, { 0x95, 0x2d }, { 0x96, 0x2d }, { 0x97, 0x2d }, { 0x98, 0x7e }
    };
    for (int i = 0; i < 10; ++i)
        for (size_t pos = 0; pos < text.size(); ++pos)
            if (text[pos] == kReplacements[i][0])
                text[pos] = static_cast<char16_t>(kReplacements[i][1]);
    // the characters replaced by text: the CP-1252 ellipsis becomes "...", a carriage return disappears
    static const struct { char16_t code; const char16_t *with; } kStrings[2] = { { 0x85, u"..." }, { 0x0d, u"" } };
    for (int i = 0; i < 2; ++i)
    {
        size_t pos = 0;
        while (pos < text.size())
        {
            const size_t found = text.find(kStrings[i].code, pos);
            if (found == UIString::npos)
                break;
            const UIString with(kStrings[i].with);
            text.replace(found, 1, with);
            pos = found + with.size();
        }
    }
}

void UIText::SetText(const UIString &text)
{
    if (mFlags & F_PreLocalized)
        return;
    if (&text != &mTextSource)
        mTextSource = text;
    UIString localized;
    UIManager::gUIManager().LocalizeString(mTextSource, localized);
    mLocalText = localized;
    SetLocalText(mLocalText);
}

void UIText::SetLocalText(const UIString &text)
{
    UIString source(text);   // (the argument may be mLocalText itself)
    if ((mFlags & F_Editable) && source.size() > static_cast<size_t>(mMaxLength))
    {
        source.resize(static_cast<size_t>(mMaxLength));
        mLocalText = (mFlags & F_TextCapital) ? toUpper(source) : source;
    }
    else
        mLocalText = (mFlags & F_TextCapital) ? toUpper(source) : source;
    ConvertSpecialCharacters(mLocalText);
    if (mFlags & F_TextUnroll)
        ResetUnroll();
    SetFlag(F_LayoutDirty, true);
}

// appends to the local text and lays out only what changed.  Ported with its quirks: a text that is marked dirty is only appended to; otherwise the working
// text is rebuilt, the pointers of the line table are moved when its buffer moved, and the LAST line (the second entry from the end of the table: the table ends with two extra
// entries) is laid out again together with the new text -- at the full widget width, the margins are not subtracted as the full layout does.  The text height grows
// by the height of the re-laid-out part less one line, the last two entries of both tables are replaced by the new ones.
void UIText::AppendLocalText(const UIString &text)
{
    if (mFlags & F_LayoutDirty)
    {
        mLocalText.append(text);
        return;
    }
    const char16_t *const oldBegin = mWorkingText.data();
    mLocalText.append(text);
    BuildWorkingText();
    const char16_t *const newBegin = mWorkingText.data();
    if (oldBegin != newBegin)
        for (size_t i = 0; i < mLines->starts.size(); ++i)
            mLines->starts[i] = newBegin + (mLines->starts[i] - oldBegin);

    const int marginsY = mMargin.bottom + mMargin.top;                         // +0x140 + +0x138
    const int marginsX = mMargin.right + mMargin.left;                         // +0x13c + +0x134
    if (!mTextStyle)
        return;
    Lines &lines = *mLines;
    if (lines.starts.size() < 2)
    {
        lines.starts.clear();
        lines.widths.clear();
        BuildWorkingText();
        mTextStyle->LayoutText(mWorkingText, static_cast<int>(mMaxLines), GetSize().x, mTextSize.x, mTextSize.y, &lines.starts, &lines.widths, true, true, false);
        SetScrollExtent(UISize(mTextSize.x + marginsX, mTextSize.y + marginsY));
        return;
    }

    std::vector<const char16_t *> newStarts;
    std::vector<int> newWidths;
    int tailWidth = 0, tailHeight = 0;
    const char16_t *const tailBegin = lines.starts[lines.starts.size() - 2];
    const UIString tail(tailBegin);                                            // from the start of the last line to the terminating NUL
    mTextStyle->LayoutText(tail, static_cast<int>(mMaxLines), GetSize().x, tailWidth, tailHeight, &newStarts, &newWidths, true, true, false);
    for (size_t i = 0; i < newStarts.size(); ++i)
        newStarts[i] = tailBegin + (newStarts[i] - tail.data());
    if (!newStarts.empty())
    {
        mTextSize.y += tailHeight - static_cast<int>(mTextStyle->GetLeading());
        if (mTextSize.x < tailWidth)
            mTextSize.x = tailWidth;
        SetScrollExtent(UISize(mTextSize.x + marginsX, mTextSize.y + marginsY));
        lines.starts.pop_back();
        lines.starts.pop_back();
        lines.widths.pop_back();
        lines.widths.pop_back();
        lines.starts.insert(lines.starts.end(), newStarts.begin(), newStarts.end());
        lines.widths.insert(lines.widths.end(), newWidths.begin(), newWidths.end());
    }
}

int UIText::GetLineCount() const
{
    if (mFlags & F_LayoutDirty)
        Relayout();
    const size_t entries = mLines->starts.size();
    return entries < 3 ? 0 : static_cast<int>(entries) - 2;
}

// drops the first `count` lines.  Ported with its quirks: the text is laid out again at the full widget width, and the text height is the new layout's
// less `count` lines of leading (not the new layout's own height).
void UIText::RemoveLeadingLines(int count)
{
    if (count <= 0)
        return;
    if (mFlags & F_LayoutDirty)
        Relayout();
    const int marginsY = mMargin.bottom + mMargin.top;
    const int marginsX = mMargin.right + mMargin.left;
    Lines &lines = *mLines;
    if (!lines.starts.empty() && count - 2 < static_cast<int>(lines.starts.size()))
    {
        const char16_t *const from = lines.starts[static_cast<size_t>(count)];
        mLocalText = UIString(from);                                           // from the start of line `count` to the terminating NUL of the working text
        lines.starts.clear();
        lines.widths.clear();
        BuildWorkingText();
        if (mTextStyle)
        {
            mTextStyle->LayoutText(mWorkingText, static_cast<int>(mMaxLines), GetSize().x, mTextSize.x, mTextSize.y, &lines.starts, &lines.widths, true, true, false);
            mTextSize.y -= static_cast<int>(mTextStyle->GetLeading()) * count;
            SetScrollExtent(UISize(mTextSize.x + marginsX, mTextSize.y + marginsY));
            UISize extent;
            GetScrollExtent(extent);
            UIPoint location = GetScrollLocation();
            if (extent.y < GetHeight() + location.y)
                location.y = extent.y - GetHeight();
            SetScrollLocation(location);
        }
        return;
    }
    // nothing of the text is left
    lines.starts.clear();
    mLocalText.clear();
    mTextSize.x = 0;
    mTextSize.y = 0;
    SetScrollExtent(UISize(marginsX, marginsY));
}

void UIText::ResetLocalizedStrings() { SetText(UIString(mTextSource)); }

void UIText::SetTextCapital(bool on)
{
    if (SetFlag(F_TextCapital, on))
        ResetLocalizedStrings();
}

void UIText::SetTextUnroll(bool on)
{
    if (SetFlag(F_TextUnroll, on))
    {
        ResetUnroll();
        SetFlag(F_LayoutDirty, true);
    }
}

namespace
{
    // the colour escapes the IME composition attributes map to (the strings the static initialiser builds) and the escape that ends them
    const char16_t *const kCompositionEscape[6] = { u"\\#DDDD00", u"\\#00DD00", u"\\#DDDDDD", u"\\#0000DD", u"\\#DD0000", u"\\#DDDDDD" };
    const char16_t *const kCompositionEscapeEnd = u"\\#.";
}

// the composition part: every composition character preceded by the escape of its attribute (when the attribute changes), then the closing
// escape
void UIText::AppendComposition(unsigned char &lastAttribute) const
{
    for (size_t i = 0; i < mComposition.size(); ++i)
    {
        const unsigned char attribute = mCompositionAttrs ? mCompositionAttrs[i] : 0;
        if (i == 0 || attribute != lastAttribute)
        {
            lastAttribute = attribute;
            mWorkingText += kCompositionEscape[attribute < 6 ? attribute : 0];
        }
        mWorkingText.push_back(mComposition[i]);
    }
    if (!mComposition.empty())
        mWorkingText += kCompositionEscapeEnd;
}

// the local text with the composition spliced in at the selection mark
void UIText::BuildWorkingText() const
{
    mWorkingText.clear();
    unsigned char lastAttribute = 0;
    long index = 0;
    for (size_t i = 0; i < mLocalText.size(); ++i, ++index)
    {
        if (index == mCursorMark)
            AppendComposition(lastAttribute);
        mWorkingText.push_back(mLocalText[i]);
    }
    if (index == mCursorMark)
        AppendComposition(lastAttribute);
}

void UIText::Relayout() const
{
    if (!mTextStyle)
        return;
    const int marginRight = mMargin.right;
    const int marginBottom = mMargin.bottom;
    const int marginLeft = mMargin.left;
    const int marginTop = mMargin.top;
    const int width = GetSize().x - (marginRight + marginLeft);
    mLines->starts.clear();
    mLines->widths.clear();
    BuildWorkingText();
    mTextStyle->LayoutText(mWorkingText, static_cast<int>(mMaxLines), width, mTextSize.x, mTextSize.y, &mLines->starts, &mLines->widths, true, true, false);
    if (mTextSize.x > width)
        mTextSize.x = width;
    SetFlag(F_LayoutDirty, false);
    UISize extent(mTextSize.x + marginRight + marginLeft, mTextSize.y + marginBottom + marginTop);
    const_cast<UIText *>(this)->SetScrollExtent(extent);
    const long length = static_cast<long>(mLocalText.size());
    UIText *self = const_cast<UIText *>(this);
    if (self->mCursorMark > length)
        self->mCursorMark = length;
    if (self->mCursorPoint > length)
        self->mCursorPoint = length;
}

void UIText::SizeToContent()
{
    if (!mTextStyle)
        return;
    BuildWorkingText();
    const int maxWidth = static_cast<int>(GetMaximumSize().x) - static_cast<int>(mMargin.right) - static_cast<int>(mMargin.left);
    mTextStyle->LayoutText(mWorkingText, static_cast<int>(mMaxLines), maxWidth, mTextSize.x, mTextSize.y, &mLines->starts, &mLines->widths, true, true, false);
    SetSize(UISize(mTextSize.x + mMargin.right + 1 + mMargin.left, mTextSize.y + mMargin.bottom + mMargin.top));
}

const UISize &UIText::GetTextSize() const
{
    if (mFlags & F_LayoutDirty)
        Relayout();
    return mTextSize;
}

void UIText::GetScrollExtent(UISize &extent) const
{
    if (mFlags & F_LayoutDirty)
        Relayout();
    UIWidget::GetScrollExtent(extent);
}

void UIText::GetScrollSizes(UISize &pageSize, UISize &lineSize) const
{
    lineSize.x = 1;
    lineSize.y = mTextStyle ? static_cast<int>(mTextStyle->GetLeading()) : 1;
    pageSize.x = GetSize().x;
    pageSize.y = GetSize().y;
    pageSize.y = pageSize.y / lineSize.y;
    pageSize.y = lineSize.y * pageSize.y;
}

void UIText::SetSize(const UISize &size)
{
    if (!(mFlags & F_LayoutDirty))
    {
        UISize extent(0, 0);
        GetScrollExtent(extent);
        SetMinimumScrollExtent(extent);
    }
    SetFlag(F_LayoutDirty, true);
    UIWidget::SetSize(size);
    SetMinimumScrollExtent(UISize(0, 0));
}

bool UIText::CanSelect() const { return HasAttribute(BF_Selectable) || (mFlags & F_Editable) != 0; }

void UIText::SetSelected(const bool selected)
{
    UIWidget::SetSelected(selected);
    if (selected)
    {
        UIIMEManager &ime = UIManager::gUIManager().getUIIMEManager();
        if ((mFlags & F_IME) == 0)
        {
            ime.SetEnabled(false);
            ime.SetContextWidget(nullptr);
        }
        else
        {
            ime.SetContextWidget(this);
            ime.SetEnabled(true);
        }
        mNextBlinkTime = caretBlinkTicks() + UIClock::gUIClock().GetTime();
        mComposition.clear();
        mCompositionAttrs = nullptr;
        SetFlag(F_LayoutDirty, true);
        SetFlag(F_CaretOn, true);
        return;
    }
    mComposition.clear();
    mCompositionAttrs = nullptr;
    SetFlag(F_LayoutDirty, true);
}

// Escape drops the selection (the mark follows the point); false when there was none
bool UIText::CollapseSelectionToPoint()
{
    if (mCursorPoint == mCursorMark)
        return false;
    SetCursorMark(mCursorPoint);
    return true;
}

// the index of the character under a point (given in the scrolled coordinates of the widget)
int UIText::GetCharacterIndexAtPoint(const UIPoint &point) const
{
    if (!mTextStyle)
        return 0;
    if (mFlags & F_LayoutDirty)
        Relayout();
    const UIPoint origin = GetTextOrigin();
    const int boxWidth = GetSize().x - (mMargin.right + mMargin.left);
    return mTextStyle->GetCharacterAtPoint(mAlignment, mLines->starts, mLines->widths, origin, boxWidth, static_cast<int>(mMaxLines), point);
}

// where the character `index` of the working text is drawn (the top left corner of its cell)
UIPoint UIText::GetCursorPositionOfIndex(int index) const
{
    if (!mTextStyle)
        return UIPoint(0, 0);
    const UIPoint origin = GetTextOrigin();
    const int boxWidth = GetSize().x - (mMargin.right + mMargin.left);
    return mTextStyle->GetCharacterPosition(mAlignment, mLines->starts, mLines->widths, origin, boxWidth, index);
}

// the position of the caret.  With a composition string showing, the caret sits `GetCompCaratIndex` visible characters into it (colour escapes
// do not count).
void UIText::GetCursorPosition(UIPoint &out) const
{
    const int compositionCaret = static_cast<int>(UIManager::gUIManager().getUIIMEManager().GetCompCaratIndex());
    int index = static_cast<int>(mCursorPoint);
    if (!mComposition.empty())
    {
        const char16_t *begin = mWorkingText.c_str();
        const char16_t *end = begin + mWorkingText.size();
        const char16_t *cur = begin + index;
        bool literal = false;
        index = 0;
        if (compositionCaret != 0)
        {
            do
            {
                if (!literal && *cur == u'\\')
                {
                    int tabX = 0, anchorX = 0;
                    const char16_t *after = UITextStyle::ParseEscape(cur, end, literal, &tabX, &anchorX);
                    if (after == end)
                        break;
                    if (after == cur)
                    {
                        literal = false;
                    }
                    else
                    {
                        --index;
                        cur = after - 1;
                    }
                }
                else
                {
                    literal = false;
                }
                ++cur;
                ++index;
            } while (index != compositionCaret);
        }
        index = static_cast<int>(cur - begin);
    }
    out = GetCursorPositionOfIndex(index);
}

// scroll so that the caret cell (one line high and wide) is inside the widget
void UIText::EnsureCaretVisible()
{
    if (!mTextStyle)
        return;
    const int leading = static_cast<int>(mTextStyle->GetLeading());
    UIPoint position;
    GetCursorPosition(position);
    UIRect rect(position.x, position.y, position.x + leading, position.y + leading);
    const UIPoint &scroll = GetScrollLocation();
    if (position.y < scroll.y + mMargin.top)
    {
        rect.top = position.y - mMargin.top;
        rect.bottom -= mMargin.top;
    }
    else if (rect.bottom > scroll.y - mMargin.bottom)
    {
        rect.top = position.y + mMargin.bottom;
        rect.bottom += mMargin.bottom;
    }
    EnsureRectVisible(rect);
}

// removes the selected characters; false when nothing is selected
bool UIText::DeleteSelection()
{
    SetPreLocalized(true);
    const long length = static_cast<long>(mLocalText.size());
    if (mCursorPoint > length)
        mCursorPoint = length;
    if (mCursorPoint < 0)
        mCursorPoint = 0;
    const long low = mCursorMark <= mCursorPoint ? mCursorMark : mCursorPoint;
    const long high = mCursorPoint <= mCursorMark ? mCursorMark : mCursorPoint;
    if (low == high)
        return false;
    SetCursorMark(low);
    SetCursorPoint(low);
    if (low < 0 || low > length)
        return true;   // (the original's erase throws out_of_range)
    const size_t count = static_cast<size_t>(high - low);
    mLocalText.erase(static_cast<size_t>(low), count);
    SetFlag(F_LayoutDirty, true);
    EnsureCaretVisible();
    return true;
}

// types text over the selection.  The characters that do not fit below the maximum length are dropped (an editable box only), the caret ends
// behind the whole text offered.
void UIText::InsertText(const UIString &incoming)
{
    UIString text = incoming;
    ConvertSpecialCharacters(text);
    DeleteSelection();
    const long length = static_cast<long>(mLocalText.size());
    if (mCursorPoint > length)
        mCursorPoint = length;
    if (mCursorPoint < 0)
        mCursorPoint = 0;
    const unsigned int offered = static_cast<unsigned int>(text.size());
    const unsigned int room = (mFlags & F_Editable) != 0 ? static_cast<unsigned int>(mMaxLength - length) : 0xffffffffu;
    const unsigned int count = room <= offered ? room : offered;
    SetPreLocalized(true);
    mLocalText.insert(static_cast<size_t>(mCursorPoint), text, 0, count);
    SetFlag(F_LayoutDirty, true);
    const long end = static_cast<long>(offered) + mCursorPoint;
    SetCursorMark(end);
    SetCursorPoint(end);
    EnsureCaretVisible();
}

void UIText::CopySelectionToClipboard()
{
    const long low = mCursorMark <= mCursorPoint ? mCursorMark : mCursorPoint;
    const long high = mCursorPoint <= mCursorMark ? mCursorMark : mCursorPoint;
    if (low < high)
    {
        if (low < 0 || static_cast<size_t>(low) > mLocalText.size())
            return;   // (the original's substr throws out_of_range)
        UIClipboard::gUIClipboard().SetText(mLocalText.substr(static_cast<size_t>(low), static_cast<size_t>(high - low)));
    }
}

// an editable text takes the clipboard text (a non-unicode box refuses anything outside Latin-1)
void UIText::PasteFromClipboard()
{
    if ((mFlags & F_Editable) == 0)
        return;
    UIString pasted;
    UIClipboard::gUIClipboard().GetText(pasted);
    if ((mFlags & F_EditableUnicode) == 0)
    {
        for (size_t i = 0; i < pasted.size(); ++i)
            if (pasted[i] > 0xff)
                return;
    }
    InsertText(pasted);
}

bool UIText::MoveCaretLeftOneWord()
{
    int newPoint = 0;
    if (!UIUtils::MovePointLeftOneWord(mLocalText, static_cast<int>(mCursorPoint), newPoint))
        return false;
    SetCursorPoint(newPoint);
    return true;
}

bool UIText::MoveCaretRightOneWord()
{
    int newPoint = 0;
    if (!UIUtils::MovePointRightOneWord(mLocalText, static_cast<int>(mCursorPoint), newPoint))
        return false;
    SetCursorPoint(newPoint);
    return true;
}

// the character index the caret would reach when moved by `offset` pixels from its present position (the present index when a vertical move does
// not change the line)
int UIText::MoveCaretVertically(const UIPoint &offset)
{
    UIPoint position;
    GetCursorPosition(position);
    const UIPoint target(offset.x + position.x, offset.y + position.y);
    const int index = GetCharacterIndexAtPoint(target);
    const UIPoint landed = GetCursorPositionOfIndex(index);
    if (offset.y != 0 && position.y == landed.y)
        return static_cast<int>(mCursorPoint);
    return index;
}

bool UIText::ProcessMessage(const UIMessage &msg)
{
    if (UIWidget::ProcessMessage(msg))
        return true;
    if (!mTextStyle)
        return false;

    const bool shift = msg.Modifiers.LeftShift || msg.Modifiers.RightShift;
    const bool control = msg.Modifiers.LeftControl || msg.Modifiers.RightControl;

    switch (msg.Type)
    {
    case UIMessage::LeftMouseDown:
    {
        if (!HasAttribute(BF_Selected))
            SetSelected(true);
        const UIPoint point(msg.MouseCoords.x + GetScrollLocation().x, msg.MouseCoords.y + GetScrollLocation().y);
        const int index = GetCharacterIndexAtPoint(point);
        SetCursorMark(index);
        SetCursorPoint(index);
        mMouseDown = true;
        return true;
    }
    case UIMessage::LeftMouseUp:
        mMouseDown = false;
        return false;
    case UIMessage::MouseMove:
    {
        if (!mMouseDown || !msg.Modifiers.LeftMouseDown)
            return false;
        const UIPoint point(msg.MouseCoords.x + GetScrollLocation().x, msg.MouseCoords.y + GetScrollLocation().y);
        SetCursorPoint(GetCharacterIndexAtPoint(point));
        return true;
    }
    case UIMessage::IMEComposition:
    {
        if ((mFlags & F_IME) == 0)
            return true;
        UIIMEManager &ime = UIManager::gUIManager().getUIIMEManager();
        mComposition = ime.GetCompString();
        mCompositionAttrs = ime.GetCompStringAttrs();
        for (size_t i = 0; i < mComposition.size(); ++i)
            if (mComposition[i] > 0xff40 && mComposition[i] < 0xff5b)   // full-width Latin letters become half-width
                mComposition[i] = static_cast<UIChar>(mComposition[i] + 0x120);
        SetFlag(F_LayoutDirty, true);
        return true;
    }
    case UIMessage::IMEChangeCandidate:
    case UIMessage::IMECloseCandidate:
        return true;
    case UIMessage::IMEEndComposition:
        mComposition.clear();
        mCompositionAttrs = nullptr;
        return true;

    case UIMessage::Character:
    {
        if ((mFlags & F_Editable) == 0)
        {
            Ding();
            return true;
        }
        if ((mFlags & F_EditableUnicode) == 0 && msg.Keystroke > 0x80)
        {
            Ding();
            return true;
        }
        if (mResendCharacter)
        {
            mResendCharacter = false;
            UIManager::gUIManager().getUIIMEManager().ResendCharacter(msg.Keystroke);
            return true;
        }
        if (msg.Keystroke < 0x20)
            return true;
        if (!HasAttribute(BF_Selected))
            SetSelected(true);
        InsertText(UIString(1, static_cast<UIChar>(msg.Keystroke)));
        return true;
    }

    case UIMessage::KeyDown:
    case UIMessage::KeyRepeat:
        break;
    default:
        return false;
    }

    // key down / repeat
    if (msg.IsCopyCommand())
    {
        CopySelectionToClipboard();
        return true;
    }
    if (msg.IsCutCommand())
    {
        CopySelectionToClipboard();
        DeleteSelection();
        return true;
    }
    if (msg.IsPasteCommand())
    {
        PasteFromClipboard();
        return true;
    }
    if (msg.IsSelectAllCommand())
    {
        SetCursorMark(0);
        SetCursorPoint(static_cast<long>(mLocalText.size()));
        return true;
    }

    const unsigned short key = msg.Keystroke;
    const long length = static_cast<long>(mLocalText.size());

    // after the caret moved: a plain move drops the selection (the mark follows the point), a shifted one extends it
    const auto finishMove = [this, shift]() {
        if (!shift)
            SetCursorMark(mCursorPoint);
        return true;
    };

    if (key == UIMessage::Escape)
        return CollapseSelectionToPoint();

    if (key == UIMessage::BackSpace)
    {
        if ((mFlags & F_Editable) == 0)
            return true;
        if (!mComposition.empty())
            return true;
        if (mCursorPoint != mCursorMark)
        {
            DeleteSelection();
            return true;
        }
        if (mCursorPoint > 0)
        {
            SetCursorMark(mCursorPoint - 1);
            DeleteSelection();
        }
        return true;
    }
    if (key == UIMessage::Delete)
    {
        if ((mFlags & F_Editable) == 0)
            return true;
        if (!mComposition.empty())
            return true;
        if (mCursorPoint != mCursorMark)
        {
            DeleteSelection();
            return true;
        }
        if (mCursorPoint <= length)
        {
            SetCursorMark(mCursorPoint + 1);
            DeleteSelection();
        }
        return true;
    }
    if (key == UIMessage::LeftArrow)
    {
        if (mCursorPoint > 0 || (mCursorMark != mCursorPoint && !shift))
        {
            if (control)
            {
                if (MoveCaretLeftOneWord())
                    return finishMove();
                return true;
            }
            SetCursorPoint(mCursorPoint - 1);
            return finishMove();
        }
        return true;
    }
    if (key == UIMessage::RightArrow)
    {
        if (length <= mCursorPoint && (mCursorMark == mCursorPoint || shift))
            return true;
        if (control)
        {
            if (MoveCaretRightOneWord())
                return finishMove();
            return true;
        }
        SetCursorPoint(mCursorPoint + 1);
        return finishMove();
    }

    // the keys that move to a computed index (up / down / home / end) share the tail
    long target;
    bool homeKey = false;
    if (key == UIMessage::UpArrow)
    {
        target = MoveCaretVertically(UIPoint(0, -static_cast<int>(mTextStyle->GetLeading())));
    }
    else if (key == UIMessage::DownArrow)
    {
        target = MoveCaretVertically(UIPoint(0, static_cast<int>(mTextStyle->GetLeading())));
    }
    else if (key == UIMessage::Home)
    {
        target = 0;
        if (!control)
            target = MoveCaretVertically(UIPoint(-0x4000, 0));
        homeKey = true;
    }
    else if (key == UIMessage::End)
    {
        target = length;
        if (!control)
            target = MoveCaretVertically(UIPoint(0x4000, 0));
    }
    else if (key == UIMessage::Enter)
    {
        if (control)
            return false;
        InsertText(UIString(1, u'\n'));
        return true;
    }
    else if (key == UIMessage::Tab)
    {
        if (control)
            return false;
        InsertText(UIString(1, u'\t'));
        return true;
    }
    else
    {
        return false;
    }

    if (target == mCursorPoint && (mCursorMark == mCursorPoint || shift) && !homeKey)
        return true;
    SetCursorPoint(target);
    return finishMove();
}

UIPoint UIText::GetTextOrigin() const
{
    int y;
    if (mVerticalAlignment == 2)
    {
        UISize extent(0, 0);
        GetScrollExtent(extent);
        y = (extent.y - mTextSize.y) - mMargin.bottom;
    }
    else if (mVerticalAlignment == 1)
    {
        UISize extent(0, 0);
        GetScrollExtent(extent);
        y = ((mMargin.top - mMargin.bottom) + extent.y) / 2 - mTextSize.y / 2;
    }
    else
        y = mMargin.top;
    return UIPoint(mMargin.left, y);
}

void UIText::SetCursorPoint(long point)
{
    if (mFlags & F_LayoutDirty)
        Relayout();
    mCursorPoint = point;
    SetFlag(F_CaretOn, true);
    if (!(mFlags & (F_Editable | F_TextSelectable)))
    {
        if (mCursorPoint != mCursorMark)
            SetCursorMark(mCursorPoint);
    }
    EnsureCaretVisible();
}

void UIText::GetLinkPropertyNames(UIPropertyNameVector &in) const
{
    in.push_back(PropertyName::PreLocalized);
    in.push_back(PropertyName::Font);
    in.push_back(PropertyName::Text);
    UIWidget::GetLinkPropertyNames(in);
}

void UIText::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    if (!forCopy)
    {
        UIPalette::AppendPropertyNames(TUIText, in);   // PalText
    in.push_back(PropertyName::ColorCarat);
    in.push_back(PropertyName::ColorSelection);
    in.push_back(PropertyName::CursorMark);
    in.push_back(PropertyName::CursorPoint);
    in.push_back(PropertyName::Editable);
    in.push_back(PropertyName::EditableUnicode);
    in.push_back(PropertyName::LocalText);
    in.push_back(PropertyName::Margin);
    in.push_back(PropertyName::MaxLines);
    in.push_back(PropertyName::OpacityCarat);
    in.push_back(PropertyName::OpacitySelection);
    in.push_back(PropertyName::PreLocalized);
    in.push_back(PropertyName::Font);
    in.push_back(PropertyName::Text);
    in.push_back(PropertyName::TextAlignment);
    in.push_back(PropertyName::TextAlignmentVertical);
    in.push_back(PropertyName::TextColor);
    in.push_back(PropertyName::TextCapital);
    in.push_back(PropertyName::TextUnroll);
    in.push_back(PropertyName::TextUnrollOnce);
    in.push_back(PropertyName::TextUnrollSpeed);
    in.push_back(PropertyName::TextUnrollSound);
    in.push_back(PropertyName::TruncateElipsis);
    in.push_back(PropertyName::TextSelectable);
    in.push_back(PropertyName::IME);
    }
    UIWidget::GetPropertyNames(in, forCopy);
}

bool UIText::SetProperty(const UILowerString &name, const UIString &value)
{
    bool b = false;
    if (name == PropertyName::Font)
    {
        UITextStyle *style = UITextStyleManager::GetInstance().GetTextStyle(value);
        if (style || value.empty())
        {
            SetTextStyle(style);
            return true;
        }
        return UIWidget::SetProperty(name, value);
    }
    if (name == PropertyName::Text)
    {
        SetText(value);
        return true;
    }
    if (name == PropertyName::LocalText)
    {
        SetLocalText(value);
        return true;
    }
    if (name == PropertyName::IME)
    {
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        SetFlag(F_IME, b);
        if (b)
        {
            SetFlag(F_Editable, true);
            SetFlag(F_EditableUnicode, true);
        }
        return true;
    }
    if (name == PropertyName::EditableUnicode)
    {
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        SetFlag(F_EditableUnicode, b);
        return true;
    }
    if (name == PropertyName::Margin)
        return UIUtils::ParseRect(value, mMargin);
    if (name == PropertyName::TextColor)
        return UIUtils::ParseColor(value, mTextColor);
    if (name == PropertyName::TextCapital)
    {
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        SetTextCapital(b);
        return true;
    }
    if (name == PropertyName::TextUnroll)
    {
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        SetTextUnroll(b);
        return true;
    }
    if (name == PropertyName::TextUnrollOnce)
    {
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        SetFlag(F_TextUnrollOnce, b);
        return true;
    }
    if (name == PropertyName::TextUnrollSpeed)
    {
        float speed = 0.0f;
        if (!UIUtils::ParseFloat(value, speed))
            return false;
        mUnrollSpeed = speed;
        return true;
    }
    if (name == PropertyName::TextUnrollSound)
    {
        mUnrollSound = UIUnicode::wideToNarrow(value);
        return true;
    }
    if (name == PropertyName::TextAlignment)
    {
        int alignment = 0;
        if (!UITextStyle::ParseHorizontalAlignment(value, alignment))
            return false;
        mAlignment = alignment;
        return true;
    }
    if (name == PropertyName::TextAlignmentVertical)
    {
        int alignment = 0;
        if (!parseVerticalAlignment(value, alignment))
            return false;
        mVerticalAlignment = alignment;
        return true;
    }
    if (name == PropertyName::MaxLines)
    {
        long lines = mMaxLines;
        const bool ok = UIUtils::ParseLong(value, lines);
        mMaxLines = lines;
        return ok;
    }
    if (name == PropertyName::TruncateElipsis)
    {
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        SetFlag(F_TruncateEllipsis, b);
        return true;
    }
    if (name == PropertyName::CursorMark)
    {
        long mark = 0;
        if (!UIUtils::ParseLong(value, mark))
            return false;
        SetCursorMark(mark);
        return true;
    }
    if (name == PropertyName::CursorPoint)
    {
        long point = 0;
        if (!UIUtils::ParseLong(value, point))
            return false;
        SetCursorPoint(point);
        return true;
    }
    if (name == PropertyName::Editable)
    {
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        SetFlag(F_Editable, b);
        return true;
    }
    if (name == PropertyName::ColorCarat)
    {
        UIColor c(0, 0, 0, 0);
        if (!UIUtils::ParseColor(value, c))
            return false;
        mColorCarat = UIColor(c.r, c.g, c.b, mColorCarat.a);
        return true;
    }
    if (name == PropertyName::ColorSelection)
    {
        UIColor c(0, 0, 0, 0);
        if (!UIUtils::ParseColor(value, c))
            return false;
        mColorSelection = UIColor(c.r, c.g, c.b, mColorSelection.a);
        return true;
    }
    if (name == PropertyName::OpacityCarat)
    {
        float opacity = 0.0f;
        if (!UIUtils::ParseFloat(value, opacity))
            return false;
        mColorCarat.a = static_cast<unsigned char>(UIFtol(static_cast<double>(opacity * 255.0f)));
        return true;
    }
    if (name == PropertyName::OpacitySelection)
    {
        float opacity = 0.0f;
        if (!UIUtils::ParseFloat(value, opacity))
            return false;
        mColorSelection.a = static_cast<unsigned char>(UIFtol(static_cast<double>(opacity * 255.0f)));
        return true;
    }
    if (name == PropertyName::PreLocalized)
    {
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        SetFlag(F_PreLocalized, b);
        if (b && !mTextSource.empty())
            mTextSource.clear();
        return true;
    }
    if (name == PropertyName::TextSelectable)
    {
        if (!UIUtils::ParseBoolean(value, b))
            return false;
        SetFlag(F_TextSelectable, b);
        if (!b)
            SetCursorMark(mCursorPoint);
        return true;
    }
    UIPalette::TrySetProperty(*this, name, value);
    return UIWidget::SetProperty(name, value);
}

bool UIText::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == PropertyName::Font)
    {
        if (!mTextStyle)
            return UIWidget::GetProperty(name, value);
        value = mTextStyle->GetFontName();
        return true;
    }
    if (name == PropertyName::Text)
    {
        value = mTextSource;
        return true;
    }
    if (name == PropertyName::LocalText)
    {
        value = mLocalText;
        return true;
    }
    if (name == PropertyName::IME)
        return UIUtils::FormatBoolean(value, (mFlags & F_IME) != 0);
    if (name == PropertyName::Margin)
        return UIUtils::FormatRect(value, mMargin);
    if (name == PropertyName::EditableUnicode)
        return UIUtils::FormatBoolean(value, (mFlags & F_EditableUnicode) != 0);
    if (name == PropertyName::TextColor)
        return UIUtils::FormatColor(value, mTextColor);
    if (name == PropertyName::TextCapital)
        return UIUtils::FormatBoolean(value, (mFlags & F_TextCapital) != 0);
    if (name == PropertyName::TextUnroll)
        return UIUtils::FormatBoolean(value, (mFlags & F_TextUnroll) != 0);
    if (name == PropertyName::TextUnrollOnce)
        return UIUtils::FormatBoolean(value, (mFlags & F_TextUnrollOnce) != 0);
    if (name == PropertyName::TextUnrollSpeed)
        return UIUtils::FormatFloat(value, mUnrollSpeed);
    if (name == PropertyName::TextUnrollSound)
    {
        value = UIUnicode::narrowToWide(mUnrollSound);
        return true;
    }
    if (name == PropertyName::TextAlignment)
    {
        UITextStyle::FormatHorizontalAlignment(value, mAlignment);
        return true;
    }
    if (name == PropertyName::TextAlignmentVertical)
    {
        formatVerticalAlignment(value, mVerticalAlignment);
        return true;
    }
    if (name == PropertyName::MaxLines)
        return UIUtils::FormatLong(value, mMaxLines);
    if (name == PropertyName::TruncateElipsis)
        return UIUtils::FormatBoolean(value, (mFlags & F_TruncateEllipsis) != 0);
    if (name == PropertyName::CursorMark)
        return UIUtils::FormatLong(value, mCursorMark);
    if (name == PropertyName::CursorPoint)
        return UIUtils::FormatLong(value, mCursorPoint);
    if (name == PropertyName::Editable)
        return UIUtils::FormatBoolean(value, (mFlags & F_Editable) != 0);
    if (name == PropertyName::ColorCarat)
        return UIUtils::FormatColor(value, mColorCarat);
    if (name == PropertyName::ColorSelection)
        return UIUtils::FormatColor(value, mColorSelection);
    if (name == PropertyName::OpacityCarat)
        return UIUtils::FormatFloat(value, static_cast<float>(mColorCarat.a) * kOneOver255);
    if (name == PropertyName::OpacitySelection)
        return UIUtils::FormatFloat(value, static_cast<float>(mColorSelection.a) * kOneOver255);
    if (name == PropertyName::PreLocalized)
        return UIUtils::FormatBoolean(value, (mFlags & F_PreLocalized) != 0);
    if (name == PropertyName::TextSelectable)
        return UIUtils::FormatBoolean(value, (mFlags & F_TextSelectable) != 0);
    return UIWidget::GetProperty(name, value);
}

void UIText::CopyPropertiesFrom(const UIBaseObject &rhs)
{
    if (rhs.IsA(TUIText))
    {
        const UIText &t = static_cast<const UIText &>(rhs);
        SetTextStyle(t.mTextStyle);
        SetFlag(F_PreLocalized, (t.mFlags & F_PreLocalized) != 0);
        if ((t.mFlags & F_PreLocalized) && !mTextSource.empty())
            mTextSource.clear();
        mMaxLines = t.mMaxLines;
        SetText(t.mTextSource);
        if (t.mFlags & F_PreLocalized)
            SetLocalText(t.mLocalText);
        mMargin = t.mMargin;
        mTextColor = t.mTextColor;
        SetTextCapital((t.mFlags & F_TextCapital) != 0);
        SetTextUnroll((t.mFlags & F_TextUnroll) != 0);
        SetFlag(F_TextUnrollOnce, (t.mFlags & F_TextUnrollOnce) != 0);
        mUnrollSpeed = t.mUnrollSpeed;
        mUnrollSound = t.mUnrollSound;
        mAlignment = t.mAlignment;
        mVerticalAlignment = t.mVerticalAlignment;
        SetFlag(F_TruncateEllipsis, (t.mFlags & F_TruncateEllipsis) != 0);
        SetCursorMark(t.mCursorMark);
        SetCursorPoint(t.mCursorPoint);
        SetFlag(F_Editable, (t.mFlags & F_Editable) != 0);
        SetFlag(F_EditableUnicode, (t.mFlags & F_EditableUnicode) != 0);
        mColorCarat = t.mColorCarat;
        mColorSelection = t.mColorSelection;
        SetFlag(F_IME, (t.mFlags & F_IME) != 0);
        SetFlag(F_TextSelectable, (t.mFlags & F_TextSelectable) != 0);
        if (!(t.mFlags & F_TextSelectable))
            SetCursorMark(mCursorPoint);
        SetFlag(F_EditableUnicode, (t.mFlags & F_EditableUnicode) != 0);
        UIPalette::CopyPropertiesFrom(TUIText, *this, rhs);
    }
    UIWidget::CopyPropertiesFrom(rhs);
}

void UIText::Render(UICanvas &canvas) const
{
    // the caret blinks while the editable text is selected
    if ((mFlags & F_Editable) && HasAttribute(BF_Selected))
    {
        const unsigned int now = UIClock::gUIClock().GetTime();
        if (mNextBlinkTime < now)
        {
            const unsigned int period = caretBlinkTicks();
            SetFlag(F_CaretOn, !(mFlags & F_CaretOn));
            mNextBlinkTime = (period - now % period) + now;
        }
    }

    const unsigned int now = UIClock::gUIClock().GetTime();
    if (mFlags & F_TextUnroll)
    {
        const long count = static_cast<long>(UIFtol(static_cast<double>(static_cast<float>(static_cast<int>(now - mUnrollStartTime)) * (1.0f / 60.0f) * mUnrollSpeed)));
        if (count != mUnrollCount)
        {
            mUnrollCount = count;
            if (!mUnrollSound.empty())
                UIManager::gUIManager().PlaySound(mUnrollSound.c_str());       // played through the UI sound canvas
            if ((mFlags & F_TextUnrollOnce) && static_cast<long>(mLocalText.size()) <= mUnrollCount)
                const_cast<UIText *>(this)->SetTextUnroll(false);
        }
    }
    mLastTime = now;

    RenderDefault(canvas);

    if (!mTextStyle)
        return;
    const UIPoint &location = GetScrollLocation();
    if (!canvas.Clip(mMargin.left + location.x, mMargin.top + location.y, GetSize().x - mMargin.right + location.x, GetSize().y - mMargin.bottom + location.y))
        return;
    if (mFlags & F_LayoutDirty)
        Relayout();

    const UIPoint origin = GetTextOrigin();
    const int selectionMin = mCursorPoint <= mCursorMark ? static_cast<int>(mCursorPoint) : static_cast<int>(mCursorMark);
    const int selectionMax = mCursorPoint <= mCursorMark ? static_cast<int>(mCursorMark) : static_cast<int>(mCursorPoint);
    const UISize box(GetSize().x - (mMargin.right + mMargin.left), GetSize().y - (mMargin.bottom + mMargin.top));

    const UIColor savedColor = canvas.GetColor();
    const float savedOpacity = canvas.GetOpacity();

    // the selection highlight
    {
        UIColor c = savedColor;
        modulate(c, savedColor, mColorSelection);
        canvas.SetColor(c);
        canvas.SetOpacity(static_cast<float>(mColorSelection.a) * kOneOver255 * savedOpacity);
        mTextStyle->RenderSelection(mAlignment, mLines->starts, mLines->widths, canvas, origin, box, static_cast<int>(mMaxLines), selectionMin, selectionMax);
        canvas.SetOpacity(savedOpacity);
    }

    // the text
    {
        canvas.SetColor(savedColor);
        UIColor c = savedColor;
        modulate(c, savedColor, mTextColor);
        canvas.SetColor(c);
        UIRectangleStyle *background = GetRectangleStyles() ? GetRectangleStyles()->GetStyleAt(UIWidgetRectangleStyles::S_Text) : nullptr;
        mTextStyle->RenderText(mAlignment, mLines->starts, mLines->widths, canvas, origin, box, static_cast<int>(mMaxLines), (mFlags & F_TruncateEllipsis) != 0,
                               static_cast<int>(mUnrollCount), background);
        canvas.SetColor(savedColor);
    }

    // the caret
    if ((mFlags & F_Editable) && HasAttribute(BF_Selected) && (mFlags & F_CaretOn))
    {
        UIPoint position;
        GetCursorPosition(position);
        const int leading = static_cast<int>(mTextStyle->GetLeading());
        const int width = leading / 5 > 1 ? leading / 5 : 1;
        const UIRect rect(position.x, position.y, position.x + width, position.y + leading);
        canvas.SetOpacity(static_cast<float>(mColorCarat.a) * kOneOver255 * canvas.GetOpacity());
        canvas.ClearTo(mColorCarat, rect);
        canvas.SetOpacity(savedOpacity);
    }
}

// additive setters: the list / table renderers set these directly on the style's default text object
void UIText::SetPreLocalized(bool preLocalized)
{
    SetFlag(F_PreLocalized, preLocalized);
    if (preLocalized && !mTextSource.empty())
        mTextSource.clear();
}

void UIText::SetTruncateElipsis(bool truncate) { SetFlag(F_TruncateEllipsis, truncate); }
