// UITextbox.h -- the editable text box: single or multi line text with a caret, selection, clipboard, numeric / password modes and IME composition.
//
// Not reconstructed: the IME itself (a UIIMEManager implementation); the text box talks to the null manager unless one is installed.
#ifndef SWG_CLIENT_UI_UITEXTBOX_H
#define SWG_CLIENT_UI_UITEXTBOX_H

#include "UIWidget.h"

#include <vector>

class UICursor;
class UITextStyle;
class UITextboxStyle;

class UITextbox : public UIWidget
{
public:
    static const char *const TypeName;   // "Textbox"

    enum { NoWrapping = -1, AutomaticWrapping = -2 };

    struct PropertyName
    {
        static const UILowerString MaxLength, MaxLines, OnChange, OnOverflow, Password, Style, Text, LocalText, WrapWidth, Editable, EditableUnicode, TextColor,
            NumericInteger, NumericFloat, NumericNegative, IME;
    };

    struct MethodName
    {
        static const UILowerString IsEmpty;
    };

    // bits of mTextboxAttributeBits
    enum TextboxAttributeBitFlags
    {
        TABF_DrawCarat = 0x0001,
        TABF_Password = 0x0002,
        TABF_Editable = 0x0004,
        TABF_TextColorOverride = 0x0008,
        TABF_NumericInteger = 0x0010,
        TABF_NumericFloat = 0x0020,
        TABF_EditableUnicode = 0x0040,
        TABF_NumericNegative = 0x0080,
        TABF_KeyClickOn = 0x0100,
        TABF_IME = 0x0200
    };

    UITextbox();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual void ResetLocalizedStrings();
    virtual void SetSize(const UISize &);
    virtual void GetScrollExtent(UISize &extent) const;
    virtual void GetScrollSizes(UISize &pageSize, UISize &lineSize) const;
    virtual bool CanSelect() const;
    virtual void SetSelected(const bool);
    virtual bool ProcessMessage(const UIMessage &);
    virtual UIStyle *GetStyle() const;
    virtual void Render(UICanvas &) const;
    virtual void SelectAll();                                                  // the selection covers the whole text

    // the mouse cursor: the widget's own, else the style's
    UICursor *GetMouseCursor() const;

    void SetStyle(UITextboxStyle *);
    UITextboxStyle *GetTextboxStyle() const { return mStyle; }

    void SetText(const UIString &);
    void GetText(UIString &out) const { out = mText; }
    const UIString &GetText() const { return mText; }
    void SetLocalText(const UIString &);                                       // cut at the maximum number of characters
    void GetLocalText(UIString &out) const { out = mLocalText; }
    const UIString &GetLocalText() const { return mLocalText; }

    void SetWrapWidth(long w) { mWrapWidth = w; }
    long GetWrapWidth() const { return mWrapWidth; }

    // caret
    void ResetCarat();                                                         // visible now, blink restarts
    long GetCaratIndex() const { return mCaratIndex; }
    UIPoint GetCaratPos() const;
    void MoveCaratLeft();
    void MoveCaratLeftOneWord();
    void MoveCaratRight();
    void MoveCaratRightOneWord();
    void MoveCaratUp() { MoveCaratVertically(-1); }
    void MoveCaratDown() { MoveCaratVertically(1); }
    void MoveCaratToStartOfLine();
    void MoveCaratToEndOfLine();                                               // the original moves to the end of the text
    void MoveCaratToStartOfDocument();
    void MoveCaratToEndOfDocument();
    void MoveCaratToPoint(const UIPoint &p);

    // selection
    bool ClearSelection();                                                     // true when there was a selection
    long GetSelectionStart() const { return mSelectionStart; }
    long GetSelectionEnd() const { return mSelectionEnd; }
    long GetSelectionFixedEnd() const { return mSelectionFixedEnd; }
    UITime GetNextCaratBlinkTime() const { return mNextCaratBlinkTime; }
    const std::vector<int> &GetLineWidths() const { return mLineWidths; }
    const std::vector<int> &GetRenderLineWidths() const { return mRenderLineWidths; }
    void ModifySelection(long newFloatingEnd);
    void SelectCurrentWord();
    void DeleteSelection(bool dingOnFailure);
    void CopySelectionToClipboard();
    void PasteFromClipboard();

