// UIButtonStyle.h -- the look of a button: for each of the five states a font, a text colour, a text margin and an icon colour, plus the text alignment.
#ifndef SWG_CLIENT_UI_UIBUTTONSTYLE_H
#define SWG_CLIENT_UI_UIBUTTONSTYLE_H

#include "UIWidgetStyle.h"

class UITextStyle;

class UIButtonStyle : public UIWidgetStyle
{
public:
    static const char *const TypeName;   // "ButtonStyle"

    enum State { S_Normal = 0, S_Selected = 1, S_Disabled = 2, S_Pressed = 3, S_MouseOver = 4, S_Count = 5 };
    enum Kind { K_TextStyle = 0, K_TextColor = 1, K_TextMargin = 2, K_IconColor = 3 };

    struct PropertyName
    {
        static const UILowerString NormalTextStyle, NormalTextColor, NormalIconColor, SelectedTextStyle, SelectedTextColor, SelectedIconColor,
            DisabledTextStyle, DisabledTextColor, DisabledIconColor, PressedTextStyle, PressedTextColor, PressedIconColor, MouseOverTextStyle,
            MouseOverTextColor, MouseOverIconColor, PressSound, ReleaseSound, MouseOverSound, TextCapital, TextAlignment, TextAlignmentVertical,
            NormalTextMargin, DisabledTextMargin, PressedTextMargin, MouseOverTextMargin, SelectedTextMargin;
    };

    UIButtonStyle();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual void Link();

    void SetFont(int state, UITextStyle *font);
    UITextStyle *GetFont(int state) const;                                     // an unset state uses the normal font
    UIColor &GetTextColor(int state) { return mStates[state].textColor; }
    const UIColor &GetTextColor(int state) const { return mStates[state].textColor; }
    UIRect &GetTextMargin(int state) { return mStates[state].textMargin; }
    const UIRect &GetTextMargin(int state) const { return mStates[state].textMargin; }
    UIColor &GetIconColor(int state) { return mStates[state].iconColor; }
    const UIColor &GetIconColor(int state) const { return mStates[state].iconColor; }
    int GetTextAlignment() const { return mTextAlignment; }
    int GetTextAlignmentVertical() const { return mTextAlignmentVertical; }
    bool GetTextCapital() const { return mTextCapital; }
    void SetTextCapital(bool b) { mTextCapital = b; }

    // splits "<State><Kind>" ("NormalTextStyle", "MouseOverIconColor", ...) into its state and kind
    static bool ParseStatePropertyName(const char *name, int &state, int &kind);

protected:
    virtual ~UIButtonStyle();

private:
    UIButtonStyle(const UIButtonStyle &);
    UIButtonStyle &operator=(const UIButtonStyle &);

    struct StateStyle
    {
        UITextStyle *font;
        UIColor textColor;
        UIRect textMargin;
        UIColor iconColor;
    };

    StateStyle mStates[S_Count];
    short mTextAlignment;
    short mTextAlignmentVertical;
    bool mTextCapital;
};

#endif
