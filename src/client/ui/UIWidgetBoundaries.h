// UIWidgetBoundaries.h -- the set of UIBoundary regions a widget carries, keyed by the case-insensitive boundary name.  The widget answers a hit only when
// one of them does; they are told when the widget is resized; the set owns its boundaries.
#ifndef SWG_CLIENT_UI_UIWIDGETBOUNDARIES_H
#define SWG_CLIENT_UI_UIWIDGETBOUNDARIES_H

#include "UILowerString.h"
#include "UITypes.h"

#include <map>
#include <string>

class UIBoundary;
class UIWidget;

class UIWidgetBoundaries
{
public:
    explicit UIWidgetBoundaries(UIWidget &widget);
    ~UIWidgetBoundaries();                                                        // deletes every boundary

    void addBoundary(UIBoundary &boundary);                                       // a boundary whose name is taken is not added
    void removeBoundary(UIBoundary &boundary);                                    // the boundary is not deleted
    bool hitTest(const UIPoint &pt) const;
    void onSizeChange(const UISize &prevSize, const UISize &curSize);
    bool empty() const { return mBoundaries.empty(); }
    UIBoundary *findBoundary(const std::string &name) const;

private:
    UIWidgetBoundaries(const UIWidgetBoundaries &);
    UIWidgetBoundaries &operator=(const UIWidgetBoundaries &);

    typedef std::map<UILowerString, UIBoundary *> BoundaryMap;
    BoundaryMap mBoundaries;
    UIWidget &mWidget;
};

#endif
