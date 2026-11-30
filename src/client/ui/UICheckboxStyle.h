// UICheckboxStyle.h -- the look of a checkbox: six images (normal / selected / disabled x unchecked / checked), two fonts and the text offset.
#ifndef SWG_CLIENT_UI_UICHECKBOXSTYLE_H
#define SWG_CLIENT_UI_UICHECKBOXSTYLE_H

#include "UIWidgetStyle.h"

class UIImageStyle;
class UITextStyle;

class UICheckboxStyle : public UIWidgetStyle
{
public:
    static const char *const TypeName;   // "CheckboxStyle"

    // the image slots (the property names NormalUncheckedImage ... DisabledCheckedImage)
    enum ImageSlot
    {
        I_NormalUnchecked = 0,
        I_NormalChecked,
        I_SelectedUnchecked,
        I_SelectedChecked,
        I_DisabledUnchecked,
        I_DisabledChecked,
        I_Count
    };

    struct PropertyName
    {
        static const UILowerString NormalTextStyle, NormalUncheckedImage, NormalCheckedImage, SelectedUncheckedImage, SelectedCheckedImage,
            DisabledTextStyle, DisabledUncheckedImage, DisabledCheckedImage, TextOffset, SetSound, UnsetSound;
    };

    UICheckboxStyle();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;

    void SetFont(bool normal, UITextStyle *font);
    UITextStyle *GetFont(bool normal) const;
    void SetImage(int slot, UIImageStyle *image);
    UIImageStyle *GetImage(int slot) const;                                    // an unset slot falls back to slot kFallback[slot]
    void GetTextOffset(UIPoint &out) const { out = mTextOffset; }

    // the image slot of an image property name
    static bool GetSlotForPropertyName(const UILowerString &name, int &slot);

protected:
    virtual ~UICheckboxStyle();

private:
    UICheckboxStyle(const UICheckboxStyle &);
    UICheckboxStyle &operator=(const UICheckboxStyle &);

    UIPoint mTextOffset;
    UIImageStyle *mImages[I_Count];
    UITextStyle *mNormalFont;
    UITextStyle *mDisabledFont;
};

#endif
