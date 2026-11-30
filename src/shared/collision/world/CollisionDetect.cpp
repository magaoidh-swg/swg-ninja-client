// CollisionDetect.cpp -- see CollisionDetect.h.
#include "CollisionDetect.h"

#include "BaseExtent.h"
#include "CollisionEnums.h"
#include "CollisionProperty.h"
#include "CollisionWorldConfig.h"
#include "ComponentExtent.h"
#include "CompositeExtent.h"
#include "DetailExtent.h"
#include "Fatal.h"
#include "Intersect3dSwept.h"
#include "MultiShape.h"
#include "Object.h"
#include "ShapeTests.h"
#include "SimpleExtent.h"
#include "Transform.h"

namespace
{
    int s_testCounter = 0;

    inline float f(double v) { return static_cast<float>(v); }
    inline double d(float v) { return static_cast<double>(v); }

    // the record every "nothing collides" exit writes: collided false, the empty range, no extents
    inline DetectResult noCollision() { return DetectResult(); }

    inline DetectResult collision(const BaseExtent *a, const BaseExtent *b) { return DetectResult(true, RangeConstants::inf(), a, b); }

    inline const CompositeExtent *asComposite(const BaseExtent *extent) { return static_cast<const CompositeExtent *>(extent); }

    // ---- the pair dispatchers ------------------------------------------------------------------------------------------------------

    DetectResult testSimpleSimple(const BaseExtent *extentA, const BaseExtent *extentB);
    DetectResult testSimpleSimple(const BaseExtent *extentA, const Vector &velocity, const BaseExtent *extentB);

    // component against anything: the first child that collides
    DetectResult testComponentAny(const BaseExtent *extentA, const BaseExtent *extentB)
    {
        if (extentA)
        {
            const CompositeExtent *composite = asComposite(extentA);
            for (int i = 0; i < composite->getExtentCount(); ++i)
            {
                const DetectResult result = CollisionDetect::testExtents(composite->getExtent(i), extentB);
                if (result.collided)
                    return result;
            }
        }
        return noCollision();
    }

    DetectResult testAnyComponent(const BaseExtent *extentA, const BaseExtent *extentB)
    {
        if (extentB)
        {
            const CompositeExtent *composite = asComposite(extentB);
            for (int i = 0; i < composite->getExtentCount(); ++i)
            {
                const DetectResult result = CollisionDetect::testExtents(extentA, composite->getExtent(i));
                if (result.collided)
                    return result;
            }
        }
        return noCollision();
    }

    // detail against anything: every child has to collide; the result of the last child is returned
    DetectResult testDetailAny(const BaseExtent *extentA, const BaseExtent *extentB)
    {
        if (!extentA)
            return noCollision();
        const CompositeExtent *composite = asComposite(extentA);
        DetectResult last;
        for (int i = 0; i < composite->getExtentCount(); ++i)
        {
            last = CollisionDetect::testExtents(composite->getExtent(i), extentB);
            if (!last.collided)
                return noCollision();
        }
        return last;
    }

    DetectResult testAnyDetail(const BaseExtent *extentA, const BaseExtent *extentB)
    {
        if (!extentB)
            return noCollision();
        const CompositeExtent *composite = asComposite(extentB);
        DetectResult last;
        for (int i = 0; i < composite->getExtentCount(); ++i)
        {
            last = CollisionDetect::testExtents(extentA, composite->getExtent(i));
            if (!last.collided)
                return noCollision();
        }
        return last;
    }

    DetectResult testSimpleSimple(const BaseExtent *extentA, const BaseExtent *extentB)
    {
        if (!extentA || !extentB)
            return noCollision();
        ++s_testCounter;
        const SimpleExtent *a = static_cast<const SimpleExtent *>(extentA);
        const SimpleExtent *b = static_cast<const SimpleExtent *>(extentB);
        if (ShapeTests::overlap(a->getShape(), b->getShape()) != 0)
            return collision(extentA, extentB);
        return noCollision();
    }

