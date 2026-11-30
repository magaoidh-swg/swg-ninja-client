// UIWidgetBoundaries.cpp -- see UIWidgetBoundaries.h.
#include "UIWidgetBoundaries.h"

#include "UIBoundary.h"

UIWidgetBoundaries::UIWidgetBoundaries(UIWidget &widget) : mBoundaries(), mWidget(widget) {}

UIWidgetBoundaries::~UIWidgetBoundaries()
{
    for (BoundaryMap::iterator it = mBoundaries.begin(); it != mBoundaries.end(); ++it)
        delete it->second;
    mBoundaries.clear();
}

void UIWidgetBoundaries::addBoundary(UIBoundary &boundary)
{
    mBoundaries.insert(std::make_pair(UILowerString(boundary.getName()), &boundary));
}

void UIWidgetBoundaries::removeBoundary(UIBoundary &boundary)
{
    const BoundaryMap::iterator it = mBoundaries.find(UILowerString(boundary.getName()));
    if (it != mBoundaries.end())
        mBoundaries.erase(it);
}

// the boundaries in name order
bool UIWidgetBoundaries::hitTest(const UIPoint &pt) const
{
    for (BoundaryMap::const_iterator it = mBoundaries.begin(); it != mBoundaries.end(); ++it)
        if (it->second->hitTest(pt))
            return true;
    return false;
}

void UIWidgetBoundaries::onSizeChange(const UISize &prevSize, const UISize &curSize)
{
    for (BoundaryMap::iterator it = mBoundaries.begin(); it != mBoundaries.end(); ++it)
        it->second->onSizeChange(prevSize, curSize);
}

UIBoundary *UIWidgetBoundaries::findBoundary(const std::string &name) const
{
    const BoundaryMap::const_iterator it = mBoundaries.find(UILowerString(name));
    return it != mBoundaries.end() ? it->second : nullptr;
}
