// UIScrollbar.h -- a slider bar bound to another widget's scroll location / extent: the thumb size is the visible part of the extent, the buttons step by
// the widget's line size, a click on the track pages.
#ifndef SWG_CLIENT_UIDATA_UISCROLLBAR_H
#define SWG_CLIENT_UIDATA_UISCROLLBAR_H

#include "UISliderbase.h"

class UIScrollbar : public UISliderbase
{
public:
    static const char *const TypeName;   // "Scrollbar"

    struct PropertyName
    {
        static const UILowerString AutoVisibility, Control;
    };

    enum StateFlags { BF_AutoVisibility = 1 };

    UIScrollbar();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual bool CanSelect() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;

    virtual long GetDesiredThumbSize(long range) const;
    virtual long GetDesiredThumbPosition(long range) const;
    virtual void IncrementValue(bool page, bool upDown, bool notify = true);
    virtual void UpdateValueFromThumbPosition(long position, long range, bool notify = true);
    virtual void UpdatePerFrame();

    // The original calls UITabbedPane::GetScrollSizes(page, line, forward, backward) directly. UITabbedPane lives in the menu library, which links this one, so
    // the call goes through a hook that UIMenuSetup::install registers (the tab strip pages by tab, not by pixel).
    typedef void (*TabbedPaneScrollSizesFn)(UIWidget &tabbedPane, UISize &pageSize, UISize &lineSize, bool forward, bool backward);
    static void SetTabbedPaneScrollSizesHook(TabbedPaneScrollSizesFn fn);

    void AttachToControl(UIWidget *control);
    UIWidget *GetAttachedControl() const { return mAttachedControl; }
    unsigned char GetState() const { return mState; }

protected:
    virtual ~UIScrollbar();

private:
    UIScrollbar(const UIScrollbar &);
    UIScrollbar &operator=(const UIScrollbar &);

    UIWidget *mAttachedControl;
    unsigned char mState;
    static TabbedPaneScrollSizesFn sTabbedPaneScrollSizes;
};

#endif
