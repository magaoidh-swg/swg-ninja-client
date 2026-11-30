// UITextbox.cpp -- see UITextbox.h.  Floating point: the retail client runs x87 in 24-bit precision, i.e. single precision here.
#include "UITextbox.h"
#include "UIGridStyle.h"

#include "UICanvas.h"
#include "UIClipboard.h"
#include "UIClock.h"
#include "UICursor.h"
#include "UIEventCallback.h"
#include "UIFontCharacter.h"
#include "UIIMEManager.h"
#include "UIManager.h"
#include "UIMessage.h"
#include "UITextStyle.h"
#include "UITextboxStyle.h"
#include "UIUtils.h"

#include <cstdlib>
#include <cwchar>
#include <cwctype>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

const char *const UITextbox::TypeName = "Textbox";

#define UI_TEXTBOX_NAME(n) const UILowerString UITextbox::PropertyName::n(#n)
UI_TEXTBOX_NAME(MaxLength);
UI_TEXTBOX_NAME(MaxLines);
UI_TEXTBOX_NAME(OnChange);
UI_TEXTBOX_NAME(OnOverflow);
UI_TEXTBOX_NAME(Password);
UI_TEXTBOX_NAME(Style);
UI_TEXTBOX_NAME(Text);
UI_TEXTBOX_NAME(LocalText);
UI_TEXTBOX_NAME(WrapWidth);
UI_TEXTBOX_NAME(Editable);
UI_TEXTBOX_NAME(EditableUnicode);
UI_TEXTBOX_NAME(TextColor);
UI_TEXTBOX_NAME(NumericInteger);
UI_TEXTBOX_NAME(NumericFloat);
UI_TEXTBOX_NAME(NumericNegative);
UI_TEXTBOX_NAME(IME);
#undef UI_TEXTBOX_NAME
const UILowerString UITextbox::MethodName::IsEmpty("IsEmpty");

namespace
{
    const UIChar kWhitespace[] = { u' ', u'\n', u'\r', u'\t', 0 };

    // the colour escapes the IME composition attributes map to, and the terminator that restores the text colour
    const char16_t *const kCompositionEscape[6] = { u"\\#DDDD00", u"\\#00DD00", u"\\#DDDDDD", u"\\#0000DD", u"\\#DD0000", u"\\#DDDDDD" };
    const char16_t *const kEscapeEnd = u"\\#.";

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

    bool equalsIgnoringCase(const UIString &value, const char16_t *name)
    {
        size_t i = 0;
        for (; i < value.size() && name[i]; ++i)
            if (std::towlower(static_cast<wint_t>(value[i])) != std::towlower(static_cast<wint_t>(name[i])))
                return false;
        return i == value.size() && name[i] == 0;
    }

    void setBit(unsigned short &bits, unsigned int mask, bool on) { bits = static_cast<unsigned short>(on ? (bits | mask) : (bits & ~mask)); }

}

UITextbox::UITextbox()
    : mStyle(nullptr), mCaratIndex(0), mCaratRect(0, 0, 0, 0), mCaratPos(0, 0), mSelectionStart(0), mSelectionEnd(0), mSelectionFixedEnd(0), mWrapWidth(NoWrapping),
      mNextCaratBlinkTime(0), mTextboxAttributeBits(TABF_Editable | TABF_KeyClickOn), mMaxLines(1), mMaxLength(-1), mTextDirty(false), mTextColor(255, 255, 255, 255),
      mMaximumCharacters(0x1000000), mConsumeNextCharacter(false), mCompositionAttrs(nullptr)
{
    ClearSelection();
}

UITextbox::~UITextbox() { SetStyle(nullptr); }

bool UITextbox::IsA(const UITypeID type) const { return type == TUITextbox || UIWidget::IsA(type); }
const char *UITextbox::GetTypeName() const { return TypeName; }
UIBaseObject *UITextbox::Clone() const { return new UITextbox; }
UIStyle *UITextbox::GetStyle() const { return mStyle; }
void UITextbox::ResetLocalizedStrings() { SetText(mText); }
bool UITextbox::CanSelect() const { return UIWidget::CanSelect() && GetEditable(); }

UITextStyle *UITextbox::GetCurrentFont() const { return mStyle ? mStyle->GetTextStyle(GetVisualState()) : nullptr; }

void UITextbox::SetText(const UIString &text)
{
    if (&mText != &text)
        mText = text;
    UIManager::UpdateTooltip(mText, mLocalText);
    SetLocalText(mLocalText);
}

// the text is cut at the maximum number of characters, the caret and selection are kept inside it
void UITextbox::SetLocalText(const UIString &text)
{
    if (static_cast<size_t>(mMaximumCharacters) < text.size())
    {
        const UIString cut = text.substr(0, static_cast<size_t>(mMaximumCharacters));
        mLocalText = cut;
    }
    else if (&mLocalText != &text)
    {
        mLocalText = text;
    }
    const long length = static_cast<long>(mLocalText.size());
    if (length < mCaratIndex)
        mCaratIndex = length;
    if (length < mSelectionStart)
        mSelectionStart = length;
    if (length < mSelectionEnd)
        mSelectionEnd = length;
    if (length < mSelectionFixedEnd)
        mSelectionFixedEnd = length;
    mTextDirty = true;
}

void UITextbox::SetStyle(UITextboxStyle *style)
{
    if (style)
        style->Attach(this);
    if (mStyle)
        mStyle->Detach(this);
    mStyle = style;
    mTextDirty = true;
}

UICursor *UITextbox::GetMouseCursor() const
{
    UICursor *cursor = UIWidget::GetMouseCursor();
    if (!cursor && mStyle)
        cursor = mStyle->GetCursor();
    return cursor;
}

void UITextbox::GetScrollExtent(UISize &extent) const
{
    if (mTextDirty)
        const_cast<UITextbox *>(this)->CacheTextMeasurements();
    UIWidget::GetScrollExtent(extent);
}

void UITextbox::GetScrollSizes(UISize &pageSize, UISize &lineSize) const
{
    pageSize = GetSize();
    if (mStyle)
    {
        UIRect padding(0, 0, 0, 0);
        mStyle->GetTextPadding(padding);
        pageSize.x -= padding.right + padding.left;
        pageSize.y -= padding.bottom + padding.top;
    }
    lineSize = UISize(1, 1);
}

