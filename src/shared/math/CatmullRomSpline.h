// CatmullRomSpline.h -- Catmull-Rom spline evaluation helpers used by WaveForm's spline interpolation.
#ifndef SWG_SHARED_MATH_CATMULLROMSPLINE_H
#define SWG_SHARED_MATH_CATMULLROMSPLINE_H

#include "Vector.h"

class CatmullRomSpline
{
public:
    static void getCatmullRomSplinePoint(float c1x, float c1y, float c2x, float c2y, float c3x, float c3y,
                                         float c4x, float c4y, float t, float &resultX, float &resultY);
    static void getCatmullRomSplinePoint3d(const Vector &c1, const Vector &c2, const Vector &c3, const Vector &c4, float t, Vector &result);
};

#endif
