// UITextboxStyle.h -- the look of a text box: caret, selection colour, text padding, mouse cursor, and per state (normal / selected / disabled) a font and a
// grid style (the background).
#ifndef SWG_CLIENT_UI_UITEXTBOXSTYLE_H
#define SWG_CLIENT_UI_UITEXTBOXSTYLE_H

#include "UIWidgetStyle.h"

class UICursor;
class UITextStyle;

class UITextboxStyle : public UIWidgetStyle
{
public:
    static const char *const TypeName;   // "TextboxStyle"

    enum State { S_Normal = 0, S_Selected = 1, S_Disabled = 2, S_Count = 3 };

    struct PropertyName
    {
        static const UILowerString CaratColor, CaratWidth, Cursor, DisabledGridStyle, DisabledTextStyle, NormalGridStyle, NormalTextStyle, TextPadding,
            SelectedGridStyle, SelectedTextStyle, SelectionColor, SelectionOpacity, TextColor, SoundKeyclick;
    };

    UITextboxStyle();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;

    void SetTextStyle(int state, UITextStyle *font);
    UITextStyle *GetTextStyle(int state) const;                                // an unset state uses the normal one
    void SetGridStyle(int state, UIBaseObject *grid);
    UIBaseObject *GetGridStyle(int state) const;                               // an unset state uses the normal one
    void SetCaratColor(const UIColor &c) { mCaratColor = c; }
    void GetCaratColor(UIColor &out) const { out = mCaratColor; }
    void SetCaratWidth(long w) { mCaratWidth = w; }
    long GetCaratWidth() const { return mCaratWidth; }
    void SetCursor(UICursor *cursor);
    UICursor *GetCursor() const { return mCursor; }
    void SetTextPadding(const UIRect &r) { mTextPadding = r; }
    void GetTextPadding(UIRect &out) const { out = mTextPadding; }
    const UIColor &GetSelectionColor() const { return mSelectionColor; }
    float GetSelectionOpacity() const { return mSelectionOpacity; }
    const UIColor &GetTextColor() const { return mTextColor; }
    void PlayKeyclickSound() const;

    static int GetGridState(const UILowerString &name);
    static int GetTextState(const UILowerString &name);

protected:
    virtual ~UITextboxStyle();

private:
    UITextboxStyle(const UITextboxStyle &);
    UITextboxStyle &operator=(const UITextboxStyle &);

    UIColor mCaratColor;
    long mCaratWidth;
    UIColor mSelectionColor;
    float mSelectionOpacity;
    UIRect mTextPadding;
    UICursor *mCursor;
    UIBaseObject *mGridStyles[S_Count];
    UITextStyle *mTextStyles[S_Count];
    UIColor mTextColor;
    UINarrowString mSoundKeyclick;
};

#endif
