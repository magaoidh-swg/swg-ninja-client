// UIButton.h -- the push button (also toggle / popup / default / cancel buttons): background, optional icon, one text.
//
// The "UIButton::Boundary" margin hot-spot polygon of ApplyStyle is a UIBoundaryPolygon on the widget.
#ifndef SWG_CLIENT_UI_UIBUTTON_H
#define SWG_CLIENT_UI_UIBUTTON_H

#include "UIWidget.h"

class UIButtonStyle;
class UIImage;
class UIImageStyle;

class UIButton : public UIWidget
{
public:
    static const char *const TypeName;   // "Button"

    enum ButtonAttributeBitFlags
    {
        BABF_PressedByMouse = 0x0002,
        BABF_IsDefault = 0x0004,
        BABF_IsCancel = 0x0008,
        BABF_Popup = 0x0010,
        BABF_Toggle = 0x0020,
        BABF_IconShrink = 0x0080,
        BABF_IconStretch = 0x0100,
        BABF_PressedStateSticky = 0x0200,
        BABF_AllMouseButtons = 0x0400,
        BABF_ToggleDown = 0x0800,
        BABF_PopupEatPress = 0x1000,
        BABF_TextCapital = 0x2000,
        BABF_AutoPressByDrag = 0x4000
    };

    enum IconAlignment { IA_none = 0, IA_left, IA_center, IA_right, IA_numAlignments };

    struct PropertyName
    {
        static const UILowerString Icon, IconAlignment, IconColor, IconMargin, IconMaxSize, IconMinSize, IconShrink, IconStretch, IsCancelButton,
            IsDefaultButton, LocalText, MaxTextLines, MouseOverSound, OnPress, PressSound, ReleaseSound, Style, Text, TextCapital, Toggle, ToggleDown;
    };

    struct MethodName
    {
        static const UILowerString Press;
    };

    UIButton();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual void ResetLocalizedStrings();
    virtual bool CanSelect() const;
    virtual bool ProcessMessage(const UIMessage &);
    virtual UIStyle *GetStyle() const;
    virtual void Render(UICanvas &) const;

    // the three render phases (a page draws all backgrounds, then all icons, then all texts)
    void RenderBackground(UICanvas &) const;
    void RenderIcon(UICanvas &) const;
    void RenderText(UICanvas &) const;

    void SetStyle(UIButtonStyle *);
    const UIButtonStyle *GetButtonStyle() const { return mStyle; }

    void SetText(const UIString &);                                            // also derives the localized text
    void GetText(UIString &out) const { out = mText; }
    const UIString &GetText() const { return mText; }
    void SetLocalText(const UIString &);
    void GetLocalText(UIString &out) const { out = mLocalText; }
    const UIString &GetLocalText() const { return mLocalText; }

    bool GetTextSize(UISize &size) const;
    bool GetDesiredSize(UISize &size) const;

    void SetIsDefaultButton(bool b) { SetButtonBit(BABF_IsDefault, b); }
    bool IsDefaultButton() const { return (mButtonAttributeBits & BABF_IsDefault) != 0; }
    void SetIsCancelButton(bool b) { SetButtonBit(BABF_IsCancel, b); }
    bool IsCancelButton() const { return (mButtonAttributeBits & BABF_IsCancel) != 0; }
    void SetIsPopupButton(bool b) { SetButtonBit(BABF_Popup, b); }
    bool IsPopupButton() const { return (mButtonAttributeBits & BABF_Popup) != 0; }
    void SetIsPopupEatPress(bool b) { SetButtonBit(BABF_PopupEatPress, b); }
    bool IsPopupEatPress() const { return (mButtonAttributeBits & BABF_PopupEatPress) != 0; }
    void SetIsAllMouseButtons(bool b) { SetButtonBit(BABF_AllMouseButtons, b); }
    bool IsAllMouseButtons() const { return (mButtonAttributeBits & BABF_AllMouseButtons) != 0; }
    void SetIsToggleButton(bool b) { SetButtonBit(BABF_Toggle, b); }
    bool IsToggleButton() const { return (mButtonAttributeBits & BABF_Toggle) != 0; }
    void SetIsToggleDown(bool b);                                              // activates the button while it is down
    bool IsToggleDown() const { return IsToggleButton() && (mButtonAttributeBits & BABF_ToggleDown) != 0; }
    void SetIsPressedByMouse(bool b) { SetButtonBit(BABF_PressedByMouse, b); }
    bool IsPressedByMouse() const { return (mButtonAttributeBits & BABF_PressedByMouse) != 0; }
    void SetPressedStateSticky(bool b) { SetButtonBit(BABF_PressedStateSticky, b); }
    void SetAutoPressByDrag(bool b) { SetButtonBit(BABF_AutoPressByDrag, b); }
    bool IsAutoPressByDrag() const { return (mButtonAttributeBits & BABF_AutoPressByDrag) != 0; }
    void SetTextCapital(bool b);                                               // re-derives the localized text on a change
    bool GetTextCapital() const { return (mButtonAttributeBits & BABF_TextCapital) != 0; }
    unsigned short GetButtonAttributeBits() const { return mButtonAttributeBits; }

    void Press();
    bool IsPressed() const { return IsActivated(); }

    void SetIcon(UIImageStyle *icon);
    UIImageStyle *GetIcon() const { return mIcon; }
    void SetIconColor(const UIColor &c) { mIconColor = c; }
    const UIColor &GetIconColor() const { return mIconColor; }
    void SetIconAlignment(int alignment) { mIconAlignment = alignment; }
    int GetIconAlignment() const { return mIconAlignment; }
    long GetMaxTextLines() const { return mMaxTextLines; }
    long GetIconOffsetLastRender() const { return mIconOffsetLastRender; }

    // the visual state index used to pick the style entries (UIButtonStyle::State): activated -> Pressed, disabled, mouse over, selected, normal
    int GetButtonState() const;

    // "None" / "Left" / "Center" / "Right"; the parse accepts any case-insensitive prefix and, like the original, answers 0 for
    // "None" (indistinguishable from no match)
    static int GetIconAlignmentFromString(const UIString &name);
    static void GetStringFromIconAlignment(int alignment, UIString &out);

protected:
    virtual ~UIButton();

private:
    UIButton(const UIButton &);
    UIButton &operator=(const UIButton &);

    void SetButtonBit(unsigned int mask, bool value) { mButtonAttributeBits = static_cast<unsigned short>(value ? (mButtonAttributeBits | mask) : (mButtonAttributeBits & ~mask)); }
    void ApplyStyle(const UIButtonStyle *style);
    bool CalculateRenderPoint(UIPoint &renderPoint) const;
    bool HandleButtonRelease();
    bool HandleButtonPress();
    void PlayPressSound() const;
    void PlayReleaseSound() const;
    void PlayMouseOverSound() const;
    void PlayButtonSound(const UILowerString &property) const;

    UIButtonStyle *mStyle;
    UIString mText;
    UIString mLocalText;
    unsigned short mButtonAttributeBits;
    UIImageStyle *mIcon;
    mutable long mIconOffsetLastRender;
    UIRect mIconMargin;
    UIColor mIconColor;
    int mIconAlignment;
    UISize mIconMaxSize;
    UISize mIconMinSize;
    long mMaxTextLines;
};

#endif
