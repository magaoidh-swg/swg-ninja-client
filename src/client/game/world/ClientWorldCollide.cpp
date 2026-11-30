// ClientWorldCollide.cpp -- the collision queries of ClientWorld
//   ClientWorld::collide, internalCollideObject, internalCollideObjects, internalCollide.
// The result record is the 8 floats of CollisionInfo (object, hit point, surface normal).  Every function takes the best hit so far in `result` (its point is the
// end of the segment still to test) and reports only a hit that is nearer, like the original.
// The transforms between world and object space are inlined in the original; they are reproduced here with their own evaluation order and roundings
// (the 53-bit x87 model of the project: double intermediates, a float wherever the machine code stores one).
#include "ClientWorld.h"

#include "Appearance.h"
#include "Extent.h"
#include "CellProperty.h"
#include "FastCollision.h"
#include "ClientWorldExternals.h"
#include "ClientWorldInternal.h"
#include "Object.h"
#include "StlportSort.h"

#include <algorithm>

namespace ClientWorldNamespace
{
    // defined in ClientWorld.cpp
    extern const Object *ms_overrideExcludeObject;
    ClientWorld::ObjectVector &allocateObjectVector();
    void freeObjectVector(ClientWorld::ObjectVector &objectVector);

    // the stable_sort call.  It uses the original's STLport algorithm instead of std::stable_sort, whose Debug STL aborts on
    // the comparator (no strict weak order for equal distances) and whose Release order of such pairs is not the original's.
    void sortCollisionObjects(std::vector<Object *> &objects, const Vector &start_w)
    {
        Object **const first = objects.data();
        StlportSort::stableSort(first, first + objects.size(), CollisionObjectSorter(start_w));
    }
}

using namespace ClientWorldNamespace;

namespace
{
    inline float f(double v) { return static_cast<float>(v); }
    inline double d(float v) { return static_cast<double>(v); }

    Vector scaleBy(const Vector &v, const Vector &s) { return Vector(v.x * s.x, v.y * s.y, v.z * s.z); }

    // world -> object space as inlines it: the position differences stay on the x87 stack, every row is
    // (m2i * dz + m1i * dy) + m0i * dx
    Vector worldToObjectUnroundedDelta(const Transform &t, const Vector &p)
    {
        const double dx = d(p.x) - t.matrix[0][3];
        const double dy = d(p.y) - t.matrix[1][3];
        const double dz = d(p.z) - t.matrix[2][3];
        return Vector(f((d(t.matrix[2][0]) * dz + d(t.matrix[1][0]) * dy) + d(t.matrix[0][0]) * dx),
                      f((d(t.matrix[2][1]) * dz + d(t.matrix[1][1]) * dy) + d(t.matrix[0][1]) * dx),
                      f((d(t.matrix[2][2]) * dz + d(t.matrix[1][2]) * dy) + d(t.matrix[0][2]) * dx));
    }

    // world -> object space as inlines it for the portal test: the same rows, the differences stored as floats first
    Vector worldToObjectRoundedDelta(const Transform &t, const Vector &p)
    {
        const float dx = f(d(p.x) - t.matrix[0][3]);
        const float dy = f(d(p.y) - t.matrix[1][3]);
        const float dz = f(d(p.z) - t.matrix[2][3]);
        return Vector(f((d(t.matrix[2][0]) * dz + d(t.matrix[1][0]) * dy) + d(t.matrix[0][0]) * dx),
                      f((d(t.matrix[2][1]) * dz + d(t.matrix[1][1]) * dy) + d(t.matrix[0][1]) * dx),
                      f((d(t.matrix[2][2]) * dz + d(t.matrix[1][2]) * dy) + d(t.matrix[0][2]) * dx));
    }

    // object -> world for a hit point: ((m_i2 * z + m_i1 * y) + m_i0 * x) + m_i3
    Vector objectToWorldPoint(const Transform &t, const Vector &p)
    {
        return Vector(f(((d(t.matrix[0][2]) * p.z + d(t.matrix[0][1]) * p.y) + d(t.matrix[0][0]) * p.x) + t.matrix[0][3]),
                      f(((d(t.matrix[1][2]) * p.z + d(t.matrix[1][1]) * p.y) + d(t.matrix[1][0]) * p.x) + t.matrix[1][3]),
                      f(((d(t.matrix[2][2]) * p.z + d(t.matrix[2][1]) * p.y) + d(t.matrix[2][0]) * p.x) + t.matrix[2][3]));
    }

