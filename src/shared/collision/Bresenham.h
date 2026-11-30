// Bresenham.h -- 3D Bresenham line walk over an integer grid (used by CollisionBuckets to pick the buckets along a ray).
#ifndef SWG_SHARED_COLLISION_BRESENHAM_H
#define SWG_SHARED_COLLISION_BRESENHAM_H

namespace Bresenham
{
    struct Point3D
    {
        Point3D(int xx, int yy, int zz) : x(xx), y(yy), z(zz) {}
        int x, y, z;
    };

    class PointSetter3d
    {
    public:
        PointSetter3d() {}
        virtual ~PointSetter3d() {}
        void set(const Point3D &point) { realSet(point); }
    private:
        PointSetter3d(const PointSetter3d &);
        PointSetter3d &operator=(const PointSetter3d &);
        virtual void realSet(const Point3D &point) = 0;
    };

    void FindPointsAlong(const Point3D &begin, const Point3D &end, bool sloppyStep, PointSetter3d &howTo);
}

#endif
