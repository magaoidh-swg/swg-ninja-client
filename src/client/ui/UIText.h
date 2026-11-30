// UIText.h -- the static text widget: a localized string drawn with a UITextStyle, optionally with a caret and selection (the editable variant).
//
// UNIMPLEMENTED (logged when reached): IsA-checked mouse cursors (the unroll sound is UIManager::PlaySound).
#ifndef SWG_CLIENT_UI_UITEXT_H
#define SWG_CLIENT_UI_UITEXT_H

#include "UIWidget.h"

#include <vector>

class UITextStyle;

class UIText : public UIWidget
{
public:
    static const char *const TypeName;   // "Text"

    struct PropertyName
    {
        static const UILowerString ColorCarat, ColorSelection, CursorMark, CursorPoint, Editable, EditableUnicode, LocalText, Margin, MaxLines,
            OpacityCarat, OpacitySelection, PreLocalized, Font, Text, TextAlignment, TextAlignmentVertical, TextColor, TextCapital, TextUnroll,
            TextUnrollOnce, TextUnrollSpeed, TextUnrollSound, TruncateElipsis, TextSelectable, IME;
    };

    // bits of mFlags (+168)
    enum Flag
    {
        F_LayoutDirty = 0x001,
        F_CaretOn = 0x002,
        F_Editable = 0x004,
        F_PreLocalized = 0x008,
        F_TruncateEllipsis = 0x010,
        F_TextSelectable = 0x040,
        F_TextCapital = 0x080,
        F_TextUnroll = 0x100,
        F_TextUnrollOnce = 0x200,
        F_IME = 0x400,
        F_EditableUnicode = 0x800
    };

    UIText();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual void ResetLocalizedStrings();
    virtual void CopyPropertiesFrom(const UIBaseObject &);
    virtual void SetSize(const UISize &);
    virtual void GetScrollExtent(UISize &extent) const;
    virtual void GetScrollSizes(UISize &pageSize, UISize &lineSize) const;
    virtual bool CanSelect() const;
    virtual void SetSelected(const bool);
    virtual bool ProcessMessage(const UIMessage &);                           // [49] -- UNIMPLEMENTED
    virtual UIStyle *GetStyle() const;                                        // [51] (returns the text style)
    virtual void Render(UICanvas &) const;

    UITextStyle *GetTextStyle() const { return mTextStyle; }
    void SetTextStyle(UITextStyle *);
    const UIString &GetText() const { return mTextSource; }
    const UIString &GetLocalText() const { return mLocalText; }
    void SetText(const UIString &);                                           // the loader hands the body of the tag here
    void SetLocalText(const UIString &);
    long GetMaxLines() const { return mMaxLines; }
    int GetAlignment() const { return mAlignment; }
    const UIColor &GetTextColor() const { return mTextColor; }
    // plain setters used by the list / table renderers (additive): SetTextColor (copies all four bytes), SetPreLocalized
    // (also drops the source text), SetMaxLines, SetTruncateElipsis
    void SetTextColor(const UIColor &color) { mTextColor = color; }
    void SetPreLocalized(bool preLocalized);
    void SetEditable(bool editable) { SetFlag(F_Editable, editable); }
    // additive, the mail composer: SetMaxLength (a negative maximum becomes 0), IsAtMaxLength (the local text = its length in
    // characters, has reached the maximum), MoveCaretToStart = SetCursorPoint(0) + CollapseSelectionToPoint (the composer's performActivate)
    void SetMaxLength(int maxLength) { mMaxLength = maxLength < 0 ? 0 : maxLength; }
    bool IsAtMaxLength() const { return static_cast<long>(mLocalText.size()) >= mMaxLength; }
    void MoveCaretToStart() { SetCursorPoint(0); CollapseSelectionToPoint(); }
    void SetMaxLines(long maxLines) { mMaxLines = maxLines; }
    void SetTruncateElipsis(bool truncate);
    // table / list renderers: SetMargin (marks the layout dirty), SetAlignment (0 left / 1 center / 2 right), SetAlignmentVertical
    // (0 top / 1 center / 2 bottom); both plain stores
    void SetMargin(const UIRect &margin) { mMargin = margin; SetFlag(F_LayoutDirty, true); }
    void SetAlignment(int alignment) { mAlignment = alignment; }
    void SetAlignmentVertical(int alignment) { mVerticalAlignment = alignment; }
    const UIRect &GetMargin() const { return mMargin; }
    unsigned int GetFlags() const { return mFlags; }
    // the laid-out size of the text; lays the text out first when it is dirty
    const UISize &GetTextSize() const;
    UIPoint GetTextOrigin() const;
    // lays the text out at the widest it may be (the maximum width less the margins) and sizes the widget to what that needs
    void SizeToContent();

