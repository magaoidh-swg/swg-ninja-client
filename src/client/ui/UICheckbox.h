// UICheckbox.h -- the check box / radio button: one checked flag, an image from the style and an optional text.
#ifndef SWG_CLIENT_UI_UICHECKBOX_H
#define SWG_CLIENT_UI_UICHECKBOX_H

#include "UIWidget.h"

class UICheckboxStyle;

class UICheckbox : public UIWidget
{
public:
    static const char *const TypeName;   // "Checkbox"

    enum Alignment { A_left = 0, A_right = 1 };

    struct PropertyName
    {
        static const UILowerString Alignment, Checked, LocalText, MaxLines, OnSet, OnUnset, Radio, SetSound, Style, Text, TextColor, UnsetSound;
    };

    UICheckbox();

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

    void SetText(const UIString &);
    void GetText(UIString &out) const { out = mText; }
    const UIString &GetText() const { return mText; }
    void SetLocalText(const UIString &);
    void GetLocalText(UIString &out) const { out = mLocalText; }
    const UIString &GetLocalText() const { return mLocalText; }

    void SetStyle(UICheckboxStyle *);
    UICheckboxStyle *GetCheckboxStyle() const { return mStyle; }

    void SetChecked(bool checked, bool sendCallback = true);
    bool IsChecked() const { return mChecked; }
    const UIColor &GetTextColor() const { return mTextColor; }
    void SetTextColor(const UIColor &c) { mTextColor = c; }
    bool GetRadio() const { return mRadio; }
    void SetRadio(bool b) { mRadio = b; }
    long GetMaxLines() const { return mMaxLines; }
    int GetAlignment() const { return mAlignment; }

    // "Left" / "Right" (the statics)
    static const UIString &GetAlignmentName(int alignment);

protected:
    virtual ~UICheckbox();

private:
    UICheckbox(const UICheckbox &);
    UICheckbox &operator=(const UICheckbox &);

    void ToggleChecked(bool playSound, bool sendCallback = true);

    UICheckboxStyle *mStyle;
    bool mChecked;
    UIString mText;
    UIString mLocalText;
    UIColor mTextColor;
    bool mRadio;
    long mMaxLines;
    int mAlignment;
};

#endif
