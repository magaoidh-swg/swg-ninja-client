// CollisionUtils.h -- the parts of CollisionUtils the floor code uses: the cell transforms (a point or a direction from the space of one
// cell into the space of another) and the 2d tangent helpers (classification of a point against a directed segment
// and the left / right tangents from a point to a convex polygon and between two convex polygons).
#ifndef SWG_SHARED_COLLISION_FLOOR_COLLISIONUTILS_H
#define SWG_SHARED_COLLISION_FLOOR_COLLISIONUTILS_H

#include "Vector.h"

#include <vector>

class CellProperty;

namespace CollisionUtils
{
    // A null cell means the world cell.  Both cells have to be the same object or have owners with a world transform.
    Vector transformToCell(const CellProperty *cell, const Vector &position, const CellProperty *destinationCell);
    Vector transformToWorld(const CellProperty *cell, const Vector &position);
    Vector transformFromWorld(const Vector &position, const CellProperty *cell);
    Vector rotateToCell(const CellProperty *cell, const Vector &direction, const CellProperty *destinationCell);

    // the result of classify: the point c relative to the directed segment origin -> b
    enum PointClass
    {
        PC_Left = 0,       // cross product > 0 (beyond the tolerance 1e-6 * |b - a|^2 * |c - a|^2)
        PC_Right = 1,      // cross product < 0
        PC_Behind = 4,     // collinear, dot product < 0
        PC_Between = 5,    // collinear, 0 <= dot <= |c - a|^2
        PC_Beyond = 6      // collinear, dot > |c - a|^2
    };

    int classify(const Vector &origin, const Vector &b, const Vector &c);
    bool isLeftTangentVertex(const Vector &point, const std::vector<Vector> &polygon, int index);          // the vertex whose outgoing edge turns right of the point and whose incoming edge does not turn left
    bool isRightTangentVertex(const Vector &point, const std::vector<Vector> &polygon, int index);
    void rightTangent(const Vector &point, const std::vector<Vector> &polygon, int &outIndex);
    void leftTangent(const Vector &point, const std::vector<Vector> &polygon, int &outIndex);
    void rightTangent(const std::vector<Vector> &polygonA, const std::vector<Vector> &polygonB, int &outIndexA, int &outIndexB);
}

#endif
