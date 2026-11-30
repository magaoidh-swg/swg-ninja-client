// UIListStyle.h -- the look of a UIList: cell geometry, the colours of the grid / selection / text, and the default text object the rows are drawn with.
#ifndef SWG_CLIENT_UIDATA_UILISTSTYLE_H
#define SWG_CLIENT_UIDATA_UILISTSTYLE_H

#include "UIWidgetStyle.h"

class UIImage;
class UIText;

class UIListStyle : public UIWidgetStyle
{
public:
    static const char *const TypeName;   // "ListStyle"

    struct PropertyName
    {
        static const UILowerString BackgroundColor, BackgroundOpacity, CellHeight, CellPadding, DefaultTextColor, DefaultTextStyle, GridColor, Margin,
            SelectionColorBackground, SelectionColorRect, SelectionTextColor;
    };

    UIListStyle();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual void Link();

    void SetGridColor(const UIColor &);
    void SetCellPadding(const UISize &);
    void SetCellHeight(long);
    void SetMargin(const UIRect &);
    void SetBackgroundOpacity(float);
    void SetBackgroundColor(const UIColor &);
    void SetSelectionTextColor(const UIColor &);

    const UIColor &GetGridColor() const { return mGridColor; }
    long GetCellHeight() const { return mCellHeight; }
    const UISize &GetCellPadding() const { return mCellPadding; }
    UIText &GetDefaultText() const { return *mDefaultRendererText; }
    UIImage &GetDefaultImage() const { return *mDefaultRendererImage; }
    const UIColor &GetSelectionColorBackground() const { return mSelectionColorBackground; }
    const UIColor &GetSelectionColorRect() const { return mSelectionColorRect; }
    const UIColor &GetSelectionTextColor() const { return mSelectionTextColor; }
    const UIColor &GetDefaultTextColor() const { return mDefaultTextColor; }
    const UIRect &GetMargin() const { return mMargin; }
    const UIColor &GetBackgroundColor() const { return mBackgroundColor; }
    float GetBackgroundOpacity() const { return mBackgroundOpacity; }

protected:
    virtual ~UIListStyle();

private:
    UIListStyle(const UIListStyle &);
    UIListStyle &operator=(const UIListStyle &);

    UIColor mGridColor;
    long mCellHeight;
    UISize mCellPadding;
    UIText *mDefaultRendererText;
    UIImage *mDefaultRendererImage;
    UIColor mSelectionColorBackground;
    UIColor mSelectionColorRect;
    UIColor mSelectionTextColor;
    UIColor mDefaultTextColor;
    UIRect mMargin;
    UIColor mBackgroundColor;
    float mBackgroundOpacity;
};

#endif
