// dpvs.dll: the matrix and box helpers (DpvsMath.cpp)
// DpvsMath.h
#ifndef SWG_THIRD_PARTY_DPVS_DPVSMATH_H
#define SWG_THIRD_PARTY_DPVS_DPVSMATH_H

#include "DpvsObjects.h"

namespace dpvs
{
    void fixDegenerateBox(float box[6]);
    void boxToMatrix(Matrix3x4 &out, const float box[6]);
    void sphereOfBox(float out[4], const Matrix3x4 &box);
    double maximumDistance(const float center[3], const float *points, i32 count);      // the x87 result: a double
    void boundsOfPoints(float minimum[3], float maximum[3], const float *points, u32 count);
    void boxOfPoints(float box[6], const float *points, i32 count);
    void sphereAndBoxOfPoints(float sphere[4], float box[6], const float *points, i32 count);
    bool isUniformScale(const Matrix3x4 &matrix);
    void planeOfTriangle(float out[4], const float a[3], const float b[3], const float c[3]);
    void inverse3x4(Matrix3x4 &result, const Matrix3x4 &matrix);
    void inverse4x4(Matrix4x4f &result, const Matrix4x4f &matrix);
    void inverseOf4x4(Matrix4x4f &result, const Matrix4x4f &matrix);
    void flushTiny(float *values, int count);
    i32 floorOfFloat(const float *p);
    i32 ceilingOfFloat(const float *p);
    void multiply4x4(Matrix4x4f &out, const Matrix3x4 &a, const Matrix3x4 &b);
    // DpvsGeometry.cpp: the refined tests of an object in the visibility query
    void boxCorners(float out[24], const Matrix3x4 &box, const Matrix3x4 &matrix);
    void transformedBoxBounds(float outMinimum[3], float outMaximum[3], const float lo[3], const float hi[3], const Matrix3x4 &matrix);
    void boundsOfTransformedPoints(float outMinimum[3], float outMaximum[3], const float *points, const Matrix3x4 &matrix, i32 count);
    void boxOfTransformedPoints(float box[6], const float *points, const Matrix3x4 &matrix, i32 count);
    bool boxInFrontOfPlanes(const Matrix3x4 &box, const Matrix3x4 &matrix, const float (*planes)[4], u32 mask);
    bool modelBoxTouchesBox(const Matrix3x4 &modelBox, const Matrix3x4 &objectToCell, const float box[6]);
    void fitBox(Matrix3x4 &out, const float *points, i32 count);                         // the oriented box of points
}

#endif
