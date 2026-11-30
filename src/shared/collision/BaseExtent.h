// BaseExtent.h -- abstract base of every collision extent.
#ifndef SWG_SHARED_COLLISION_BASEEXTENT_H
#define SWG_SHARED_COLLISION_BASEEXTENT_H

#include "CollisionEnums.h"
#include "Shapes3d.h"
#include "AxialBox.h"
#include "Transform.h"

class Iff;
class DebugShapeRenderer;

class BaseExtent
{
public:
    explicit BaseExtent(ExtentType extentType);
    virtual ~BaseExtent();

    virtual void load(Iff &iff) = 0;
    virtual void write(Iff &iff) const = 0;

    virtual bool contains(const Vector &vector) const = 0;
    virtual bool contains(const Vector &begin, const Vector &end) const = 0;

    bool intersect(const Vector &begin, const Vector &end, Vector *surfaceNormal, float *time) const;
    bool intersect(const Vector &begin, const Vector &end, float *time) const;
    bool intersect(const Vector &begin, const Vector &end) const;

    virtual Range rangedIntersect(const Line3d &line) const = 0;
    virtual Range rangedIntersect(const Ray3d &ray) const = 0;
    virtual Range rangedIntersect(const Segment3d &segment) const = 0;

    virtual void drawDebugShapes(DebugShapeRenderer *renderer) const = 0;

    virtual BaseExtent *clone() const = 0;
    virtual void copy(const BaseExtent *source) = 0;
    virtual void transform(const BaseExtent *source, const Transform &tform, float scale) = 0;
    virtual AxialBox getBoundingBox() const = 0;
    virtual Sphere getBoundingSphere() const = 0;
    virtual Vector getCenter() const;
    virtual float getRadius() const;
    virtual bool validate() const;

    const ExtentType &getType() const { return m_extentType; }

protected:
    virtual bool realIntersect(const Vector &begin, const Vector &end, Vector *surfaceNormal, float *time) const = 0;

private:
    ExtentType m_extentType;

    BaseExtent(const BaseExtent &);
    BaseExtent &operator=(const BaseExtent &);
};

#endif
