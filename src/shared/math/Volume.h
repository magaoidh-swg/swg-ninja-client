// Volume.h -- convex volume described by a list of inward-facing planes (frustum / cone / selection volume).
#ifndef SWG_SHARED_MATH_VOLUME_H
#define SWG_SHARED_MATH_VOLUME_H

#include "Plane.h"
#include "Sphere.h"

class Volume
{
public:
    explicit Volume(int numberOfPlanes);
    Volume(const Vector &originPoint, int numberOfVertices, const Vector *vertexList);
    Volume(const Volume &rhs, const Transform &transform);
    ~Volume();

    int numberOfPlanes() const { return m_numberOfPlanes; }
    int getNumberOfPlanes() const { return m_numberOfPlanes; }
    void setPlane(int index, const Plane &plane);
    const Plane &getPlane(int index) const;

    bool contains(const Vector &point) const;
    bool contains(const Sphere &sphere) const;
    bool contains(const Vector *pointCloud, int numberOfPoints) const;
    bool intersects(const Sphere &sphere) const;
    bool intersects(const Vector &start, const Vector &end) const;
    bool fastConservativeExcludes(const Vector *pointCloud, int numberOfPoints) const;

    void transform(const Transform &transform);
    void transform(const Volume &source, const Transform &transform);

private:
    Volume(const Volume &);
    Volume &operator=(const Volume &);

    int    m_numberOfPlanes;
    Plane *m_plane;
};

#endif