    // object -> world for the normal of an appearance hit: row 0 is (m01 * y + m02 * z) + m00 * x, rows 1 and 2 are
    // (m_i0 * x + m_i1 * y) + m_i2 * z
    Vector objectToWorldAppearanceNormal(const Transform &t, const Vector &n)
    {
        return Vector(f((d(t.matrix[0][1]) * n.y + d(t.matrix[0][2]) * n.z) + d(t.matrix[0][0]) * n.x),
                      f((d(t.matrix[1][0]) * n.x + d(t.matrix[1][1]) * n.y) + d(t.matrix[1][2]) * n.z),
                      f((d(t.matrix[2][0]) * n.x + d(t.matrix[2][1]) * n.y) + d(t.matrix[2][2]) * n.z));
    }

    bool internalCollideObject(unsigned flags, const Object *object, const Vector &start_w, CollisionInfo &result, const Object *excludeObject, const void *collideParameters)
    {
        if (!object || !object->isInWorld())
            return false;
        if (object == excludeObject)
            return false;

        bool hit = false;
        const Appearance *const appearance = object->getAppearance();
        if (appearance && appearance->implementsCollide())
        {
            const bool skeletal = appearance->asSkeletalAppearance2() != nullptr;
            if (!skeletal)
            {
                if (flags & ClientWorld::CF_skeletalOnly)
                    return false;
            }
            else if (!(flags & ClientWorld::CF_skeletal))
                return false;

            const Transform &o2w = object->getTransform_o2w();
            Vector start_o = worldToObjectUnroundedDelta(o2w, start_w);
            Vector end_o = worldToObjectUnroundedDelta(o2w, result.m_point);
            const Vector &scale = object->getScale();
            const bool scaled = !skeletal && (scale.x != 1.0f || scale.y != 1.0f || scale.z != 1.0f);
            if (scaled)
            {
                // the x and y reciprocals stay on the x87 stack for both points; the z reciprocal is stored to a float (fst), the
                // start point uses the unrounded value and the end point the stored copy
                const double reciprocalX = 1.0 / d(scale.x);
                const double reciprocalY = 1.0 / d(scale.y);
                const double reciprocalZ = 1.0 / d(scale.z);
                const float storedReciprocalZ = f(reciprocalZ);
                start_o = Vector(f(d(start_o.x) * reciprocalX), f(d(start_o.y) * reciprocalY), f(reciprocalZ * start_o.z));
                end_o = Vector(f(reciprocalX * end_o.x), f(reciprocalY * end_o.y), f(d(storedReciprocalZ) * end_o.z));
            }

            // CF_extentsOnly: test the extent instead of the appearance, unless CF_useScaleThreshold is set and the object is not smaller than the template threshold
            bool extentOk = true;
            if (flags & ClientWorld::CF_useScaleThreshold)
            {
                extentOk = false;
                float threshold = 0.0f;
                if (ClientWorldExternals::hooks().getScaleThresholdBeforeExtentTest(object, &threshold))
                    extentOk = threshold > std::max(std::max(scale.x, scale.y), scale.z);
            }

            if (!(flags & ClientWorld::CF_extentsOnly) || !extentOk)
            {
                CollisionInfo info;
                info.m_point = end_o;
                if (appearance->collide(start_o, end_o, collideParameters, &info))
                {
                    hit = true;
                    result.m_object = object;
                    result.m_point = objectToWorldPoint(o2w, skeletal ? info.m_point : scaleBy(info.m_point, scale));   // scaled whenever not skeletal
                    result.m_normal = objectToWorldAppearanceNormal(o2w, info.m_normal);
                }
            }
            else
            {
                const Extent *const extent = appearance->getExtent();
                float t = 0.0f;
                if (extent && extent->intersect(start_o, end_o, &t))
                {
                    hit = true;
                    // one rounding per component
                    Vector point(f((d(end_o.x) - start_o.x) * t + start_o.x), f((d(end_o.y) - start_o.y) * t + start_o.y),
                                 f((d(end_o.z) - start_o.z) * t + start_o.z));
                    Vector normal = point - extent->getCenter();
                    normal.normalize();
                    if (!skeletal)
                        point = scaleBy(point, scale);
                    result.m_object = object;
                    result.m_point = objectToWorldPoint(o2w, point);
                    result.m_normal = o2w.rotate_l2p(normal);   // (m_i2 * z + m_i1 * y) + m_i0 * x, the order
                }
            }
        }

        const int childCount = object->getNumberOfChildObjects();
        for (int i = 0; i < childCount; ++i)
        {
            const Object *const child = object->getChildObject(i);
            if (child && (!child->isChildObject() || (flags & ClientWorld::CF_childObjects)))
            {
                CollisionInfo childResult;
                childResult.m_point = result.m_point;
                if (internalCollideObject(flags, child, start_w, childResult, excludeObject, collideParameters))
                {
                    hit = true;
                    result = childResult;
                }
            }
        }
        return hit;
    }

