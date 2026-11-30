// UIProgressbar.h -- the progress bar widget: draws the empty track (a start cap, a tiled background and an end cap of its UIProgressbarStyle) and, over it,
// the filled part (the "Bar." images) for the current progress, horizontally or vertically, rounded up to the style's step size.  The loading bars of the
// ground / space loading screens and the message boxes (CuiMessageBox::setProgressbar, the "progress" widget of the download / wait boxes) use it.
#ifndef SWG_CLIENT_UI_UIPROGRESSBAR_H
#define SWG_CLIENT_UI_UIPROGRESSBAR_H

#include "UIWidget.h"

class UIImageStyle;
class UIProgressbarStyle;

class UIProgressbar : public UIWidget
{
public:
    static const char *const TypeName;   // "Progressbar"

    struct PropertyName
    {
        static const UILowerString Progress;
        static const UILowerString Style;
    };

    UIProgressbar();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual UIStyle *GetStyle() const;
    virtual void Render(UICanvas &) const;

    void SetStyle(UIProgressbarStyle *style);
    UIProgressbarStyle *GetProgressbarStyle() const { return mStyle; }
    void SetProgress(float progress) { mProgress = progress; }                    // inline (no clamp: only the property clamps)
    float GetProgress() const { return mProgress; }

protected:
    virtual ~UIProgressbar();

private:
    UIProgressbar(const UIProgressbar &);
    UIProgressbar &operator=(const UIProgressbar &);

    // UIWidget::Fill*AndCap: `length` is the width / height of the part of the widget to fill; the caps sit at its ends, the background is tiled between
    void FillHorizontallyAndCap(UICanvas &, long length, UIImageStyle *startCap, UIImageStyle *background, UIImageStyle *endCap) const;
    void FillVerticallyAndCap(UICanvas &, long length, UIImageStyle *startCap, UIImageStyle *background, UIImageStyle *endCap) const;
    void FillVerticallyAndCapInverted(UICanvas &, long length, UIImageStyle *startCap, UIImageStyle *background, UIImageStyle *endCap) const;

    UIProgressbarStyle *mStyle;
    float mProgress;
};

#endif