void UITextbox::SetSize(const UISize &size)
{
    mTextDirty = true;
    UIWidget::SetSize(size);
}

void UITextbox::SelectAll()
{
    mSelectionStart = 0;
    mSelectionEnd = static_cast<long>(mLocalText.size());
}

void UITextbox::SetSelected(const bool selected)
{
    UIWidget::SetSelected(selected);
    UIIMEManager &ime = UIManager::gUIManager().getUIIMEManager();
    if (!selected)
    {
        if (!mComposition.empty())
            mComposition.clear();
        mCompositionAttrs = nullptr;
        mTextDirty = true;
        return;
    }
    if ((mTextboxAttributeBits & TABF_IME) != 0)
    {
        ime.SetContextWidget(this);
        ime.SetEnabled(true);
        UIMessage sync;
        sync.Type = UIMessage::IMEComposition;
        ProcessMessage(sync);   // sync the box with the current composition
        ResetCarat();
        return;
    }
    ime.SetEnabled(false);
    ime.SetContextWidget(nullptr);
    ResetCarat();
}

// ------------------------------------------------------------------------------------------------------------------------------------ flags

void UITextbox::SetEditable(bool b) { setBit(mTextboxAttributeBits, TABF_Editable, b); }
void UITextbox::SetIMEEnabled(bool b) { setBit(mTextboxAttributeBits, TABF_IME, b); }
void UITextbox::SetKeyClickOn(bool b) { setBit(mTextboxAttributeBits, TABF_KeyClickOn, b); }
void UITextbox::SetTextColorOverride(bool b) { setBit(mTextboxAttributeBits, TABF_TextColorOverride, b); }

// integer and float mode exclude each other.  The original then calls an empty function (emptyTextValidationHook, a bare ret), which has no
// counterpart here.
void UITextbox::SetNumericInteger(bool b)
{
    if (b)
    {
        mTextboxAttributeBits |= TABF_NumericInteger;
        SetNumericFloat(false);
        return;
    }
    mTextboxAttributeBits = static_cast<unsigned short>(mTextboxAttributeBits & ~TABF_NumericInteger);
}

void UITextbox::SetNumericFloat(bool b)
{
    if (b)
    {
        mTextboxAttributeBits |= TABF_NumericFloat;
        SetNumericInteger(false);
        return;
    }
    mTextboxAttributeBits = static_cast<unsigned short>(mTextboxAttributeBits & ~TABF_NumericFloat);
}

void UITextbox::SetNumericNegative(bool b) { setBit(mTextboxAttributeBits, TABF_NumericNegative, b); }
void UITextbox::SetEditableUnicode(bool b) { setBit(mTextboxAttributeBits, TABF_EditableUnicode, b); }

void UITextbox::SetMaximumCharacters(int maximum) { mMaximumCharacters = maximum < 0 ? 0 : maximum; }

int UITextbox::GetNumericIntegerValue() const
{
    return std::atoi(UIUnicode::wideToNarrow(mLocalText).c_str());
}

float UITextbox::GetNumericFloatValue() const
{
    return static_cast<float>(std::atof(UIUnicode::wideToNarrow(mLocalText).c_str()));
}

void UITextbox::Ding() const { UIManager::gUIManager().PlaySoundGenericNegative(); }

// ------------------------------------------------------------------------------------------------------------------------------------ selection

bool UITextbox::ClearSelection()
{
    if (mSelectionStart == -1 && mSelectionEnd == -1 && mSelectionFixedEnd == -1)
        return false;
    mSelectionStart = -1;
    mSelectionEnd = -1;
    mSelectionFixedEnd = -1;
    return true;
}

void UITextbox::ModifySelection(long newFloatingEnd)
{
    if (mSelectionStart == -1)
    {
        mSelectionEnd = newFloatingEnd;
        mSelectionFixedEnd = newFloatingEnd;
        mSelectionStart = newFloatingEnd;
        return;
    }
    if (newFloatingEnd < mSelectionFixedEnd)
    {
        mSelectionStart = newFloatingEnd;
        mSelectionEnd = mSelectionFixedEnd;
        return;
    }
    mSelectionEnd = newFloatingEnd;
    mSelectionStart = mSelectionFixedEnd;
}

void UITextbox::DeleteSelection(bool dingOnFailure)
{
    if (GetEditable() && mSelectionStart != -1)
    {
        const size_t start = static_cast<size_t>(mSelectionStart);
        if (start > mLocalText.size())
            return;   // (the original throws out_of_range)
        mLocalText.erase(start, static_cast<size_t>(mSelectionEnd - mSelectionStart));
        mCaratIndex = mSelectionStart;
        ClearSelection();
        mTextDirty = true;
        return;
    }
    if (dingOnFailure)
        Ding();
}

// A password box never copies (it only empties the clipboard object's own text).
void UITextbox::CopySelectionToClipboard()
{
    if ((mTextboxAttributeBits & TABF_Password) != 0)
    {
        UIClipboard::gUIClipboard().EraseText();
        return;
    }
    if (mSelectionStart != mSelectionEnd)
    {
        if (mSelectionStart < 0 || static_cast<size_t>(mSelectionStart) > mLocalText.size())
            return;   // (the original throws out_of_range)
        UIClipboard::gUIClipboard().SetText(mLocalText.substr(static_cast<size_t>(mSelectionStart), static_cast<size_t>(mSelectionEnd - mSelectionStart)));
    }
}

void UITextbox::PasteFromClipboard()
{
    if (!GetEditable())
    {
        Ding();
        return;
    }
    UIString pasted;
    UIClipboard::gUIClipboard().GetText(pasted);
    if (!IsEditableUnicode())
    {
        for (size_t i = 0; i < pasted.size(); ++i)
            if (pasted[i] > 0xff)   // anything outside the Latin-1 range
            {
                Ding();
                return;
            }
    }
    if (static_cast<size_t>(mCaratIndex) > mLocalText.size())
        return;   // (the original throws out_of_range)
    mLocalText.insert(static_cast<size_t>(mCaratIndex), pasted);
    mCaratIndex += static_cast<long>(pasted.size());
    mTextDirty = true;
    if (IsNumericInteger() && mLocalText.size() > 8)
    {
        mLocalText.erase(9);
        Ding();
        const long length = static_cast<long>(mLocalText.size());
        if (length < mCaratIndex)
            mCaratIndex = length;
    }
    ScrollCaratOnScreen();
    CalculateCaratRect();
}