    // the time range of the movement clamped to [0, 1]
    DetectResult testSimpleSimple(const BaseExtent *extentA, const Vector &velocity, const BaseExtent *extentB)
    {
        if (extentA && extentB)
        {
            ++s_testCounter;
            const SimpleExtent *a = static_cast<const SimpleExtent *>(extentA);
            const SimpleExtent *b = static_cast<const SimpleExtent *>(extentB);
            const Range range = Intersect3d::IntersectMultiShapes(a->getShape(), velocity, b->getShape());
            const Range unit = RangeConstants::unit();
            const float minimum = (unit.getMin() <= range.getMin()) ? range.getMin() : unit.getMin();
            const float maximum = (range.getMax() <= unit.getMax()) ? range.getMax() : unit.getMax();
            if (minimum <= maximum)
                return DetectResult(true, Range(minimum, maximum), extentA, extentB);
        }
        return noCollision();
    }

    // component against anything with a velocity: the child result with the smallest start time
    DetectResult testComponentAny(const BaseExtent *extentA, const Vector &velocity, const BaseExtent *extentB)
    {
        if (!extentA)
            return noCollision();
        const CompositeExtent *composite = asComposite(extentA);
        DetectResult best;
        for (int i = 0; i < composite->getExtentCount(); ++i)
        {
            const DetectResult result = CollisionDetect::testExtents(composite->getExtent(i), velocity, extentB);
            if (result.collisionTime.getMin() < best.collisionTime.getMin())
                best = result;
        }
        return best;
    }

    DetectResult testAnyComponent(const BaseExtent *extentA, const Vector &velocity, const BaseExtent *extentB)
    {
        if (!extentB)
            return noCollision();
        const CompositeExtent *composite = asComposite(extentB);
        DetectResult best;
        for (int i = 0; i < composite->getExtentCount(); ++i)
        {
            const DetectResult result = CollisionDetect::testExtents(extentA, velocity, composite->getExtent(i));
            if (result.collisionTime.getMin() < best.collisionTime.getMin())
                best = result;
        }
        return best;
    }

    DetectResult testDetailAny(const BaseExtent *extentA, const Vector &velocity, const BaseExtent *extentB)
    {
        if (!extentA)
            return noCollision();
        const CompositeExtent *composite = asComposite(extentA);
        DetectResult last;
        for (int i = 0; i < composite->getExtentCount(); ++i)
        {
            last = CollisionDetect::testExtents(composite->getExtent(i), velocity, extentB);
            if (!last.collided)
                return noCollision();
        }
        return last;
    }

    DetectResult testAnyDetail(const BaseExtent *extentA, const Vector &velocity, const BaseExtent *extentB)
    {
        if (!extentB)
            return noCollision();
        const CompositeExtent *composite = asComposite(extentB);
        DetectResult last;
        for (int i = 0; i < composite->getExtentCount(); ++i)
        {
            last = CollisionDetect::testExtents(extentA, velocity, composite->getExtent(i));
            if (!last.collided)
                return noCollision();
        }
        return last;
    }

    // the common gate of the object tests: both collision properties exist, are collidable, agree to collide and (when
    // the template flags are used) the materials of A hit a material B blocks
    bool objectsMayCollide(const Object *objectA, const Object *objectB)
    {
        if (!objectA || !objectB)
            return false;
        const CollisionProperty *a = objectA->getCollisionProperty();
        const CollisionProperty *b = objectB->getCollisionProperty();
        if (!a->isCollidable() || !b->isCollidable())
            return false;
        if (!a->canCollideWith(b))
            return false;
        if (CollisionWorldConfig::getUseTemplateCollisionFlags() && a->getCollisionFlags().passesMaterial(b->getCollisionFlags()))
            return false;
        return true;
    }
}

DetectResult::DetectResult() : collided(false), collisionTime(RangeConstants::empty()), extentA(nullptr), extentB(nullptr) {}

const BaseExtent *CollisionDetect::getExtent_p(const Object *object)
{
    if (!object)
        return nullptr;
    const CollisionProperty *collision = object->getCollisionProperty();
    if (!collision)
        return nullptr;
    return collision->getExtent_p();
}

DetectResult CollisionDetect::testExtents(const BaseExtent *extentA, const BaseExtent *extentB)
{
    if (extentA && extentB)
    {
        const ExtentType typeA = extentA->getType();
        const ExtentType typeB = extentB->getType();
        if (typeA == ET_Simple)
        {
            if (typeB == ET_Simple)
                return testSimpleSimple(extentA, extentB);
        }
        else
        {
            if (typeA == ET_Component)
                return testComponentAny(extentA, extentB);
            if (typeA == ET_Detail)
                return testDetailAny(extentA, extentB);
        }
        if (typeB == ET_Component)
            return testAnyComponent(extentA, extentB);
        if (typeB == ET_Detail)
            return testAnyDetail(extentA, extentB);
    }
    return noCollision();
}

