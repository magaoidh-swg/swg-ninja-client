// UIGridStyle.h -- the cell grid style: tiled cell backgrounds (a selected variant per cell), horizontal and vertical grid lines with start / end
// caps, and a junction image where the lines cross.  Used by UIListbox (the rows), UITooltipStyle (the frame) and UITextboxStyle (the background).
#ifndef SWG_CLIENT_UI_UIGRIDSTYLE_H
#define SWG_CLIENT_UI_UIGRIDSTYLE_H

#include "UIWidgetStyle.h"

class UICanvas;
class UIImageStyle;

class UIGridStyle : public UIWidgetStyle
{
public:
    static const char *const TypeName;   // "GridStyle"

    enum Image
    {
        I_Background = 0, I_Junction, I_VStartCap, I_VBackground, I_VEndCap, I_HStartCap, I_HBackground, I_HEndCap,
        I_SelectedBackground, I_SelectedJunction, I_SelectedVStartCap, I_SelectedVBackground, I_SelectedVEndCap, I_SelectedHStartCap,
        I_SelectedHBackground, I_SelectedHEndCap, I_Count
    };

    struct PropertyName
    {
        static const UILowerString NormalBackground, NormalJunction, NormalVStartCap, NormalVBackground, NormalVEndCap, NormalHStartCap,
            NormalHBackground, NormalHEndCap, SelectedBackground, SelectedJunction, SelectedVStartCap, SelectedVBackground, SelectedVEndCap,
            SelectedHStartCap, SelectedHBackground, SelectedHEndCap;
    };

    UIGridStyle();

    virtual bool IsA(const UITypeID) const;
    virtual const char *GetTypeName() const;
    virtual UIBaseObject *Clone() const;
    virtual void GetPropertyNames(UIPropertyNameVector &, bool forCopy) const;
    virtual void GetLinkPropertyNames(UIPropertyNameVector &) const;
    virtual bool SetProperty(const UILowerString &name, const UIString &value);
    virtual bool GetProperty(const UILowerString &name, UIString &value) const;

    void SetImage(int index, UIImageStyle *image);
    UIImageStyle *GetImage(int index) const;

    // draws `cellCount` cells of `cellSize` from the canvas origin, only the ones inside the canvas clipping rectangle.  `selected`
    // (cellCount.x * cellCount.y flags, row major, or null) picks the Selected.Background image for a cell.
    void Render(UITime time, UICanvas &canvas, const UISize &cellSize, const UISize &cellCount, const bool *selected) const;

protected:
    virtual ~UIGridStyle();

private:
    UIGridStyle(const UIGridStyle &);
    UIGridStyle &operator=(const UIGridStyle &);

    UIImageStyle *mImages[I_Count];
};

#endif
