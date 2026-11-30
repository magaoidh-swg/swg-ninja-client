// UITreeViewStyle.h -- the look of a UITreeView: cell geometry, the colours of the grid / selection / text, the expand / collapse image styles and the default text and
// image objects the rows are drawn with.
#ifndef SWG_CLIENT_UIDATA_UITREEVIEWSTYLE_H
#define SWG_CLIENT_UIDATA_UITREEVIEWSTYLE_H

#include "UIWidgetStyle.h"

class UIImage;
class UIImageStyle;
class UIText;

class UITreeViewStyle : public UIWidgetStyle
{
public:
    static const char *const TypeName;   // "TreeViewStyle"

    struct PropertyName
    {
        static const UILowerString CellHeight;
        static const UILowerString CellPadding;
        static const UILowerString DefaultTextColor;
        static const UILowerString DefaultTextColorHighlight;
        static const UILowerString DefaultTextColorLowlight;
        static const UILowerString DefaultTextStyle;
        static const UILowerString GridColor;
        static const UILowerString ImageStyleCollapsed;
        static const UILowerString ImageStyleExpanded;
        static const UILowerString Indentation;
        static const UILowerString SelectionColorBackground;
        static const UILowerString SelectionColorRect;
        static const UILowerString SelectionTextColor;
        static const UILowerString SelectionTextColorHighlight;
        static const UILowerString SelectionTextColorLowlight;
    };

    enum ImageStyleType
    {
        IST_collapsed,
        IST_expanded,
        IST_count
    };

    enum DefaultTextColors
    {
        DTC_normal,
        DTC_highlight,
        DTC_lowlight,
        DTC_count
    };

    UITreeViewStyle();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;
    virtual void Link();

    void SetGridColor(const UIColor &color) { mGridColor = color; }
    const UIColor &GetGridColor() const { return mGridColor; }
    void SetCellPadding(const UISize &size);
    void SetCellHeight(long height);
    const UISize &GetCellPadding() const { return mCellPadding; }
    long GetCellHeight() const { return mCellHeight; }
    const UIColor &GetSelectionColorBackground() const { return mSelectionColorBackground; }
    const UIColor &GetSelectionColorRect() const { return mSelectionColorRect; }
    long GetIndentation() const { return mIndentation; }

    void SetImageStyle(ImageStyleType type, UIImageStyle *style);
    UIImageStyle *GetImageStyle(ImageStyleType type) const;
    UIImage &GetDefaultImage(ImageStyleType type);
    UIImage &GetDefaultImage(UIImageStyle *style);
    UIText &GetDefaultText(DefaultTextColors index = DTC_normal, bool selected = false);
    const UIColor &GetDefaultTextColor(DefaultTextColors index, bool selected = false) const;

protected:
    virtual ~UITreeViewStyle();

private:
    UITreeViewStyle(const UITreeViewStyle &);
    UITreeViewStyle &operator=(const UITreeViewStyle &);

    UIColor mGridColor;
    long mCellHeight;
    UISize mCellPadding;
    UIText *mDefaultRendererText;
    UIImage *mDefaultRendererImage;
    UIColor mSelectionColorBackground;
    UIColor mSelectionColorRect;
    UIImageStyle *mImageStyles[IST_count];
    long mIndentation;
    UIColor mDefaultTextColors[DTC_count];
    UIColor mSelectionTextColors[DTC_count];
};

#endif