// selects the word (the run between whitespace) around the caret
void UITextbox::SelectCurrentWord()
{
    if (mCaratIndex < 0)
        return;
    const size_t npos = UIString::npos;
    size_t start = mLocalText.find_last_of(kWhitespace, static_cast<size_t>(mCaratIndex));
    size_t end = mLocalText.find_first_of(kWhitespace, static_cast<size_t>(mCaratIndex));
    if (start == npos)
        start = 0;
    if (end == npos)
        end = mLocalText.size();
    if (start == end)
    {
        start = mLocalText.find_last_not_of(kWhitespace, static_cast<size_t>(mCaratIndex));
        end = mLocalText.find_first_not_of(kWhitespace, static_cast<size_t>(mCaratIndex));
    }
    if (start == npos)
        start = 0;
    else if (mLocalText[start] == u' ')
        ++start;
    if (end == npos)
        end = mLocalText.size();

    mCaratIndex = static_cast<long>(end);
    if (start == end)
    {
        mSelectionStart = -1;
        mSelectionEnd = -1;
        mSelectionFixedEnd = -1;
    }
    else
    {
        mSelectionStart = static_cast<long>(start);
        mSelectionEnd = static_cast<long>(end);
        mSelectionFixedEnd = static_cast<long>(end);
        mCaratIndex = static_cast<long>(start);
        CalculateCaratRect();
        ScrollCaratOnScreen();
        mCaratIndex = static_cast<long>(end);
    }
    CalculateCaratRect();
    ScrollCaratOnScreen();
}

// ------------------------------------------------------------------------------------------------------------------------------------ key handling

bool UITextbox::performDeleteKey(bool doHandleTextChanged, bool isShiftDown)
{
    const long oldCaret = mCaratIndex;
    bool changed = false;
    if (mSelectionStart == -1)
    {
        if (static_cast<size_t>(mCaratIndex) == mLocalText.size() || !GetEditable())
        {
            Ding();
        }
        else
        {
            mLocalText.erase(static_cast<size_t>(mCaratIndex), 1);
            changed = true;
        }
    }
    else
    {
        DeleteSelection(true);
        changed = true;
    }
    if (doHandleTextChanged)
        handleTextChanged(oldCaret, changed, isShiftDown);
    return changed;
}

bool UITextbox::performBackspaceKey(bool doHandleTextChanged, bool isShiftDown)
{
    const long oldCaret = mCaratIndex;
    bool changed = false;
    if (mSelectionStart == -1)
    {
        if (mCaratIndex == 0 || !GetEditable())
        {
            Ding();
        }
        else
        {
            --mCaratIndex;
            mLocalText.erase(static_cast<size_t>(mCaratIndex), 1);
            changed = true;
        }
    }
    else
    {
        DeleteSelection(true);
        changed = true;
    }
    if (doHandleTextChanged)
        handleTextChanged(oldCaret, changed, isShiftDown);
    return changed;
}

void UITextbox::handleTextChanged(long oldCaratIndex, bool textChanged, bool isShiftDown)
{
    if (!isShiftDown)
    {
        ClearSelection();
        if (!textChanged)
        {
            ResetCarat();
            ScrollCaratOnScreen();
            return;
        }
    }
    else if (!textChanged)
    {
        if (mSelectionStart == -1)
            ModifySelection(oldCaratIndex);
        ModifySelection(mCaratIndex);
        ResetCarat();
        ScrollCaratOnScreen();
        return;
    }
    mTextDirty = true;
    SendCallback(&UIEventCallback::OnTextboxChanged, PropertyName::OnChange);
    SendDataChangedCallback(PropertyName::LocalText, mLocalText);
    if (mStyle && (mTextboxAttributeBits & TABF_KeyClickOn) != 0)
        mStyle->PlayKeyclickSound();
    ResetCarat();
    ScrollCaratOnScreen();
}