    // additive, CuiConsoleHelper: the output side of the console.  AppendLocalText (appends to the local text and lays out only the last line again
    // ported incrementally with the original's quirks: see UIText.cpp), GetLineCount (the line start list has two
    // extra entries), RemoveLeadingLines (the local text becomes the text from the start of line `count`; the scroll location is pulled back inside the new
    // extent), ClearSelection (= CollapseSelectionToPoint), MarkLayoutDirty = the flag setter(1, true), FindCaratPos and
    // GetCharacterFromLocation (public faces of GetCursorPositionOfIndex / GetCharacterIndexAtPoint).
    void AppendLocalText(const UIString &text);
    int GetLineCount() const;
    void RemoveLeadingLines(int count);
    bool ClearSelection() { return CollapseSelectionToPoint(); }
    void MarkLayoutDirty() { SetFlag(F_LayoutDirty, true); }
    UIPoint FindCaratPos(int index) const { return GetCursorPositionOfIndex(index); }
    int GetCharacterFromLocation(const UIPoint &point) const { return GetCharacterIndexAtPoint(point); }

    // replaces the typographic characters of the Windows code page and the CP-1252 ellipsis (and removes carriage returns)
    static void ConvertSpecialCharacters(UIString &text);

    // vertical alignment names "Top" / "Center" / "Bottom"; the button styles share them
    static UIString ToUpper(const UIString &text);   // the TextCapital conversion; buttons and textboxes share it
    static bool ParseVerticalAlignment(const UIString &value, int &out);
    static void FormatVerticalAlignment(UIString &out, int alignment);

protected:
    virtual ~UIText();

private:
    UIText(const UIText &);
    UIText &operator=(const UIText &);

    struct Lines
    {
        std::vector<const char16_t *> starts;   // +0
        std::vector<int> widths;                // +0xc
    };

    bool SetFlag(unsigned int mask, bool value) const;                        // true when the bit changed
    void Relayout() const;
    void BuildWorkingText() const;
    void ResetUnroll();
    void SetTextCapital(bool);
    void SetTextUnroll(bool);
    void SetCursorMark(long mark) { mCursorMark = mark; }
    void SetCursorPoint(long point);
    void GetCursorPosition(UIPoint &out) const;                               // the position of the caret, composition included
    UIPoint GetCursorPositionOfIndex(int index) const;
    int GetCharacterIndexAtPoint(const UIPoint &point) const;
    void EnsureCaretVisible();
    void InsertText(const UIString &text);                                    // replaces the selection
    bool DeleteSelection();
    void CopySelectionToClipboard();
    void PasteFromClipboard();
    bool MoveCaretLeftOneWord();
    bool MoveCaretRightOneWord();
    int MoveCaretVertically(const UIPoint &offset);                           // the index the caret would move to
    bool CollapseSelectionToPoint();
    void Ding() const {}                                                      // an empty function in the retail client
    void AppendComposition(unsigned char &lastAttribute) const;               // the composition part of BuildWorkingText

public:
    long GetCursorMarkIndex() const { return mCursorMark; }
    long GetCursorPointIndex() const { return mCursorPoint; }
    bool IsMouseDown() const { return mMouseDown; }
    const UIString &GetComposition() const { return mComposition; }
    const UIString &GetWorkingText() const { return mWorkingText; }

private:
    UITextStyle *mTextStyle;
    UIString mTextSource;
    UIString mLocalText;
    mutable UIString mWorkingText;
    mutable Lines *mLines;
    int mAlignment;
    UIRect mMargin;
    mutable UISize mTextSize;
    UIColor mTextColor;
    UIColor mColorCarat;
    UIColor mColorSelection;
    long mMaxLines;
    int mVerticalAlignment;
    long mCursorMark;
    long mCursorPoint;
    mutable unsigned int mFlags;
    mutable unsigned int mNextBlinkTime;
    float mUnrollSpeed;
    mutable long mUnrollCount;
    mutable unsigned int mLastTime;
    unsigned int mUnrollStartTime;
    UINarrowString mUnrollSound;
    long mMaxLength;
    bool mMouseDown;                                 // +170
    bool mResendCharacter;                           // +19c
    UIString mComposition;                           // +1a0
    const unsigned char *mCompositionAttrs;          // +1ac
};

#endif