    // modes
    void SetEditable(bool b);
    bool GetEditable() const { return (mTextboxAttributeBits & TABF_Editable) != 0; }
    void SetIMEEnabled(bool b);
    bool GetIMEEnabled() const { return (mTextboxAttributeBits & TABF_IME) != 0; }
    void SetTextColor(const UIColor &c) { mTextColor = c; }
    const UIColor &GetTextColor() const { return mTextColor; }
    void SetNumericInteger(bool b);
    void SetNumericFloat(bool b);
    void SetNumericNegative(bool b);
    void SetEditableUnicode(bool b);
    bool IsNumericInteger() const { return (mTextboxAttributeBits & TABF_NumericInteger) != 0; }
    bool IsNumericFloat() const { return (mTextboxAttributeBits & TABF_NumericFloat) != 0; }
    bool IsNumericNegative() const { return (mTextboxAttributeBits & TABF_NumericNegative) != 0; }
    bool IsEditableUnicode() const { return (mTextboxAttributeBits & TABF_EditableUnicode) != 0; }
    bool IsPassword() const { return (mTextboxAttributeBits & TABF_Password) != 0; }
    void SetKeyClickOn(bool b);
    void SetTextColorOverride(bool b);
    int GetNumericIntegerValue() const;                                        // atoi of the text
    float GetNumericFloatValue() const;                                        // atof of the text
    void Ding() const;                                                         // the generic negative sound
    bool performDeleteKey(bool doHandleTextChanged, bool isShiftDown);
    bool performBackspaceKey(bool doHandleTextChanged, bool isShiftDown);
    void handleTextChanged(long oldCaratIndex, bool textChanged, bool isShiftDown);
    void SetMaximumCharacters(int maximum);
    int GetMaximumCharacters() const { return mMaximumCharacters; }
    bool IsAtMaximumCharacters() const { return mMaximumCharacters <= GetCharacterCount(); }
    int GetCharacterCount() const { return static_cast<int>(mLocalText.size()); }
    void ConsumeNextCharacter() { mConsumeNextCharacter = true; }
    long GetMaxLines() const { return mMaxLines; }
    long GetMaxLength() const { return mMaxLength; }
    unsigned short GetTextboxAttributeBits() const { return mTextboxAttributeBits; }
    const UIRect &GetCaratRect() const { return mCaratRect; }

    // layout tables (valid after CacheTextMeasurements)
    const std::vector<const UIChar *> &GetLinePointers() const { return mLinePointers; }
    const std::vector<const UIChar *> &GetRenderLinePointers() const { return mRenderLinePointers; }
    const UIString &GetRenderData() const { return mRenderData; }
    bool IsTextDirty() const { return mTextDirty; }

    long GetRowFromOffset(long offset) const;
    long GetXCoordFromRowAndOffset(long row, long offset) const;
    long GetCaratLine() const;
    void CacheTextMeasurements();
    void CalculateCaratRect();
    void ScrollCaratOnScreen();

protected:
    virtual ~UITextbox();

private:
    UITextbox(const UITextbox &);
    UITextbox &operator=(const UITextbox &);

    void MoveCaratVertically(long direction);
    long GetCaratOffsetFromPoint(const UIPoint &point);
    void RenderCarat(UICanvas &canvas) const;
    UITextStyle *GetCurrentFont() const;
    void AppendComposition(unsigned char &lastAttribute);

    UITextboxStyle *mStyle;
    UIString mText;
    UIString mLocalText;
    UIString mRenderData;
    long mCaratIndex;
    UIRect mCaratRect;
    UIPoint mCaratPos;
    long mSelectionStart;
    long mSelectionEnd;
    long mSelectionFixedEnd;
    long mWrapWidth;
    UITime mNextCaratBlinkTime;
    unsigned short mTextboxAttributeBits;
    long mMaxLines;
    long mMaxLength;
    bool mTextDirty;
    std::vector<const UIChar *> mLinePointers;
    std::vector<int> mLineWidths;
    std::vector<const UIChar *> mRenderLinePointers;
    std::vector<int> mRenderLineWidths;
    UIColor mTextColor;
    int mMaximumCharacters;
    bool mConsumeNextCharacter;
    UIString mComposition;
    unsigned char *mCompositionAttrs;
};

#endif