bool UITextbox::ProcessMessage(const UIMessage &msg)
{
    if (UIWidget::ProcessMessage(msg))
        return true;

    switch (msg.Type)
    {
    case UIMessage::KeyDown:
    case UIMessage::KeyRepeat:
    {
        const long oldCaret = mCaratIndex;
        bool changed = false;
        if (msg.IsCopyCommand())
        {
            CopySelectionToClipboard();
            return true;
        }
        if (msg.IsCutCommand())
        {
            CopySelectionToClipboard();
            DeleteSelection(false);
            return true;
        }
        if (msg.IsPasteCommand())
        {
            DeleteSelection(false);
            PasteFromClipboard();
            return true;
        }
        const bool shift = msg.Modifiers.isShiftDown();
        const bool control = msg.Modifiers.isControlDown();
        const unsigned short key = msg.Keystroke;
        if (key == UIMessage::BackSpace)
        {
            if (mComposition.empty())
                changed = performBackspaceKey(false, shift);
        }
        else if (key == UIMessage::Delete)
        {
            if (mComposition.empty())
                changed = performDeleteKey(false, shift);
        }
        else if (key == UIMessage::Escape)
        {
            return ClearSelection();
        }
        else if (key == UIMessage::LeftArrow)
        {
            if (control)
                MoveCaratLeftOneWord();
            else
                MoveCaratLeft();
        }
        else if (key == UIMessage::RightArrow)
        {
            if (control)
                MoveCaratRightOneWord();
            else
                MoveCaratRight();
        }
        else if (key == UIMessage::UpArrow)
        {
            MoveCaratUp();
        }
        else if (key == UIMessage::DownArrow)
        {
            MoveCaratDown();
        }
        else if (key == UIMessage::Home)
        {
            if (control)
                MoveCaratToStartOfDocument();
            else
                MoveCaratToStartOfLine();
        }
        else if (key == UIMessage::End)
        {
            if (control)
                MoveCaratToEndOfDocument();
            else
                MoveCaratToEndOfLine();
        }
        else if (key == UIMessage::Enter)
        {
            if (control || mMaxLines == 1)
                return false;   // a one line box does not eat Enter
        }
        else
        {
            return false;
        }
        handleTextChanged(oldCaret, changed, shift);
        return true;
    }

    case UIMessage::Character:
    {
        if (mConsumeNextCharacter)
        {
            mConsumeNextCharacter = false;
            UIManager::gUIManager().getUIIMEManager().ResendCharacter(msg.Keystroke);
            ScrollCaratOnScreen();
            return true;
        }
        if (!GetEditable())
        {
            Ding();
            ScrollCaratOnScreen();
            return true;
        }
        if (msg.Keystroke > 0x1f)
        {
            if (!HasAttribute(BF_Selected))
                SetSelected(true);

            bool rejected = false;
            if (msg.Keystroke == u'-' && IsNumericNegative() && (IsNumericFloat() || IsNumericInteger()))
            {
                if (mCaratIndex != 0 || mLocalText.find(u'-') != UIString::npos)
                    rejected = true;
            }
            // the NARROW CRT isdigit (__mb_cur_max <= 1 -> _pctype[c] & _DIGIT) on the UTF-16 keystroke, "C" locale: only '0'..'9' below
            // 0x100 (std::iswdigit would also accept the superscripts 0xb2 / 0xb3 / 0xb9).  For c >= 0x100 the original reads past the 257 entry
            // table (undefined, not reproducible); such a character counts as not a digit here.
            else if (!UICType::isDigit(msg.Keystroke))
            {
                if (IsNumericInteger())
                    rejected = true;
                else if (IsNumericFloat() && (msg.Keystroke != u'.' || mLocalText.find(u'.') != UIString::npos))
                    rejected = true;
            }
            if (!rejected && !IsEditableUnicode() && msg.Keystroke > 0x80)
                rejected = true;
            if (rejected)
            {
                Ding();
                ScrollCaratOnScreen();
                return true;
            }

            UIChar ch = msg.Keystroke;
            if (ch == 0xd)
                ch = 10;
            DeleteSelection(false);

            if (0 < mMaxLength && static_cast<size_t>(mMaxLength) < mLocalText.size())
            {
                SendCallback(&UIEventCallback::OnTextboxOverflow, PropertyName::OnOverflow);
                ScrollCaratOnScreen();
                return true;
            }
            if (IsNumericInteger() && mLocalText.size() > 7)
            {
                Ding();
                ScrollCaratOnScreen();
                return true;
            }
            if (!IsAtMaximumCharacters())
            {
                mLocalText.insert(static_cast<size_t>(mCaratIndex), 1, ch);
                ++mCaratIndex;
            }
            CacheTextMeasurements();
            if (0 < mMaxLines && static_cast<size_t>(mMaxLines) < mLinePointers.size() - 1)
            {
                // too many lines: the character (and everything after the caret) is removed again
                --mCaratIndex;
                mLocalText.erase(static_cast<size_t>(mCaratIndex));
                mTextDirty = true;
                SendCallback(&UIEventCallback::OnTextboxOverflow, PropertyName::OnOverflow);
                ScrollCaratOnScreen();
                return true;
            }
            mTextDirty = true;
            SendCallback(&UIEventCallback::OnTextboxChanged, PropertyName::OnChange);
            SendDataChangedCallback(PropertyName::LocalText, mLocalText);
            if (mStyle && (mTextboxAttributeBits & TABF_KeyClickOn) != 0)
                mStyle->PlayKeyclickSound();
        }
        break;
    }

    case UIMessage::LeftMouseDown:
    {
        MoveCaratToPoint(UIPoint(msg.MouseCoords.x + GetScrollLocation().x, msg.MouseCoords.y + GetScrollLocation().y));
        if (!HasAttribute(BF_Selected))
            SetSelected(true);
        else
            ResetCarat();
        if (!msg.Modifiers.isShiftDown())
        {
            ClearSelection();
            ScrollCaratOnScreen();
            return true;
        }
        ModifySelection(mCaratIndex);
        break;
    }

    case UIMessage::LeftMouseDoubleClick:
        SelectCurrentWord();
        ScrollCaratOnScreen();
        return true;

    case UIMessage::MouseMove:
        if (msg.Modifiers.LeftMouseDown)
        {
            MoveCaratToPoint(UIPoint(msg.MouseCoords.x + GetScrollLocation().x, msg.MouseCoords.y + GetScrollLocation().y));
            ResetCarat();
            ModifySelection(mCaratIndex);
        }
        break;

    case UIMessage::IMEComposition:
    {
        if (!GetIMEEnabled())
            return true;
        UIIMEManager &ime = UIManager::gUIManager().getUIIMEManager();
        mComposition = ime.GetCompString();
        mCompositionAttrs = ime.GetCompStringAttrs();
        // half-width Latin letters of the composition are shown as plain ASCII
        for (size_t i = 0; i < mComposition.size(); ++i)
            if (mComposition[i] > 0xff40 && mComposition[i] < 0xff5b)
                mComposition[i] = static_cast<UIChar>(mComposition[i] + 0x120);
        mTextDirty = true;
        return true;
    }

    case UIMessage::IMEChangeCandidate:
    case UIMessage::IMECloseCandidate:
        return true;

    case UIMessage::IMEEndComposition:
        mComposition.clear();
        mCompositionAttrs = nullptr;
        return true;

    default:
        return false;
    }

    ScrollCaratOnScreen();
    return true;
}

// ------------------------------------------------------------------------------------------------------------------------------------ caret

void UITextbox::ResetCarat()
{
    mTextboxAttributeBits |= TABF_DrawCarat;
    mNextCaratBlinkTime = caretBlinkTicks() + UIClock::gUIClock().GetTime();
}

// one character left (further while the characters passed are not printable)
void UITextbox::MoveCaratLeft()
{
    if (mCaratIndex <= 0)
        return;
    --mCaratIndex;
    while (mCaratIndex > 0 && !std::iswprint(static_cast<wint_t>(mLocalText[static_cast<size_t>(mCaratIndex)])) && mLocalText[static_cast<size_t>(mCaratIndex)] != u'\n')
        --mCaratIndex;
    ScrollCaratOnScreen();
    CalculateCaratRect();
}

void UITextbox::MoveCaratLeftOneWord()
{
    int newPosition = 0;
    if (UIUtils::MovePointLeftOneWord(mLocalText, static_cast<int>(mCaratIndex), newPosition))
    {
        mCaratIndex = newPosition;
        ScrollCaratOnScreen();
        CalculateCaratRect();
    }
}