DetectResult CollisionDetect::testExtents(const BaseExtent *extentA, const Vector &velocity, const BaseExtent *extentB)
{
    if (extentA && extentB)
    {
        const ExtentType typeA = extentA->getType();
        const ExtentType typeB = extentB->getType();
        if (typeA == ET_Simple)
        {
            if (typeB == ET_Simple)
                return testSimpleSimple(extentA, velocity, extentB);
        }
        else
        {
            if (typeA == ET_Component)
                return testComponentAny(extentA, velocity, extentB);
            if (typeA == ET_Detail)
                return testDetailAny(extentA, velocity, extentB);
        }
        if (typeB == ET_Component)
            return testAnyComponent(extentA, velocity, extentB);
        if (typeB == ET_Detail)
            return testAnyDetail(extentA, velocity, extentB);
    }
    return noCollision();
}

// both simple extents' shapes stretched five times along their local y axis and tested as cylinders
DetectResult CollisionDetect::testExtentsAsCylinders(const BaseExtent *extentA, const BaseExtent *extentB)
{
    if (!extentA || !extentB)
        return noCollision();
    ++s_testCounter;
    const MultiShape &a = static_cast<const SimpleExtent *>(extentA)->getShape();
    const MultiShape &b = static_cast<const SimpleExtent *>(extentB)->getShape();
    const MultiShape stretchedA(static_cast<MultiShape::BaseType>(a.getBaseType()), static_cast<MultiShape::ShapeType>(a.getShapeType()), a.getCenter(), a.getAxisX(),
                                a.getAxisY(), a.getAxisZ(), a.getExtentX(), f(d(a.getExtentY()) * 5.0), a.getExtentZ());
    const MultiShape stretchedB(static_cast<MultiShape::BaseType>(b.getBaseType()), static_cast<MultiShape::ShapeType>(b.getShapeType()), b.getCenter(), b.getAxisX(),
                                b.getAxisY(), b.getAxisZ(), b.getExtentX(), f(d(b.getExtentY()) * 5.0), b.getExtentZ());
    if (ShapeTests::overlapCylinderCylinder(stretchedA.getCylinder(), stretchedB.getCylinder()) != 0)
        return collision(extentA, extentB);
    return noCollision();
}

DetectResult CollisionDetect::testObjects(const Object *objectA, const Object *objectB)
{
    if (objectsMayCollide(objectA, objectB))
        return testExtents(getExtent_p(objectA), getExtent_p(objectB));
    return noCollision();
}

DetectResult CollisionDetect::testObjects(const Object *objectA, const Vector &velocity, const Object *objectB)
{
    if (objectsMayCollide(objectA, objectB))
        return testExtents(getExtent_p(objectA), velocity, getExtent_p(objectB));
    return noCollision();
}

DetectResult CollisionDetect::testObjectsAsCylinders(const Object *objectA, const Object *objectB)
{
    if (objectsMayCollide(objectA, objectB))
        return testExtentsAsCylinders(getExtent_p(objectA), getExtent_p(objectB));
    return noCollision();
}

DetectResult CollisionDetect::testObjectExtent(const Object *objectA, const BaseExtent *extentB)
{
    if (objectA && objectA->getCollisionProperty() && objectA->getCollisionProperty()->isCollidable())
        return testExtents(getExtent_p(objectA), extentB);
    return noCollision();
}

// the sphere becomes a simple extent for the duration of the test; the record must not keep a pointer to it
DetectResult CollisionDetect::testSphereExtent(const Sphere &sphereA, const BaseExtent *extentB)
{
    SimpleExtent sphereExtent{MultiShape(sphereA)};
    DetectResult result = testExtents(&sphereExtent, extentB);
    result.extentA = nullptr;
    return result;
}

DetectResult CollisionDetect::testSphereExtent(const Sphere &sphereA, const Vector &velocity, const BaseExtent *extentB)
{
    SimpleExtent sphereExtent{MultiShape(sphereA)};
    DetectResult result = testExtents(&sphereExtent, velocity, extentB);
    result.extentA = nullptr;
    return result;
}