    // kind 0 = tangible, 1 = tangible not targetable, 3 = tangible flora
    bool internalCollideObjects(unsigned flags, int kind, const Vector &start_w, const Object *excludeObject, const void *collideParameters, CollisionInfo &result)
    {
        ObjectSphereTree *tree = nullptr;
        if (kind == 0)
            tree = &getTangibleSphereTree();
        else if (kind == 1)
            tree = &getTangibleNotTargetableSphereTree();
        else if (kind == 3)
            tree = &getTangibleFloraSphereTree();

        ClientWorld::ObjectVector &objects = allocateObjectVector();
        if (tree)
        {
            if (flags & ClientWorld::CF_skeletal)
                tree->findOnSegment(start_w, result.m_point, objects);
            else
            {
                const NoSkeletalAppearanceFilter filter;
                tree->findOnSegment(start_w, result.m_point, filter, objects);
            }
        }
        sortCollisionObjects(objects, start_w);

        bool hit = false;
        for (size_t i = 0; i < objects.size(); ++i)
        {
            Object *const object = objects[i];
            if (!object)
                continue;
            CollisionInfo info;
            info.m_point = result.m_point;
            if (internalCollideObject(flags, object, start_w, info, excludeObject, collideParameters))
            {
                result = info;
                hit = true;
            }
        }
        freeObjectVector(objects);
        return hit;
    }

    bool internalCollide(unsigned flags, const CellProperty *cell, const Vector &start_w, const Vector &end_w, const Object *excludeObject, const void *collideParameters,
                         CollisionInfo &result)
    {
        if (start_w == end_w)
            return false;
        result.m_point = end_w;
        bool hit = false;

        CollisionInfo info;
        if (cell == CellProperty::getWorldCellProperty())
        {
            const ClientWorldExternals::Hooks &hooks = ClientWorldExternals::hooks();
            if (hooks.hasTerrain())
            {
                if (flags & ClientWorld::CF_terrain)
                {
                    info = CollisionInfo();
                    if (hooks.terrainCollide(&start_w.x, &result.m_point.x, &info))
                    {
                        result = info;
                        hit = true;
                    }
                }
                if (flags & ClientWorld::CF_terrainFlora)
                {
                    info = CollisionInfo();
                    if (hooks.terrainCollideObjects(&start_w.x, &result.m_point.x, &info))
                    {
                        result = info;
                        hit = true;
                    }
                }
            }
            struct List { unsigned flag; int kind; };
            static const List lists[3] = { { ClientWorld::CF_tangible, 0 }, { ClientWorld::CF_tangibleNotTargetable, 1 }, { ClientWorld::CF_tangibleFlora, 3 } };
            for (int i = 0; i < 3; ++i)
            {
                if (!(flags & lists[i].flag))
                    continue;
                info = CollisionInfo();
                info.m_point = result.m_point;
                if (internalCollideObjects(flags, lists[i].kind, start_w, excludeObject, collideParameters, info))
                {
                    result = info;
                    hit = true;
                }
            }
        }
        else
        {
            info = CollisionInfo();
            info.m_point = result.m_point;
            if (internalCollideObject(flags, &cell->getOwner(), start_w, info, excludeObject, collideParameters))
            {
                result = info;
                hit = true;
            }
        }

        if (!(flags & ClientWorld::CF_disablePortalCrossing))
        {
            const Transform &o2w = cell->getOwner().getTransform_o2w();
            const Vector start_o = worldToObjectRoundedDelta(o2w, start_w);
            const Vector end_o = worldToObjectRoundedDelta(o2w, result.m_point);
            float t = 0.0f;
            const CellProperty *const destination = cell->getDestinationCell(start_o, end_o, t, false);
            if (destination)
            {
                // one rounding per component
                const Vector newStart(f((d(result.m_point.x) - start_w.x) * t + start_w.x), f((d(result.m_point.y) - start_w.y) * t + start_w.y),
                                      f((d(result.m_point.z) - start_w.z) * t + start_w.z));
                CollisionInfo portalInfo;
                if (internalCollide(flags, destination, newStart, result.m_point, excludeObject, collideParameters, portalInfo))
                {
                    result = portalInfo;
                    hit = true;
                }
            }
        }
        return hit;
    }
}

bool ClientWorld::collide(const CellProperty *startCell, const Vector &startPosition_w, const Vector &endPosition_w, const void *collideParameters, CollisionInfo &result,
                          unsigned flags, const Object *excludeObject)
{
    if (!excludeObject)
        excludeObject = ms_overrideExcludeObject;
    if (!FastCollision::isMeasuring())
        return internalCollide(flags, startCell, startPosition_w, endPosition_w, excludeObject, collideParameters, result);
    // measurement only (SWG_W35_02_STATS; new code, no counterpart in the original): the same call, timed
    FastCollision::beginWorldCollide();
    const bool hit = internalCollide(flags, startCell, startPosition_w, endPosition_w, excludeObject, collideParameters, result);
    FastCollision::endWorldCollide();
    return hit;
}