void UITextbox::MoveCaratRight()
{
    const long length = static_cast<long>(mLocalText.size());
    if (mCaratIndex >= length)
        return;
    ++mCaratIndex;
    while (mCaratIndex != length && !std::iswprint(static_cast<wint_t>(mLocalText[static_cast<size_t>(mCaratIndex)])) && mLocalText[static_cast<size_t>(mCaratIndex)] != u'\n')
        ++mCaratIndex;
    ScrollCaratOnScreen();
    CalculateCaratRect();
}

void UITextbox::MoveCaratRightOneWord()
{
    int newPosition = 0;
    if (UIUtils::MovePointRightOneWord(mLocalText, static_cast<int>(mCaratIndex), newPosition))
    {
        mCaratIndex = newPosition;
        ScrollCaratOnScreen();
        CalculateCaratRect();
    }
}

// up / down by lines (uses the plain line table), keeping the caret x as well as the glyphs allow
void UITextbox::MoveCaratVertically(long direction)
{
    if (!mStyle)
        return;
    UITextStyle *font = GetCurrentFont();
    if (!font)
        return;
    if (mTextDirty)
        CacheTextMeasurements();
    if (mLocalText.empty())
        return;
    const long line = mCaratRect.top / static_cast<long>(font->GetLeading()) + direction;
    if (line < 0 || line >= static_cast<long>(mLinePointers.size()) - 1)
        return;
    const long wantedX = mCaratRect.left;
    const UIChar *p = mLinePointers[static_cast<size_t>(line)];
    long x = 0;
    while (p < mLinePointers[static_cast<size_t>(line) + 1])
    {
        if (*p == u'\n')
            break;
        const UIFontCharacter *glyph = font->GetCharacter(*p);
        if (glyph)
        {
            if (wantedX < x + glyph->GetAdvance() / 2)
                break;
            x += glyph->GetAdvance();
        }
        ++p;
    }
    mCaratIndex = static_cast<long>(p - mLinePointers[0]);
    ScrollCaratOnScreen();
    CalculateCaratRect();
}

long UITextbox::GetCaratLine() const
{
    if (!mStyle)
        return 0;
    UITextStyle *font = GetCurrentFont();
    if (!font)
        return 0;
    return mCaratRect.top / static_cast<long>(font->GetLeading());
}

UIPoint UITextbox::GetCaratPos() const { return UIPoint(GetXCoordFromRowAndOffset(0, mCaratIndex), mCaratRect.bottom); }

void UITextbox::MoveCaratToStartOfLine()
{
    if (mTextDirty)
        CacheTextMeasurements();
    if (mLocalText.empty())
        return;
    const long line = GetCaratLine();
    mCaratIndex = static_cast<long>(mRenderLinePointers[static_cast<size_t>(line)] - mRenderLinePointers[0]);
    ScrollCaratOnScreen();
    CalculateCaratRect();
}

// As in the original (sic): after going to the start of the line, the caret steps right until the end of the TEXT.
void UITextbox::MoveCaratToEndOfLine()
{
    if (mTextDirty)
        CacheTextMeasurements();
    if (mLocalText.empty())
        return;
    MoveCaratToStartOfLine();
    while (mCaratIndex < static_cast<long>(mLocalText.size()))
        MoveCaratRight();
}

void UITextbox::MoveCaratToStartOfDocument()
{
    mCaratIndex = 0;
    ScrollCaratOnScreen();
    CalculateCaratRect();
}

void UITextbox::MoveCaratToEndOfDocument()
{
    mCaratIndex = static_cast<long>(mLocalText.size());
    ScrollCaratOnScreen();
    CalculateCaratRect();
}

void UITextbox::MoveCaratToPoint(const UIPoint &p)
{
    mCaratIndex = GetCaratOffsetFromPoint(p);
    ScrollCaratOnScreen();
    CalculateCaratRect();
}

// the character index under a point of the (scrolled) box
long UITextbox::GetCaratOffsetFromPoint(const UIPoint &point)
{
    if (mLocalText.empty() || mRenderLinePointers.empty() || !mStyle)
        return 0;
    UITextStyle *font = GetCurrentFont();
    if (!font)
        return 0;
    UIRect padding(0, 0, 0, 0);
    mStyle->GetTextPadding(padding);
    const long x = point.x - padding.left;
    const long y = point.y;
    if (mTextDirty)
        CacheTextMeasurements();
    long row = (y - padding.top) / static_cast<long>(font->GetLeading());
    if (row < 0)
    {
        row = 0;
    }
    else
    {
        const long count = static_cast<long>(mRenderLinePointers.size());
        if (count - 1 <= row)
            row = count < 2 ? count - 1 : count - 2;
    }
    long advanceSoFar = padding.left;
    const UIChar *p = mRenderLinePointers[static_cast<size_t>(row)];
    const UIChar *result = p;
    long skipped = 0;
    if (advanceSoFar <= x)
    {
        while (result = p, *p != 0)
        {
            if (*p == u'\\' && p[1] != 0 && p[1] == u'\\')
            {
                ++p;
                ++skipped;
            }
            const UIFontCharacter *glyph = font->GetCharacter(*p);
            if (glyph)
            {
                long diff = advanceSoFar - x;
                if (diff < 0)
                    diff = -diff;
                result = p;
                if (diff < glyph->GetSize().x / 2)
                    break;
                advanceSoFar += glyph->GetAdvance();
            }
            result = p + 1;
            if (result == mRenderLinePointers[static_cast<size_t>(row) + 1])
            {
                if (row != static_cast<long>(mRenderLinePointers.size()) - 2)
                    result = p;
                break;
            }
            p = result;
            if (x < advanceSoFar)
                break;
        }
    }
    return static_cast<long>(result - mRenderLinePointers[0]) - skipped;
}

// the row (line of the render table) that contains a character offset of the render data
long UITextbox::GetRowFromOffset(long offset) const
{
    if (mTextDirty)
        const_cast<UITextbox *>(this)->CacheTextMeasurements();
    long row = 0;
    for (size_t i = 1; i < mRenderLinePointers.size(); ++i, ++row)
        if (offset <= static_cast<long>(mRenderLinePointers[i] - mRenderLinePointers[0]))
            return row;
    return row;
}

