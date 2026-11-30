// UISliderbarStyle.h -- the look of a slider bar / scroll bar: the layout and, for each of the six parts (start / end buttons, thumb, track,
// disabled track, overlay), a button style, a margin and (start / end / thumb) a length.
#ifndef SWG_CLIENT_UIDATA_UISLIDERBARSTYLE_H
#define SWG_CLIENT_UIDATA_UISLIDERBARSTYLE_H

#include "UIUtils.h"
#include "UIWidgetStyle.h"

class UIButtonStyle;

class UISliderbarStyle : public UIWidgetStyle
{
public:
    static const char *const TypeName;   // "SliderbarStyle"

    struct PropertyName
    {
        static const UILowerString Layout, ButtonStyleStart, ButtonStyleEnd, ButtonStyleThumb, ButtonStyleTrack, ButtonStyleTrackDisabled, ButtonStyleOverlay,
            ButtonLengthStart, ButtonLengthEnd, ButtonLengthThumb, ButtonMarginStart, ButtonMarginEnd, ButtonMarginThumb, ButtonMarginTrack,
            ButtonMarginTrackDisabled, ButtonMarginOverlay;
    };

    enum ButtonType { BT_start = 0, BT_end, BT_thumb, BT_track, BT_trackDisabled, BT_overlay, BT_numButtonTypes };
    enum PropertyType { PT_style = 0, PT_length, PT_margin, PT_numPropertyTypes };

    UISliderbarStyle();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;

    UIUtils::Layout GetLayout() const { return mLayout; }
    void SetLayout(UIUtils::Layout layout);

    UIButtonStyle *GetButtonStyle(ButtonType type) const { return mButtonStyles[type]; }
    const UIRect &GetButtonMargin(ButtonType type) const { return mButtonMargins[type]; }
    long GetButtonLength(ButtonType type) const { return mButtonLengths[type]; }
    void SetButtonStyle(ButtonType type, UIButtonStyle *style);
    void SetButtonMargin(ButtonType type, const UIRect &rect);
    void SetButtonLength(ButtonType type, long length);

    // splits "button<style|length|margin><start|end|thumb|track|disabledTrack|overlay>" (case-insensitive prefixes)
    static bool FindPropertyInfo(const char *str, PropertyType &ptype, ButtonType &btype);

protected:
    virtual ~UISliderbarStyle();

private:
    UISliderbarStyle(const UISliderbarStyle &);
    UISliderbarStyle &operator=(const UISliderbarStyle &);

    UIUtils::Layout mLayout;
    UIButtonStyle *mButtonStyles[BT_numButtonTypes];
    UIRect mButtonMargins[BT_numButtonTypes];
    long mButtonLengths[BT_numButtonTypes];
};

#endif
