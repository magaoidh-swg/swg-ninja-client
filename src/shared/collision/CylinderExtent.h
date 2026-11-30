// CylinderExtent.h -- vertical cylinder extent (FORM XCYL).
#ifndef SWG_SHARED_COLLISION_CYLINDEREXTENT_H
#define SWG_SHARED_COLLISION_CYLINDEREXTENT_H

#include "Extent.h"

class CylinderExtent : public Extent
{
public:
    CylinderExtent();
    explicit CylinderExtent(const Cylinder &cylinder);
    virtual ~CylinderExtent();

    static Extent *create(Iff &iff);
    static void install();
    static void remove();

    virtual void load(Iff &iff);
    virtual void write(Iff &iff) const;                               // UNIMPLEMENTED: the Iff is read-only
    virtual bool contains(const Vector &vector) const;
    virtual bool contains(const Vector &begin, const Vector &end) const;
    virtual Range rangedIntersect(const Line3d &line) const;
    virtual Range rangedIntersect(const Ray3d &ray) const;
    virtual Range rangedIntersect(const Segment3d &segment) const;
    virtual void drawDebugShapes(DebugShapeRenderer *renderer) const;
    virtual BaseExtent *clone() const;
    virtual void copy(const BaseExtent *source);
    virtual void transform(const BaseExtent *source, const Transform &tform, float scale);
    virtual AxialBox getBoundingBox() const;
    virtual Sphere getBoundingSphere() const;

    const Cylinder &getCylinder() const { return m_cylinder; }
    void setCylinder(const Cylinder &cylinder) { m_cylinder = cylinder; }

protected:
    virtual bool realIntersect(const Vector &begin, const Vector &end, Vector *surfaceNormal, float *time) const;

    void loadCylinder(Iff &iff);
    void load_0000(Iff &iff);

private:
    Cylinder m_cylinder;

    CylinderExtent(const CylinderExtent &);
    CylinderExtent &operator=(const CylinderExtent &);
};

#endif