// the x position of a character offset in a row
long UITextbox::GetXCoordFromRowAndOffset(long row, long offset) const
{
    if (!mStyle)
        return 0;
    UITextStyle *font = GetCurrentFont();
    if (!font)
        return 0;
    if (mTextDirty)
        const_cast<UITextbox *>(this)->CacheTextMeasurements();
    const UIChar *p = mRenderLinePointers[static_cast<size_t>(row)];
    long remaining = offset - static_cast<long>(p - mRenderLinePointers[0]);
    long x = 0;
    for (; remaining > 0; --remaining, ++p)
    {
        const UIFontCharacter *glyph = font->GetCharacter(*p);
        if (glyph)
            x += glyph->GetAdvance();
    }
    return x;
}

// scrolls so that the caret row is visible
void UITextbox::ScrollCaratOnScreen()
{
    if (!mStyle)
        return;
    UITextStyle *font = GetCurrentFont();
    if (!font)
        return;
    if (mTextDirty)
        CacheTextMeasurements();
    if (!mLocalText.empty())
    {
        const long leading = static_cast<long>(font->GetLeading());
        const long y = leading * GetRowFromOffset(mCaratIndex);
        UISize pageSize(0, 0);
        UISize lineSize(0, 0);
        GetScrollSizes(pageSize, lineSize);
        UIPoint target(GetScrollLocation().x, y);
        const long current = GetScrollLocation().y;
        if (current <= y)
        {
            target.y = current;
            if (current + pageSize.y < y + leading)
                target.y = (y - pageSize.y) + leading;
        }
        SetScrollLocation(target);
    }
    ResetCarat();
}

// the caret rectangle (and the scroll that keeps it visible horizontally)
void UITextbox::CalculateCaratRect()
{
    if (!mStyle)
        return;
    UITextStyle *font = GetCurrentFont();
    if (!font)
        return;

    if (static_cast<long>(mLocalText.size()) < mCaratIndex)
        mCaratIndex = static_cast<long>(mLocalText.size());
    if (mTextDirty)
        CacheTextMeasurements();

    long offset = mCaratIndex + static_cast<long>(UIManager::gUIManager().getUIIMEManager().GetCompCaratIndex());
    UIString beforeCaret;
    long row = 0;
    if (!mRenderData.empty())
    {
        row = GetRowFromOffset(offset);
        if (!IsPassword())
        {
            if (offset != 0 && mRenderData[static_cast<size_t>(offset) - 1] == u'\n')
                ++row;
            const UIChar *lineStart = mRenderLinePointers[static_cast<size_t>(row)];
            const long startIndex = static_cast<long>(lineStart - mRenderLinePointers[0]);
            const long count = offset - startIndex;
            if (0 < count)
            {
                const UIChar *lineEnd = static_cast<size_t>(row) + 1 < mRenderLinePointers.size() ? mRenderLinePointers[static_cast<size_t>(row) + 1]
                                                                                                   : mRenderData.c_str() + mRenderData.size();
                const UIChar *p = lineStart;
                bool literal = false;
                long i = 0;
                if (offset != startIndex)
                {
                    do
                    {
                        if (!literal && *p == u'\\')
                        {
                            int tabX = 0;
                            int anchorX = 0;
                            const UIChar *after = UITextStyle::ParseEscape(p, lineEnd, literal, &tabX, &anchorX);
                            if (after == lineEnd)
                                break;
                            if (after == p)
                            {
                                literal = false;
                            }
                            else
                            {
                                --i;
                                p = after - 1;
                            }
                        }
                        else
                        {
                            literal = false;
                        }
                        ++p;
                        ++i;
                    } while (i != count);
                }
                beforeCaret.assign(lineStart, static_cast<size_t>(p - lineStart));
            }
        }
        else
        {
            beforeCaret.assign(static_cast<size_t>(offset), u'*');
        }
    }

    int width = 0;
    int leading = 0;
    font->GetTextExtent(beforeCaret, width, leading, true, true);
    mCaratRect.left = width;
    mCaratRect.top = static_cast<long>(font->GetLeading()) * row;
    mCaratRect.right = mStyle->GetCaratWidth() + mCaratRect.left;
    mCaratRect.bottom = static_cast<long>(font->GetLeading()) + mCaratRect.top;

    UISize extent(0, 0);
    GetScrollExtent(extent);
    UIPoint scroll = GetScrollLocation();
    UIRect padding(0, 0, 0, 0);
    mStyle->GetTextPadding(padding);
    long x = mCaratRect.left;
    if (scroll.x <= mCaratRect.left)
    {
        x = scroll.x;
        if (((GetSize().x - mCaratRect.right) - (padding.right + padding.left)) + scroll.x + mCaratRect.left < mCaratRect.right)
            x = (mCaratRect.right - GetSize().x) + padding.right + padding.left;
    }
    if (extent.x < GetSize().x + x)
        x = extent.x - GetSize().x;
    SetScrollLocation(UIPoint(x, scroll.y));
}

// lays the text out (the render copy has every backslash doubled and the IME composition spliced in at the caret)
void UITextbox::AppendComposition(unsigned char &lastAttribute)
{
    long index = 0;
    for (size_t i = 0; i < mComposition.size(); ++i, ++index)
    {
        const unsigned char attribute = mCompositionAttrs ? mCompositionAttrs[index] : 0;
        if (index == 0 || attribute != lastAttribute)
        {
            lastAttribute = attribute;
            mRenderData += kCompositionEscape[attribute < 6 ? attribute : 0];
        }
        mRenderData.push_back(mComposition[i]);
    }
    if (!mComposition.empty())
        mRenderData += kEscapeEnd;
}

