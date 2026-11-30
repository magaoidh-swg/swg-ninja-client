// ClientLocalWaterManager geometry core and Triangulate
// LocalWaterMesh.h
//
#ifndef SWG_CLIENT_WATER_LOCALWATERMESH_H
#define SWG_CLIENT_WATER_LOCALWATERMESH_H

#include "Vector.h"
#include "Vector2d.h"

#include <vector>

namespace Triangulate
{
    typedef std::vector<Vector2d> Input;
    typedef std::vector<int>      Output;

    float Area(const Input &contour);
    bool  InsideTriangle(float Ax, float Ay, float Bx, float By, float Cx, float Cy, float Px, float Py);
    bool  Snip(const Input &contour, int u, int v, int w, int n, const int *V);
    bool  Process(const Input &contour, Output &result);
}

namespace LocalWaterMesh
{
    int  findOrAdd(std::vector<Vector> &vertices, const Vector &vector);
    void retriangulate(std::vector<Vector> &vertices, std::vector<int> &indices, float maximumLength);

    // first part: the maximum edge length for a polygon with the given shader capability (1024 when the capability is <= 0x100)
    float maximumLengthFor(const std::vector<Vector2d> &pointList, int shaderCapability);
    // triangulate + retriangulate a polygon at `height`.  Returns false (nothing produced) for fewer than 3 points.
    bool  polygonToMesh(const std::vector<Vector2d> &pointList, float height, int shaderCapability, std::vector<Vector> &vertices, std::vector<int> &indices);
}

#endif
