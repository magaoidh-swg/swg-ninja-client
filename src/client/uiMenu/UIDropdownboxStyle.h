// UIDropdownboxStyle.h -- the look of a dropdown box: twelve images (normal / disabled / selected / pressed x start cap, background, down arrow), the
// drop-down list style, the drop distance and the padding.
#ifndef SWG_CLIENT_UIMENU_UIDROPDOWNBOXSTYLE_H
#define SWG_CLIENT_UIMENU_UIDROPDOWNBOXSTYLE_H

#include "UIWidgetStyle.h"

class UIImageStyle;

class UIDropdownboxStyle : public UIWidgetStyle
{
public:
    static const char *const TypeName;   // "DropdownboxStyle"

    enum Image
    {
        NormalStartCap = 0, NormalBackground, NormalDownArrow,
        DisabledStartCap, DisabledBackground, DisabledDownArrow,
        SelectedStartCap, SelectedBackground, SelectedDownArrow,
        PressedStartCap, PressedBackground, PressedDownArrow,
        LastImage
    };

    struct PropertyName
    {
        static const UILowerString NormalStartCap, NormalBackground, NormalDownArrow, DisabledStartCap, DisabledBackground, DisabledDownArrow,
            SelectedStartCap, SelectedBackground, SelectedDownArrow, PressedStartCap, PressedBackground, PressedDownArrow, DropBy, Padding, ListboxStyle,
            OpenSound, CloseSound;
    };

    UIDropdownboxStyle();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;

    void SetImage(Image, UIImageStyle *);
    UIImageStyle *GetImage(Image) const;
    void SetListboxStyle(UIBaseObject *);
    UIBaseObject *GetListboxStyle() const { return mListboxStyle; }
    void SetDropBy(long v) { mDropBy = v; }
    long GetDropBy() const { return mDropBy; }
    void SetPadding(const UIRect &r) { mPadding = r; }
    void GetPadding(UIRect &r) const { r = mPadding; }

protected:
    virtual ~UIDropdownboxStyle();

private:
    UIDropdownboxStyle(const UIDropdownboxStyle &);
    UIDropdownboxStyle &operator=(const UIDropdownboxStyle &);

    static bool LookupPropertyImage(const UILowerString &name, Image &image);

    long mDropBy;
    UIRect mPadding;
    UIImageStyle *mImages[LastImage];
    UIBaseObject *mListboxStyle;
};

#endif