void UITextbox::CacheTextMeasurements()
{
    if (!mStyle)
        return;
    UITextStyle *font = GetCurrentFont();
    if (!font)
        return;

    int wrap;
    UIRect padding(0, 0, 0, 0);
    mStyle->GetTextPadding(padding);
    if (mWrapWidth == AutomaticWrapping)
    {
        wrap = (GetSize().x - padding.right) - padding.left;
    }
    else
    {
        wrap = 0x7fffffff;
        if (mWrapWidth != NoWrapping)
            wrap = static_cast<int>(mWrapWidth);
    }

    mLinePointers.clear();
    mLineWidths.clear();
    mRenderData.clear();
    mRenderLinePointers.clear();
    mRenderLineWidths.clear();

    unsigned char lastAttribute = 0;
    long index = 0;
    for (size_t i = 0; i < mLocalText.size(); ++i, ++index)
    {
        if (index == mCaratIndex)
            AppendComposition(lastAttribute);
        if (mLocalText[i] == u'\\')
            mRenderData += u"\\\\";
        else
            mRenderData.push_back(mLocalText[i]);
    }
    if (index == mCaratIndex)
        AppendComposition(lastAttribute);

    int width = 0;
    int height = 0;
    font->LayoutText(mRenderData, static_cast<int>(mMaxLines), wrap, width, height, &mLinePointers, &mLineWidths, true, false, false);
    font->LayoutText(mRenderData, static_cast<int>(mMaxLines), wrap, width, height, &mRenderLinePointers, &mRenderLineWidths, true, true, false);

    width += static_cast<int>(mStyle->GetCaratWidth()) + padding.right + padding.left;
    height += padding.bottom + padding.top;
    SetScrollExtent(UISize(width, height));
    mTextDirty = false;
    ScrollCaratOnScreen();
    CalculateCaratRect();
}

void UITextbox::RenderCarat(UICanvas &canvas) const
{
    UIColor color;
    mStyle->GetCaratColor(color);
    canvas.ClearTo(color, mCaratRect);
}

// ------------------------------------------------------------------------------------------------------------------------------------ rendering

void UITextbox::Render(UICanvas &canvas) const
{
    RenderDefault(canvas);
    if (!mStyle)
        return;
    UITextbox *self = const_cast<UITextbox *>(this);

    const UITime now = UIClock::gUIClock().GetTime();
    if (HasAttribute(BF_Selected) && GetEditable() && mNextCaratBlinkTime < now)
    {
        const UITime blink = caretBlinkTicks();
        self->mTextboxAttributeBits ^= TABF_DrawCarat;
        self->mNextCaratBlinkTime = (blink - now % blink) + now;
    }

    UITextStyle *font = mStyle->GetTextStyle(GetVisualState());
    UIBaseObject *grid = mStyle->GetGridStyle(GetVisualState());
    UIRect padding(0, 0, 0, 0);
    mStyle->GetTextPadding(padding);

    canvas.PushState();
    canvas.Translate(GetScrollLocation().x, GetScrollLocation().y);
    if (grid)
    {
        // one cell one pixel smaller than the box, not selected, then the canvas is flushed
        if (grid->IsA(TUIGridStyle))
        {
            const bool notSelected = false;
            static_cast<UIGridStyle *>(grid)->Render(now, canvas, UISize(GetSize().x - 1, GetSize().y - 1), UIPoint::one, &notSelected);
        }
        canvas.Flush();
    }
    if (mTextDirty)
        self->CacheTextMeasurements();

    canvas.Clip(padding.left, padding.top, GetSize().x - padding.right, GetSize().y - padding.bottom);
    canvas.Translate(padding.left - GetScrollLocation().x, padding.top - GetScrollLocation().y);

    if (IsEnabled() && HasAttribute(BF_Selected))
    {
        if (mSelectionStart != mSelectionEnd && 0 <= mSelectionStart && 0 <= mSelectionEnd)
        {
            canvas.ModifyOpacity(mStyle->GetSelectionOpacity());
            long firstRow = GetRowFromOffset(mSelectionStart);
            const long lastRow = GetRowFromOffset(mSelectionEnd);
            const UIColor fill = mStyle->GetSelectionColor();
            const long leading = font ? static_cast<long>(font->GetLeading()) : 0;
            if (firstRow < lastRow && mSelectionStart >= 1 && mLocalText[static_cast<size_t>(mSelectionStart) - 1] == u'\n')
                ++firstRow;
            UIRect rect(0, 0, 0, 0);
            if (firstRow == lastRow)
            {
                rect.top = leading * firstRow;
                rect.bottom = leading + rect.top;
                rect.left = GetXCoordFromRowAndOffset(firstRow, mSelectionStart);
                rect.right = GetXCoordFromRowAndOffset(firstRow, mSelectionEnd);
                canvas.ClearTo(fill, rect);
            }
            else
            {
                rect.top = leading * firstRow;
                rect.bottom = leading + rect.top;
                rect.left = GetXCoordFromRowAndOffset(firstRow, mSelectionStart);
                rect.right = GetSize().x;
                canvas.ClearTo(fill, rect);
                if (1 < lastRow - firstRow)
                {
                    rect.right = GetSize().x;
                    rect.left = 0;
                    rect.top = leading * (firstRow + 1);
                    rect.bottom = leading * lastRow;
                    canvas.ClearTo(fill, rect);
                }
                rect.top = leading * lastRow;
                rect.bottom = leading + rect.top;
                rect.left = 0;
                rect.right = GetXCoordFromRowAndOffset(lastRow, mSelectionEnd);
                canvas.ClearTo(fill, rect);
            }
            canvas.Flush();
            canvas.RestoreOpacity();
        }
    }

    if (font)
    {
        const UIColor savedColor = canvas.GetColor();
        if ((mTextboxAttributeBits & TABF_TextColorOverride) == 0)
            canvas.ModifyColor(mStyle->GetTextColor());
        else
            canvas.ModifyColor(mTextColor);
        if ((mTextboxAttributeBits & TABF_Password) == 0)
        {
            font->RenderText(0, mRenderLinePointers, mRenderLineWidths, canvas, UIPoint(0, 0), UISize(0, 0), -1, false, -1, nullptr);
        }
        else
        {
            const UIString stars(mLocalText.size(), u'*');
            font->RenderText(0, stars, canvas, UIPoint(0, 0), nullptr, -1, false, false);
        }
        UIColor restored = canvas.GetColor();
        restored.r = savedColor.r;
        restored.g = savedColor.g;
        restored.b = savedColor.b;
        canvas.SetColor(restored);
        canvas.Flush();
    }

    if (IsEnabled() && HasAttribute(BF_Selected) && GetEditable() && (mTextboxAttributeBits & TABF_DrawCarat) != 0)
        RenderCarat(canvas);
    canvas.PopState();
}

// ------------------------------------------------------------------------------------------------------------------------------------ properties

void UITextbox::GetLinkPropertyNames(UIPropertyNameVector &in) const
{
    in.push_back(PropertyName::Style);
    in.push_back(PropertyName::Text);
    UIWidget::GetLinkPropertyNames(in);
}

