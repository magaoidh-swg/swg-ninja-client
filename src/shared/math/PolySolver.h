// PolySolver.h -- closed form polynomial root finders of sharedMath (quadratic, cubic, quartic) and their evaluation / refinement helpers.
#ifndef SWG_SHARED_MATH_POLYSOLVER_H
#define SWG_SHARED_MATH_POLYSOLVER_H

namespace PolySolver
{
    double cubeRoot(double x);
    int solveQuadratic(const double c[3], double roots[2]);
    int solveCubic(const double c[4], double roots[3]);
    int solveQuartic(const double c[5], double roots[4]);
    double evaluateCubic(double x, const double c[4]);
    double evaluateCubicDerivative(double x, const double c[4]);
    double refineCubicRoot(double x, const double c[4]);
    double evaluateQuartic(double x, const double c[5]);
    double evaluateQuarticDerivative(double x, const double c[5]);
    double refineQuarticRoot(double x, const double c[5]);

    // the four debugging statics (largest residual before / after refinement)
    struct RefineStatistics { double cubicBefore, cubicAfter, quarticBefore, quarticAfter; };
    RefineStatistics &refineStatistics();
}

#endif
