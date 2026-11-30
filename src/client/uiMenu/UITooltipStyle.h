// UITooltipStyle.h -- the look of a tooltip: a grid (frame) style, a text style with padding / colour / maximum width, or a template instance fed by a data source.
#ifndef SWG_CLIENT_UIMENU_UITOOLTIPSTYLE_H
#define SWG_CLIENT_UIMENU_UITOOLTIPSTYLE_H

#include "UITemplateCache.h"
#include "UIWidgetStyle.h"

class UICanvas;
class UIDataSource;
class UITextStyle;

class UITooltipStyle : public UIWidgetStyle
{
public:
    static const char *const TypeName;   // "TooltipStyle"

    struct PropertyName
    {
        static const UILowerString DataSource;
        static const UILowerString GridStyle;
        static const UILowerString MaxWidth;
        static const UILowerString Template;
        static const UILowerString TextColor;
        static const UILowerString TextPadding;
        static const UILowerString TextStyle;
        static const UILowerString BackgroundOpacity;
    };

    UITooltipStyle();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;

    void SetGridStyle(UIBaseObject *);
    void SetDataSource(UIDataSource *);
    void SetTemplate(UIBaseObject *);
    void SetTextStyle(UITextStyle *);
    void SetItemInDataSource(long item);
    long GetItemInDataSource() const { return mItemInDataSource; }
    UIBaseObject *GetGridStyle() const { return mGridStyle; }
    UIDataSource *GetDataSource() const { return mDataSource; }
    UIBaseObject *GetTemplate() const { return mTemplate; }
    UITextStyle *GetTextStyle() const { return mTextStyle; }
    long GetMaxWidth() const { return mMaxWidth; }
    const UIRect &GetTextPadding() const { return mTextPadding; }
    const UIColor &GetTextColor() const { return mTextColor; }
    float GetBackgroundOpacity() const { return mBackgroundOpacity; }

    UISize Measure() const;                                                        // the template's size, or zero
    UISize Measure(const UIString &tooltipText) const;
    void Render(UICanvas &canvas, UITime animationState) const;
    void Render(UICanvas &canvas, const UIString &tooltipText, UITime animationState) const;

protected:
    virtual ~UITooltipStyle();

private:
    UITooltipStyle(const UITooltipStyle &);
    UITooltipStyle &operator=(const UITooltipStyle &);

    UIBaseObject *mGridStyle;
    UIDataSource *mDataSource;
    long mItemInDataSource;
    UIBaseObject *mTemplate;
    mutable UITemplateCache mCache;
    long mMaxWidth;
    UIRect mTextPadding;
    UIColor mTextColor;
    UITextStyle *mTextStyle;
    float mBackgroundOpacity;
};

#endif
