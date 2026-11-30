// Bresenham.cpp -- see Bresenham.h.
#include "Bresenham.h"

#include <algorithm>
#include <cstdlib>

void Bresenham::FindPointsAlong(const Point3D &begin, const Point3D &end, bool sloppyStep, PointSetter3d &howTo)
{
    const int deltaX = end.x - begin.x;
    const int deltaY = end.y - begin.y;
    const int deltaZ = end.z - begin.z;
    const int lengthX = std::abs(deltaX);
    const int lengthY = std::abs(deltaY);
    const int lengthZ = std::abs(deltaZ);
    const int lengthX2 = lengthX * 2;
    const int lengthY2 = lengthY * 2;
    const int lengthZ2 = lengthZ * 2;
    const int incrementX = (deltaX < 0) ? -1 : 1;
    const int incrementY = (deltaY < 0) ? -1 : 1;
    const int incrementZ = (deltaZ < 0) ? -1 : 1;
    int x = begin.x;
    int y = begin.y;
    int z = begin.z;

    if (lengthX2 >= std::max(lengthY2, lengthZ2))
    {
        // x dominant
        int errorY = lengthY2 - lengthX;
        int errorZ = lengthZ2 - lengthX;
        while (x != end.x + incrementX)
        {
            howTo.set(Point3D(x, y, z));
            if (errorY >= 0)
            {
                if (sloppyStep)
                {
                    howTo.set(Point3D(x + incrementX, y, z));
                    howTo.set(Point3D(x, y + incrementY, z));
                }
                y += incrementY;
                errorY -= lengthX2;
            }
            if (errorZ >= 0)
            {
                if (sloppyStep)
                {
                    howTo.set(Point3D(x + incrementX, y, z));
                    howTo.set(Point3D(x, y, z + incrementZ));
                }
                z += incrementZ;
                errorZ -= lengthX2;
            }
            x += incrementX;
            errorY += lengthY2;
            errorZ += lengthZ2;
        }
    }
    else if (lengthY2 >= std::max(lengthX2, lengthZ2))
    {
        // y dominant
        int errorX = lengthX2 - lengthY;
        int errorZ = lengthZ2 - lengthY;
        while (y != end.y + incrementY)
        {
            howTo.set(Point3D(x, y, z));
            if (errorX >= 0)
            {
                if (sloppyStep)
                {
                    howTo.set(Point3D(x, y + incrementY, z));
                    howTo.set(Point3D(x + incrementX, y, z));
                }
                x += incrementX;
                errorX -= lengthY2;
            }
            if (errorZ >= 0)
            {
                if (sloppyStep)
                {
                    howTo.set(Point3D(x, y + incrementY, z));
                    howTo.set(Point3D(x, y, z + incrementZ));
                }
                z += incrementZ;
                errorZ -= lengthY2;
            }
            y += incrementY;
            errorX += lengthX2;
            errorZ += lengthZ2;
        }
    }
    else if (lengthZ2 >= std::max(lengthX2, lengthY2))
    {
        // z dominant (the error terms are what the original computes)
        int errorX = lengthZ2 - lengthZ;
        int errorY = lengthZ2 - lengthZ;
        while (z != end.z + incrementZ)
        {
            howTo.set(Point3D(x, y, z));
            if (errorX >= 0)
            {
                if (sloppyStep)
                {
                    howTo.set(Point3D(x, y, z + incrementZ));
                    howTo.set(Point3D(x + incrementX, y, z));
                }
                x += incrementX;
                errorX -= lengthY2;
            }
            if (errorY >= 0)
            {
                if (sloppyStep)
                {
                    howTo.set(Point3D(x, y, z + incrementZ));
                    howTo.set(Point3D(x, y + incrementY, z));
                }
                y += incrementY;
                errorY -= lengthX2;
            }
            z += incrementZ;
            errorX += lengthX2;
            errorY += lengthY2;
        }
    }
}
