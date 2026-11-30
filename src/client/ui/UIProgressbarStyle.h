// UIProgressbarStyle.h -- the look of a progress bar: three images for the empty track (start cap, tiled background, end cap), three for the filled part
// (the same trio prefixed "Bar."), the layout (horizontal / vertical), the step size the filled length is rounded up to and an inverted flag.
#ifndef SWG_CLIENT_UI_UIPROGRESSBARSTYLE_H
#define SWG_CLIENT_UI_UIPROGRESSBARSTYLE_H

#include "UIUtils.h"
#include "UIWidgetStyle.h"

class UIImageStyle;

class UIProgressbarStyle : public UIWidgetStyle
{
public:
    static const char *const TypeName;   // "ProgressbarStyle"

    enum Image { StartCap = 0, Background, EndCap, BarStartCap, BarBackground, BarEndCap, LastImage };

    struct PropertyName
    {
        static const UILowerString StepSize;
        static const UILowerString StartCap;
        static const UILowerString Layout;
        static const UILowerString Inverted;
        static const UILowerString EndCap;
        static const UILowerString BarStartCap;
        static const UILowerString BarEndCap;
        static const UILowerString BarBackground;
        static const UILowerString Background;
    };

    UIProgressbarStyle();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;

    void SetImage(int index, UIImageStyle *image);
    UIImageStyle *GetImage(int index) const { return mImages[index]; }
    long GetStepSize() const { return mStepSize; }
    void SetStepSize(long step) { mStepSize = step; }
    UIUtils::Layout GetLayout() const { return mLayout; }
    void SetLayout(UIUtils::Layout layout) { mLayout = layout; }
    bool IsInverted() const { return mInverted; }

protected:
    virtual ~UIProgressbarStyle();

private:
    UIProgressbarStyle(const UIProgressbarStyle &);
    UIProgressbarStyle &operator=(const UIProgressbarStyle &);

    static int LookupImageIDByName(const UILowerString &name);                   // LastImage for any other name

    UIUtils::Layout mLayout;
    long mStepSize;
    UIImageStyle *mImages[LastImage];
    bool mInverted;
};

#endif