void UITextbox::GetPropertyNames(UIPropertyNameVector &in, bool forCopy) const
{
    in.push_back(PropertyName::MaxLength);
    in.push_back(PropertyName::MaxLines);
    in.push_back(PropertyName::OnChange);
    in.push_back(PropertyName::OnOverflow);
    in.push_back(PropertyName::Password);
    in.push_back(PropertyName::Style);
    in.push_back(PropertyName::Text);
    in.push_back(PropertyName::WrapWidth);
    in.push_back(PropertyName::Editable);
    in.push_back(PropertyName::EditableUnicode);
    in.push_back(PropertyName::TextColor);
    in.push_back(PropertyName::NumericInteger);
    in.push_back(PropertyName::NumericFloat);
    in.push_back(PropertyName::NumericNegative);
    in.push_back(PropertyName::IME);
    UIWidget::GetPropertyNames(in, forCopy);
}

bool UITextbox::SetProperty(const UILowerString &name, const UIString &value)
{
    bool flag = false;
    if (name == PropertyName::MaxLength)
    {
        if (!value.empty() && !equalsIgnoringCase(value, u"Unlimited"))
            return UIUtils::ParseLong(value, mMaxLength);
        mMaxLength = -1;
        return true;
    }
    if (name == PropertyName::MaxLines)
    {
        if (!value.empty() && !equalsIgnoringCase(value, u"Unlimited"))
            return UIUtils::ParseLong(value, mMaxLines);
        mMaxLines = -1;
        return true;
    }
    if (name == PropertyName::Password)
    {
        if (!UIUtils::ParseBoolean(value, flag))
            return false;
        setBit(mTextboxAttributeBits, TABF_Password, flag);
        return true;
    }
    if (name == PropertyName::Editable)
    {
        if (!UIUtils::ParseBoolean(value, flag))
            return false;
        SetEditable(flag);
        return true;
    }
    if (name == PropertyName::EditableUnicode)
    {
        if (!UIUtils::ParseBoolean(value, flag))
            return false;
        SetEditableUnicode(flag);
        return true;
    }
    if (name == PropertyName::NumericInteger)
    {
        if (!UIUtils::ParseBoolean(value, flag))
            return false;
        SetNumericInteger(flag);
        return true;
    }
    if (name == PropertyName::NumericFloat)
    {
        if (!UIUtils::ParseBoolean(value, flag))
            return false;
        SetNumericFloat(flag);
        return true;
    }
    if (name == PropertyName::NumericNegative)
    {
        if (!UIUtils::ParseBoolean(value, flag))
            return false;
        SetNumericNegative(flag);
        return true;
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
    if (name == PropertyName::Style)
    {
        UIBaseObject *style = GetObjectFromPath(value, TUITextboxStyle);
        if (style || value.empty())
        {
            SetStyle(static_cast<UITextboxStyle *>(style));
            return true;
        }
        return UIWidget::SetProperty(name, value);
    }
    if (name == PropertyName::WrapWidth)
    {
        if (equalsIgnoringCase(value, u"Automatic"))
        {
            mWrapWidth = AutomaticWrapping;
            return true;
        }
        if (equalsIgnoringCase(value, u"None"))
        {
            mWrapWidth = NoWrapping;
            return true;
        }
        return UIUtils::ParseLong(value, mWrapWidth);
    }
    if (name == PropertyName::TextColor)
        return UIUtils::ParseColor(value, mTextColor);
    if (name == PropertyName::IME)
    {
        if (!UIUtils::ParseBoolean(value, flag))
            return false;
        SetIMEEnabled(flag);
        if (flag)
        {
            SetEditable(true);
            SetEditableUnicode(true);
        }
        return true;
    }
    return UIWidget::SetProperty(name, value);
}

bool UITextbox::GetProperty(const UILowerString &name, UIString &value) const
{
    if (name == MethodName::IsEmpty)
    {
        value = mLocalText.empty() ? UIUnicode::narrowToWide("true") : UIUnicode::narrowToWide("false");
        return true;
    }
    if (name == PropertyName::MaxLength)
    {
        if (mMaxLength < 0)
        {
            value = UIUnicode::narrowToWide("Unlimited");
            return true;
        }
        UIUtils::FormatLong(value, mMaxLength);
        return true;
    }
    if (name == PropertyName::MaxLines)
    {
        if (mMaxLines < 0)
        {
            value = UIUnicode::narrowToWide("Unlimited");
            return true;
        }
        UIUtils::FormatLong(value, mMaxLines);
        return true;
    }
    if (name == PropertyName::Password)
        return UIUtils::FormatBoolean(value, (mTextboxAttributeBits & TABF_Password) != 0);
    if (name == PropertyName::Editable)
        return UIUtils::FormatBoolean(value, GetEditable());
    if (name == PropertyName::EditableUnicode)
        return UIUtils::FormatBoolean(value, IsEditableUnicode());
    if (name == PropertyName::NumericInteger)
        return UIUtils::FormatBoolean(value, IsNumericInteger());
    if (name == PropertyName::NumericFloat)
        return UIUtils::FormatBoolean(value, IsNumericFloat());
    if (name == PropertyName::NumericNegative)
        return UIUtils::FormatBoolean(value, IsNumericNegative());
    if (name == PropertyName::Text)
    {
        GetText(value);
        return true;
    }
    if (name == PropertyName::LocalText)
    {
        GetLocalText(value);
        return true;
    }
    if (name == PropertyName::Style)
    {
        if (mStyle)
        {
            GetPathTo(value, mStyle);
            return true;
        }
        return UIWidget::GetProperty(name, value);
    }
    if (name == PropertyName::WrapWidth)
    {
        if (mWrapWidth == AutomaticWrapping)
        {
            value = UIUnicode::narrowToWide("Automatic");
            return true;
        }
        if (mWrapWidth != NoWrapping)
            return UIUtils::FormatLong(value, mWrapWidth);
        value = UIUnicode::narrowToWide("None");
        return true;
    }
    if (name == PropertyName::TextColor)
        return UIUtils::FormatColor(value, mTextColor);
    if (name == PropertyName::IME)
        return UIUtils::FormatBoolean(value, GetIMEEnabled());
    return UIWidget::GetProperty(name, value);
}
