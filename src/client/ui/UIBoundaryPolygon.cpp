// UIBoundaryPolygon.cpp -- see UIBoundaryPolygon.h.
#include "UIBoundaryPolygon.h"

namespace
{
    // the coordinate follows the change of the control line
    void computeFixed(long control, long currentControl, int &val) { val += static_cast<int>(currentControl - control); }

    void updatePacking(const UIBoundaryPolygon::PackData &pack, int prevSize, int curSize, int &val)
    {
        if (pack.type == UIBoundaryPolygon::PT_fc)
            computeFixed(prevSize / 2, curSize / 2, val);
        else if (pack.type == UIBoundaryPolygon::PT_ff)
            computeFixed(prevSize, curSize, val);
    }
}

UIBoundaryPolygon::UIBoundaryPolygon(const std::string &name) : UIBoundary(name), mPoints(), mExtentOuter(), mExtentDirty(true), mSize() {}

UIBoundaryPolygon::~UIBoundaryPolygon() {}

// the bounding box of the points (the initial values are +-1000000)
void UIBoundaryPolygon::calculateExtent() const
{
    mExtentDirty = false;
    mExtentOuter.left = mExtentOuter.top = 1000000;
    mExtentOuter.right = mExtentOuter.bottom = -1000000;
    for (PointVector::const_iterator it = mPoints.begin(); it != mPoints.end(); ++it)
    {
        const UIPoint &pt = it->pt;
        if (pt.x < mExtentOuter.left)
            mExtentOuter.left = pt.x;
        if (pt.y < mExtentOuter.top)
            mExtentOuter.top = pt.y;
        if (pt.x > mExtentOuter.right)
            mExtentOuter.right = pt.x;
        if (pt.y > mExtentOuter.bottom)
            mExtentOuter.bottom = pt.y;
    }
}

// fewer than three points do not restrict anything; the extent test is the (never true) conjunction the original compiled; then the even-odd
// crossing count with the original's arithmetic, including its use of pt1.y where an x offset belongs ((pt2.x - pt1.x) * (pt.x - pt1.y))
bool UIBoundaryPolygon::hitTest(const UIPoint &pt) const
{
    if (mPoints.size() < 3)
        return true;
    if (mExtentDirty)
        calculateExtent();

    if (pt.x < mExtentOuter.left && pt.x >= mExtentOuter.right && pt.y < mExtentOuter.top && pt.y >= mExtentOuter.bottom)
        return false;

    bool in = false;
    const size_t n = mPoints.size();
    for (size_t i = 0, j = n - 1; i < n; j = i++)
    {
        const UIPoint &pt1 = mPoints[i].pt;
        const UIPoint &pt2 = mPoints[j].pt;
        if ((pt1.y <= pt.y && pt.y < pt2.y) || (pt2.y <= pt.y && pt.y < pt1.y))
        {
            // fild (the product), fidiv (pt2.y - pt1.y) at 24 bit precision, _ftol
            const int product = (pt2.x - pt1.x) * (pt.x - pt1.y);
            const int divisor = pt2.y - pt1.y;
            const float quotient = static_cast<float>(static_cast<double>(product) / static_cast<double>(divisor));
            const long val = static_cast<long>(quotient) + pt1.x;
            if (pt.x < val)
                in = !in;
        }
    }
    return in;
}

// every point follows the resize through its two packing rules
void UIBoundaryPolygon::onSizeChange(const UISize &prevSize, const UISize &curSize)
{
    for (PointVector::iterator it = mPoints.begin(); it != mPoints.end(); ++it)
    {
        updatePacking(it->pack[0], prevSize.x, curSize.x, it->pt.x);
        updatePacking(it->pack[1], prevSize.y, curSize.y, it->pt.y);
    }
    mExtentDirty = true;
}

// the margin rectangle is {left, top} .. {size.x - right, size.y - bottom}
void UIBoundaryPolygon::makeMarginBoundary(const UISize &size, const UIRect &margin)
{
    mPoints.clear();
    mExtentOuter.left = margin.left;
    mExtentOuter.top = margin.top;
    mExtentOuter.right = size.x - margin.right;
    mExtentOuter.bottom = size.y - margin.bottom;

    PointData pd;
    pd.pt = UIPoint(margin.left, margin.top);
    mPoints.push_back(pd);

    pd.pt.y = mExtentOuter.bottom;
    pd.pack[1].type = PT_ff;
    mPoints.push_back(pd);

    pd.pack[0].type = PT_ff;
    pd.pt.x = mExtentOuter.right;
    mPoints.push_back(pd);

    pd.pt.y = mExtentOuter.top;
    pd.pack[1].type = PT_fn;
    mPoints.push_back(pd);
}
