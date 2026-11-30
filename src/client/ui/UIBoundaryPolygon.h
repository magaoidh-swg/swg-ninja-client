// UIBoundaryPolygon.h -- a polygon hit-test region whose points follow the widget when it is resized: every coordinate of every point carries a packing
// rule (fixed from the near edge, from the centre or from the far edge).  UIButton keeps one (named "UIButton::Boundary") for the margin hot spot of its
// style: only the part of the button inside the margin answers the mouse.
#ifndef SWG_CLIENT_UI_UIBOUNDARYPOLYGON_H
#define SWG_CLIENT_UI_UIBOUNDARYPOLYGON_H

#include "UIBoundary.h"

#include <vector>

class UIBoundaryPolygon : public UIBoundary
{
public:
    enum PackType { PT_fn = 0, PT_fc, PT_ff, PT_pn, PT_pc, PT_pf };

    struct Rational
    {
        Rational() : n(0), d(1) {}
        int n;
        int d;
    };

    struct PackData
    {
        PackData() : type(PT_fn), prop() {}
        int type;
        Rational prop;
    };

    struct PointData
    {
        PointData() : pt() {}
        explicit PointData(const UIPoint &p, PackType packH = PT_fn, PackType packV = PT_fn) : pt(p)
        {
            pack[0].type = packH;
            pack[1].type = packV;
        }
        UIPoint pt;
        PackData pack[2];
    };

    typedef std::vector<PointData> PointVector;

    explicit UIBoundaryPolygon(const std::string &name);

    virtual bool hitTest(const UIPoint &pt) const;
    virtual void onSizeChange(const UISize &prevSize, const UISize &curSize);
    virtual ~UIBoundaryPolygon();

    const PointVector &getPoints() const { return mPoints; }
    // a rectangle inset by `margin` inside `size`: four points, the right / bottom ones packed from the far edge
    void makeMarginBoundary(const UISize &size, const UIRect &margin);

private:
    UIBoundaryPolygon(const UIBoundaryPolygon &);
    UIBoundaryPolygon &operator=(const UIBoundaryPolygon &);

    void calculateExtent() const;

    PointVector mPoints;
    mutable UIRect mExtentOuter;
    mutable bool mExtentDirty;
    UISize mSize;
};

#endif