DetectResult CollisionDetect::testSphereObject(const Sphere &sphereA_w, const Object *objectB)
{
    if (objectB && objectB->getCollisionProperty() && objectB->getCollisionProperty()->isCollidable())
        return testSphereExtent(sphereA_w, getExtent_p(objectB));
    return noCollision();
}

DetectResult CollisionDetect::testSphereObject(const Sphere &sphereA_w, const Vector &velocity, const Object *objectB)
{
    if (objectB && objectB->getCollisionProperty() && objectB->getCollisionProperty()->isCollidable())
        return testSphereExtent(sphereA_w, velocity, getExtent_p(objectB));
    return noCollision();
}

// the capsule is the swept sphere from point A by (B - A)
DetectResult CollisionDetect::testCapsuleExtent(const Capsule &capsuleA, const BaseExtent *extentB)
{
    const Vector delta(f(d(capsuleA.getPointB().x) - capsuleA.getPointA().x), f(d(capsuleA.getPointB().y) - capsuleA.getPointA().y),
                       f(d(capsuleA.getPointB().z) - capsuleA.getPointA().z));
    const float radius = capsuleA.getRadius();
    if (radius < 0.0f)
        WarningStrictFatal("Sphere has negative radius!");
    DetectResult result = testSphereExtent(Sphere(capsuleA.getPointA(), radius), delta, extentB);
    if (result.collided)
        result.collisionTime = RangeConstants::inf();
    return result;
}

DetectResult CollisionDetect::testCapsuleObject(const Capsule &capsuleA_w, const Object *objectB)
{
    const Vector delta(f(d(capsuleA_w.getPointB().x) - capsuleA_w.getPointA().x), f(d(capsuleA_w.getPointB().y) - capsuleA_w.getPointA().y),
                       f(d(capsuleA_w.getPointB().z) - capsuleA_w.getPointA().z));
    const float radius = capsuleA_w.getRadius();
    if (radius < 0.0f)
        WarningStrictFatal("Sphere has negative radius!");
    DetectResult result = testSphereObject(Sphere(capsuleA_w.getPointA(), radius), delta, objectB);
    if (result.collided)
        result.collisionTime = RangeConstants::inf();
    return result;
}

// the capsule goes into the object's space and is swept against its local extents (simple, component, detail; a mesh through its bounding box)
DetectResult CollisionDetect::testCapsuleObjectAgainstAllTypes(const Capsule &capsule_w, const Object *objectB)
{
    DetectResult result;
    if (objectB && objectB->getCollisionProperty() && objectB->getCollisionProperty()->isCollidable())
    {
        const CollisionProperty *collision = objectB->getCollisionProperty();
        const BaseExtent *extent = collision->getExtent_l();
        if (extent)
        {
            const Transform &o2w = objectB->getTransform_o2w();
            const Vector pointA = o2w.rotateTranslate_p2l(capsule_w.getPointA());
            const Vector pointB = o2w.rotateTranslate_p2l(capsule_w.getPointB());
            const Vector delta(f(d(pointB.x) - pointA.x), f(d(pointB.y) - pointA.y), f(d(pointB.z) - pointA.z));
            const float radius = capsule_w.getRadius();
            if (radius < 0.0f)
                WarningStrictFatal("Sphere has negative radius!");
            const SimpleExtent sphereExtent{MultiShape(Sphere(pointA, radius))};
            switch (extent->getType())
            {
            case ET_Simple:
                result = testSimpleSimple(&sphereExtent, delta, extent);
                break;
            case ET_Component:
                result = testAnyComponent(&sphereExtent, delta, extent);
                break;
            case ET_Detail:
                result = testAnyDetail(&sphereExtent, delta, extent);
                break;
            case ET_Mesh:
            {
                const SimpleExtent boxExtent{MultiShape(extent->getBoundingBox())};
                result = testSimpleSimple(&sphereExtent, delta, &boxExtent);
                result.extentB = nullptr;   // the original leaves a pointer to the temporary extent here
                break;
            }
            default:
                break;
            }
        }
        result.extentA = nullptr;
        if (result.collided)
            result.collisionTime = RangeConstants::inf();
    }
    return result;
}

int CollisionDetect::getTestCounter() { return s_testCounter; }
void CollisionDetect::resetTestCounter() { s_testCounter = 0; }
