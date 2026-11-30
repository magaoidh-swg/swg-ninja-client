// SphereTree.h -- SphereTree<ObjectType, ExtentAccessor>, SphereTreeNode and its NodeHandle: the hierarchical sphere container the client world keeps
// its tangible objects in.
//
//
// SphereTree layout (original): +0 vptr, +4 SphereTreeNode root (0x3c bytes).  SphereTreeNode layout: +0x00 std::vector<SphereTreeNode *> children,
// +0x0c std::vector<ObjectType> contents, +0x18 Sphere maxSphere, +0x28 SphereTreeNode *parent, +0x2c Sphere realSphere.  NodeHandle: +0 vptr
// (derives from SpatialSubdivisionHandle), +4 node, +8 object (size 0xc, allocated).  SphereTree vtable (22 slots)
//    0 deleting destructor  1 addObject  2 canSee (returns true)
//    3 findInRange(origin, distance, filter, results)  4 findInRange(origin, distance, results)
//    5 findOnRay  6 findOnSegment  7 move
//    8 removeObject  9 findInRange(Capsule, filter, results)  10 findInRange(Capsule, results)
//   11 findInRange(filter, counter) 12 findInRange(counter)  13 findOnSegment(filter)
//   14 findAtPoint  15 findClosest(counter)  16 findClosest
//   17 findClosest2d(counter)  18 findClosest2d  19 validate
//   20 getNodeCount  21 getObjectCount
// Node functions of the Object instantiation: addObject, relocateObject, internalResizeRealSphere, unlinkNode
// releaseNode, getNode, getContents (with filter), the Node::find* family, getNodeCount
// getObjectCount, validate.
//
// Floating point: the original keeps expression temporaries in x87 registers; every statement below rounds exactly where the x87 code does (X87::Rounder
// for register values, float for values the original stores to memory).
// resize of the real sphere is iterative, distance sums are accumulated z, y, x (the order of the compiler's code) and the magnitude of the node
// separation uses the order z, x, y.
#ifndef SWG_SHARED_MATH_SPHERETREE_H
#define SWG_SHARED_MATH_SPHERETREE_H

#include "Capsule.h"
#include "Fatal.h"
#include "SpatialSubdivision.h"
#include "Sphere.h"
#include "Vector.h"
#include "X87Precision.h"

#include <cmath>
#include <vector>

namespace SphereTreeDetail
{
    // register arithmetic of the x87 unit at the current precision control setting
    struct Fp
    {
        X87::Rounder r;
        double add(double a, double b) const { return r(a + b); }
        double sub(double a, double b) const { return r(a - b); }
        double mul(double a, double b) const { return r(a * b); }
        double sqrt(double a) const { return r(std::sqrt(a)); }
        static float st(double v) { return static_cast<float>(v); }   // fstp dword

        // Vector::magnitudeBetweenSquared: ((dz*dz) + (dy*dy)) + (dx*dx), the differences unrounded
        double distSq(const Vector &a, const Vector &b) const
        {
            const double dx = sub(a.x, b.x), dy = sub(a.y, b.y), dz = sub(a.z, b.z);
            return add(add(mul(dz, dz), mul(dy, dy)), mul(dx, dx));
        }
        // same sum for already formed differences (registers)
        double sumSq(double dx, double dy, double dz) const { return add(add(mul(dz, dz), mul(dy, dy)), mul(dx, dx)); }
        // Vector::magnitudeSquared as the compiler emitted it: ((z*z) + (x*x)) + (y*y)
        double lengthSq(const Vector &v) const { return add(add(mul(v.z, v.z), mul(v.x, v.x)), mul(v.y, v.y)); }
        // Sphere::contains(Sphere): false when the other radius is bigger, else dist^2 <= (r - other.r)^2 (the radius difference stays in a register)
        bool contains(const Sphere &outer, const Sphere &inner) const
        {
            if (!(inner.getRadius() <= outer.getRadius()))
                return false;
            const double diff = sub(outer.getRadius(), inner.getRadius());
            const double dist2 = distSq(outer.getCenter(), inner.getCenter());
            return !(mul(diff, diff) < dist2);
        }
        // inline form used by the node code: the radius difference is stored to a float first
        bool containsStored(const Sphere &outer, const Sphere &inner) const
        {
            if (!(inner.getRadius() <= outer.getRadius()))
                return false;
            const float diff = st(sub(outer.getRadius(), inner.getRadius()));
            const double dist2 = distSq(outer.getCenter(), inner.getCenter());
            return !(mul(diff, diff) < dist2);
        }
    };

    inline bool isValidSphere(const Sphere &s)
    {
        const Vector &c = s.getCenter();
        const double v[4] = { c.x, c.y, c.z, s.getRadius() };
        for (int i = 0; i < 4; ++i)
            if (std::isnan(v[i]))
                return false;
        for (int i = 0; i < 4; ++i)
            if (!std::isfinite(v[i]))
                return false;
        return true;
    }

    // Sphere constructor of the original: warns about a negative radius
    inline Sphere makeSphere(const Vector &center, float radius)
    {
        if (radius < 0.0f)
            WarningStrictFatal("Sphere has negative radius!");
        return Sphere(center, radius);
    }

    template <class T>
    class VectorPointerPool
    {
    public:
        VectorPointerPool() : v(new std::vector<T *>) {}
        ~VectorPointerPool()
        {
            for (size_t i = 0; i < v->size(); ++i)
                delete (*v)[i];
            delete v;
            v = nullptr;
        }
        std::vector<T *> *v;
    };

    const float kEpsilon = 0.01f;
    const float kChildScale = 0.25f;
    const float kLeafScale = 10.0f;
}

template <class ObjectType, class ExtentAccessor>
class SphereTreeNode
{
public:
    class NodeHandle : public SpatialSubdivisionHandle
    {
    public:
        NodeHandle() : node(nullptr), object() {}
        ~NodeHandle() {}

        SphereTreeNode *getNode() const { return node; }
        ObjectType getObject() const { return object; }
        void setNode(SphereTreeNode *newNode) { node = newNode; }
        void setObject(ObjectType newObject) { object = newObject; }

        static std::vector<NodeHandle *> &getHandleFreeList()
        {
            static SphereTreeDetail::VectorPointerPool<NodeHandle> freeList;
            return *(freeList.v);
        }
        static NodeHandle *getNodeHandle()
        {
            NodeHandle *result = nullptr;
            if (!getHandleFreeList().empty())
            {
                result = getHandleFreeList().back();
                getHandleFreeList().pop_back();
            }
            else
                result = ExtentAccessor::allocateNodeHandle();
            return result;
        }
        void move()   // the handle part of SphereTree::move
        {
            if (node)
                node->move(this);
            else
                WarningStrictFatal("SphereTree::move was invoked for an object, but the real sphere tree node it refers to is null.");
        }
        static void releaseHandle(NodeHandle *oldHandle) { getHandleFreeList().push_back(oldHandle); }
        void removeObject()   // the handle part of SphereTree::removeObject
        {
            if (node)
            {
                node->removeObject(this);
                releaseHandle(this);
            }
        }

    private:
        SphereTreeNode *node;
        ObjectType object;
    };

    typedef void (*NodeFunctor)(SphereTreeNode *node);
    typedef SpatialSubdivisionFilter<ObjectType> Filter;

    SphereTreeNode() : parent(nullptr), maxSphere(Vector::zero, SphereTreeDetail::kEpsilon), realSphere(Sphere::zero) {}   // used for a new node and by the constructor of the tree
    // every child is deleted (the recursion, then operator delete), the child vector is emptied, parent (+0x28)
    // := NULL, the content vector is emptied, then both vectors are freed
    ~SphereTreeNode()
    {
        for (size_t i = 0; i < children.size(); ++i)
            delete children[i];
        children.clear();
        parent = nullptr;
        contents.clear();
    }

    // ---- insertion ----------------------------------------------------------------------------------------------------------
    // SphereTreeNode::addObject.  `rootGrowthInRegisters` selects the containment test of the root growth: false = the radius difference is
    // stored to a float first (SphereTree::addObject, the first insertion inlined in ClientWorld)
    // true = Sphere::contains (the re-insertion inlined in the ClientWorld notifications positionChanged / extentChanged).
    NodeHandle *addObject(ObjectType object, bool rootGrowthInRegisters = false)
    {
        using namespace SphereTreeDetail;
        const Fp fp;
        const Sphere sphere = getSphere(object);
        if (!isValidSphere(sphere))
        {
            WarningStrictFatal("SphereTreeNode::addObject - sphere for the object being added is invalid");
            return nullptr;
        }
        NodeHandle *result = nullptr;
        if (0.0f < sphere.getRadius())
        {
            if (!parent)
                growRootSphere(fp, sphere, rootGrowthInRegisters);
            const double lhs = fp.mul(fp.add(sphere.getRadius(), kEpsilon), kLeafScale);
            const double rhs = fp.mul(maxSphere.getRadius(), kChildScale);
            if (!(rhs < lhs))
            {
                // the object fits one of the children: reuse the first one whose max sphere contains it
                SphereTreeNode *candidate = nullptr;
                for (size_t i = 0; i < children.size(); ++i)
                    if (fp.contains(children[i]->maxSphere, sphere))
                    {
                        candidate = children[i];
                        break;
                    }
                if (!candidate)
                {
                    candidate = getNode();
                    candidate->parent = this;
                    candidate->maxSphere = makeSphere(sphere.getCenter(), Fp::st(fp.mul(maxSphere.getRadius(), kChildScale)));
                    candidate->realSphere = makeSphere(sphere.getCenter(), sphere.getRadius());
                    children.push_back(candidate);
                }
                result = candidate->addObject(object);
            }
            else
            {
                // too big for the children: it lives in this node
                contents.push_back(object);
                result = NodeHandle::getNodeHandle();
                result->setObject(object);
                result->setNode(this);
                growRealSphere(fp, sphere);
            }
        }
        return result;
    }

    // ---- queries ------------------------------------------------------------------------------------------------------------
    // sphere vs sphere tests in the node code: distance^2 < (r1 + r2)^2, everything in registers
    static bool sphereOverlap(const SphereTreeDetail::Fp &fp, const Sphere &a, const Sphere &b)
    {
        const double sum = fp.add(b.getRadius(), a.getRadius());
        return fp.distSq(a.getCenter(), b.getCenter()) < fp.mul(sum, sum);
    }

    // with or without a filter (a null filter accepts every object)
    void findInRange(const Sphere &range, const Filter *filter, std::vector<ObjectType> &results) const
    {
        const SphereTreeDetail::Fp fp;
        for (size_t i = 0; i < contents.size(); ++i)
        {
            const Sphere s = getSphere(contents[i]);
            if (sphereOverlap(fp, range, s) && (!filter || (*filter)(contents[i])))
                results.push_back(contents[i]);
        }
        for (size_t i = 0; i < children.size(); ++i)
        {
            const SphereTreeNode *c = children[i];
            if (fp.contains(range, c->realSphere))
                const_cast<SphereTreeNode *>(c)->getContents(filter, results);
            else if (sphereOverlap(fp, range, c->realSphere))
                c->findInRange(range, filter, results);
        }
    }
    // node level, counting every performed test (the recursion counts too)
    void findInRangeCounted(const Sphere &range, std::vector<ObjectType> &results, int &testCounter) const
    {
        const SphereTreeDetail::Fp fp;
        for (size_t i = 0; i < contents.size(); ++i)
        {
            const Sphere s = getSphere(contents[i]);
            ++testCounter;
            if (sphereOverlap(fp, range, s))
                results.push_back(contents[i]);
        }
        for (size_t i = 0; i < children.size(); ++i)
        {
            const SphereTreeNode *c = children[i];
            ++testCounter;
            if (fp.contains(range, c->realSphere))
                const_cast<SphereTreeNode *>(c)->getContents(nullptr, results);
            else if (sphereOverlap(fp, range, c->realSphere))
            {
                ++testCounter;
                c->findInRangeCounted(range, results, testCounter);
            }
        }
    }

    // ---- root level forms (the code SphereTree::findInRange inlines for its root node) ----------------------------------------------------
    // The root forms store the radius sums as floats; the containment of a child is the register form or, with a
    // counter and a filter, the form with the radius difference stored to a float.
    static bool sphereOverlapStoredSum(const SphereTreeDetail::Fp &fp, const Sphere &a, const Sphere &b)
    {
        const float sum = SphereTreeDetail::Fp::st(fp.add(b.getRadius(), a.getRadius()));
        return fp.distSq(a.getCenter(), b.getCenter()) < fp.mul(sum, sum);
    }
    void findInRangeRoot(const Sphere &range, const Filter *filter, std::vector<ObjectType> &results) const
    {
        const SphereTreeDetail::Fp fp;
        for (size_t i = 0; i < contents.size(); ++i)
        {
            const Sphere s = getSphere(contents[i]);
            if (sphereOverlapStoredSum(fp, range, s) && (!filter || (*filter)(contents[i])))
                results.push_back(contents[i]);
        }
        for (size_t i = 0; i < children.size(); ++i)
        {
            SphereTreeNode *c = children[i];
            if (fp.contains(range, c->realSphere))
                c->getContents(filter, results);
            else if (sphereOverlapStoredSum(fp, range, c->realSphere))
                c->findInRange(range, filter, results);
        }
    }
    // counted, no filter; the children are searched with the counting node form
    void findInRangeRootCounted(const Sphere &range, std::vector<ObjectType> &results, int &testCounter) const
    {
        const SphereTreeDetail::Fp fp;
        for (size_t i = 0; i < contents.size(); ++i)
        {
            const Sphere s = getSphere(contents[i]);
            ++testCounter;
            if (sphereOverlapStoredSum(fp, range, s))
                results.push_back(contents[i]);
        }
        for (size_t i = 0; i < children.size(); ++i)
        {
            SphereTreeNode *c = children[i];
            ++testCounter;
            if (fp.contains(range, c->realSphere))
                c->getContents(nullptr, results);
            else if (sphereOverlapStoredSum(fp, range, c->realSphere))
            {
                ++testCounter;
                c->findInRangeCounted(range, results, testCounter);
            }
        }
    }
    // counted with a filter; the children are searched with the uncounted filter form
    void findInRangeRootFilterCounted(const Sphere &range, const Filter &filter, std::vector<ObjectType> &results, int &testCounter) const
    {
        const SphereTreeDetail::Fp fp;
        for (size_t i = 0; i < contents.size(); ++i)
        {
            const Sphere s = getSphere(contents[i]);
            ++testCounter;
            if (sphereOverlapStoredSum(fp, range, s) && filter(contents[i]))
                results.push_back(contents[i]);
        }
        for (size_t i = 0; i < children.size(); ++i)
        {
            SphereTreeNode *c = children[i];
            ++testCounter;
            if (fp.containsStored(range, c->realSphere))
                c->getContents(&filter, results);
            else if (sphereOverlapStoredSum(fp, range, c->realSphere))
            {
                ++testCounter;
                c->findInRange(range, &filter, results);
            }
        }
    }

    // ---- bookkeeping ----------------------------------------------------------------------------------------------------------
    void dumpSphereTreeObjects(std::vector<ObjectType> &results) const
    {
        for (size_t i = 0; i < contents.size(); ++i)
            results.push_back(contents[i]);
        for (size_t i = 0; i < children.size(); ++i)
            children[i]->dumpSphereTreeObjects(results);
    }
    int getNodeCount() const
    {
        int accum = 1;
        for (size_t i = 0; i < children.size(); ++i)
            accum += children[i]->getNodeCount();
        return accum;
    }
    int getObjectCount() const
    {
        int accum = static_cast<int>(contents.size());
        for (size_t i = 0; i < children.size(); ++i)
            accum += children[i]->getObjectCount();
        return accum;
    }
    bool empty() const
    {
        if (!contents.empty())
            return false;
        for (size_t i = 0; i < children.size(); ++i)
            if (!children[i]->empty())
                return false;
        return true;
    }
    const Sphere &getRealSphere() const { return realSphere; }
    const Sphere &getMaxSphere() const { return maxSphere; }
    const SphereTreeNode *getParent() const { return parent; }
    const std::vector<SphereTreeNode *> &getChildren() const { return children; }
    const std::vector<ObjectType> &getContents() const { return contents; }

    // ---- moving / removing -----------------------------------------------------------------------------------------------------
    // the body of SphereTree::move once the handle's node is known
    void move(NodeHandle *handle)
    {
        using namespace SphereTreeDetail;
        const Fp fp;
        const Sphere sphere = getSphere(handle->getObject());
        if (!isValidSphere(sphere))
        {
            WarningStrictFatal("SphereTreeNode::move - sphere for the object being moved is invalid.");
            return;
        }
        if (!fp.containsStored(realSphere, sphere))
        {
            if (!fp.containsStored(maxSphere, sphere))
            {
                eraseContent(handle->getObject());
                handle->setNode(nullptr);
                if (parent)
                    parent->relocateObject(handle, sphere);
                else
                    relocateObject(handle, sphere);
                if (contents.empty() && children.empty() && parent)
                    parent->unlinkNode(this);
            }
            else
            {
                const Vector d(Fp::st(fp.sub(sphere.getCenter().x, realSphere.getCenter().x)), Fp::st(fp.sub(sphere.getCenter().y, realSphere.getCenter().y)),
                               Fp::st(fp.sub(sphere.getCenter().z, realSphere.getCenter().z)));
                const double newSize = fp.add(fp.sqrt(fp.lengthSq(d)), fp.add(sphere.getRadius(), kEpsilon));
                if (newSize > realSphere.getRadius())
                    internalResizeRealSphere(Fp::st(newSize));
            }
        }
    }

    void relocateObject(NodeHandle *handle, const Sphere &sphere)
    {
        using namespace SphereTreeDetail;
        const Fp fp;
        SphereTreeNode *node = this;
        for (;;)
        {
            if (!fp.containsStored(node->maxSphere, sphere))
            {
                if (node->parent)
                {
                    node = node->parent;
                    continue;
                }
                // the root can always contain an object: grow its max sphere
                const double r10 = fp.mul(sphere.getRadius(), kLeafScale);
                if (node->maxSphere.getRadius() < r10)
                    node->maxSphere.setRadius(Fp::st(r10));
                while (!fp.containsStored(node->maxSphere, sphere))
                    node->maxSphere.setRadius(Fp::st(fp.add(node->maxSphere.getRadius(), node->maxSphere.getRadius())));
                continue;
            }
            const double lhs = fp.mul(fp.add(sphere.getRadius(), kEpsilon), kLeafScale);
            const double rhs = fp.mul(node->maxSphere.getRadius(), kChildScale);
            if (!(rhs < lhs))
            {
                SphereTreeNode *candidate = nullptr;
                for (size_t i = 0; i < node->children.size(); ++i)
                    if (fp.contains(node->children[i]->maxSphere, sphere))
                    {
                        candidate = node->children[i];
                        break;
                    }
                if (!candidate)
                {
                    candidate = getNode();
                    candidate->parent = node;
                    candidate->maxSphere = makeSphere(sphere.getCenter(), Fp::st(fp.mul(node->maxSphere.getRadius(), kChildScale)));
                    candidate->realSphere = makeSphere(sphere.getCenter(), sphere.getRadius());
                    node->children.push_back(candidate);
                }
                node = candidate;
                continue;
            }
            node->contents.push_back(handle->getObject());
            handle->setNode(node);
            {
                // z, y, x squares and (sqrt + radius) + epsilon, unlike the insertion and move code
                const Vector d(Fp::st(fp.sub(sphere.getCenter().x, node->realSphere.getCenter().x)), Fp::st(fp.sub(sphere.getCenter().y, node->realSphere.getCenter().y)),
                               Fp::st(fp.sub(sphere.getCenter().z, node->realSphere.getCenter().z)));
                const double newSize = fp.add(fp.add(fp.sqrt(fp.sumSq(d.x, d.y, d.z)), sphere.getRadius()), kEpsilon);
                if (newSize > node->realSphere.getRadius())
                    node->internalResizeRealSphere(Fp::st(newSize));
            }
            return;
        }
    }

    void unlinkNode(SphereTreeNode *node)
    {
        for (size_t i = 0; i < children.size(); ++i)
            if (children[i] == node)
            {
                releaseNode(node);
                children[i] = children.back();
                children.pop_back();
                break;
            }
        if (contents.empty() && children.empty() && parent)
            parent->unlinkNode(this);
    }

    // the node part of removeObject
    void removeObject(NodeHandle *handle)
    {
        eraseContent(handle->getObject());
        if (contents.empty() && children.empty() && parent)
            parent->unlinkNode(this);
        handle->setNode(nullptr);
    }

    void internalResizeRealSphere(float newRadius)
    {
        using namespace SphereTreeDetail;
        const Fp fp;
        SphereTreeNode *node = this;
        double radius = newRadius;
        for (;;)
        {
            node->realSphere.setRadius(Fp::st(radius));
            SphereTreeNode *p = node->parent;
            if (!p)
            {
                const float rr = Fp::st(fp.add(radius, 0.1f));   // the register value of the previous step, not the stored float
                if (rr < 0.0f)
                    WarningStrictFatal("Sphere has negative radius!");
                node->maxSphere = Sphere(node->realSphere.getCenter(), rr);
                return;
            }
            if (fp.contains(p->realSphere, node->realSphere))   // the radius test of Sphere::contains, then the distance test
                return;
            const double up = fp.add(fp.sqrt(fp.distSq(node->realSphere.getCenter(), p->realSphere.getCenter())), radius);
            const float upf = Fp::st(up);
            const float pr = p->realSphere.getRadius();
            radius = fp.add((pr < upf) ? upf : pr, 0.1f);
            node = p;
        }
    }

    // ---- capsule queries -----------------------------------------------------------------------------------------------------
    // clamp(lo, v, hi) as a float
    static float clampF(float lo, float v, float hi) { return (v < lo) ? lo : ((v > hi) ? hi : v); }

    // The helper based sphere / capsule overlap of the contents loops of findInRange(Capsule) (and of its child test without a filter): the vector from A to the
    // sphere centre, its dot product with the normal, the radius sum and the clamped projection are all stored as floats.
    static bool capsuleOverlapStored(const SphereTreeDetail::Fp &fp, const Capsule &c, const Sphere &s)
    {
        using SphereTreeDetail::Fp;
        const Vector &A = c.getPointA();
        const Vector &n = c.getNormal();
        const Vector D(Fp::st(fp.sub(s.getCenter().x, A.x)), Fp::st(fp.sub(s.getCenter().y, A.y)), Fp::st(fp.sub(s.getCenter().z, A.z)));
        const float t = Fp::st(fp.add(fp.add(fp.mul(D.z, n.z), fp.mul(D.y, n.y)), fp.mul(D.x, n.x)));
        const float sum = Fp::st(fp.add(s.getRadius(), c.getRadius()));
        const float tc = clampF(0.0f, t, c.getSegmentLength());
        const Vector nt(Fp::st(fp.mul(tc, n.x)), Fp::st(fp.mul(tc, n.y)), Fp::st(fp.mul(tc, n.z)));
        return fp.distSq(D, nt) < fp.mul(sum, sum);
    }
    // inline containment test of the child loops: the dot product is formed y, z, x
    static bool capsuleContainsStored(const SphereTreeDetail::Fp &fp, const Capsule &c, const Sphere &s)
    {
        using SphereTreeDetail::Fp;
        if (s.getRadius() > c.getRadius())
            return false;
        const Vector &A = c.getPointA();
        const Vector &n = c.getNormal();
        const Vector D(Fp::st(fp.sub(s.getCenter().x, A.x)), Fp::st(fp.sub(s.getCenter().y, A.y)), Fp::st(fp.sub(s.getCenter().z, A.z)));
        const float t = Fp::st(fp.add(fp.add(fp.mul(D.y, n.y), fp.mul(D.z, n.z)), fp.mul(D.x, n.x)));
        const float diff = Fp::st(fp.sub(c.getRadius(), s.getRadius()));
        const float tc = clampF(0.0f, t, c.getSegmentLength());
        const Vector nt(Fp::st(fp.mul(tc, n.x)), Fp::st(fp.mul(tc, n.y)), Fp::st(fp.mul(tc, n.z)));
        return fp.mul(diff, diff) > fp.distSq(D, nt);
    }

    // with a filter the original tests the children with Capsule::intersectsSphere, without one with the helper form
    void findInRange(const Capsule &range, const Filter *filter, std::vector<ObjectType> &results) const
    {
        const SphereTreeDetail::Fp fp;
        for (size_t i = 0; i < contents.size(); ++i)
        {
            if (filter && !(*filter)(contents[i]))
                continue;
            if (capsuleOverlapStored(fp, range, getSphere(contents[i])))
                results.push_back(contents[i]);
        }
        for (size_t i = 0; i < children.size(); ++i)
        {
            SphereTreeNode *c = children[i];
            if (capsuleContainsStored(fp, range, c->realSphere))
                c->getContents(filter, results);
            else if (filter ? range.intersectsSphere(c->realSphere) : capsuleOverlapStored(fp, range, c->realSphere))
                c->findInRange(range, filter, results);
        }
    }

    // ---- ray / segment / point queries ------------------------------------------------------------------------------------------
    void findOnRay(const Vector &begin, const Vector &dir, std::vector<ObjectType> &results) const
    {
        using SphereTreeDetail::Fp;
        const Fp fp;
        for (size_t i = 0; i < contents.size(); ++i)
        {
            const Sphere s = getSphere(contents[i]);
            const float rsq = Fp::st(fp.mul(s.getRadius(), s.getRadius()));
            bool hit = fp.distSq(s.getCenter(), begin) <= rsq;
            if (!hit)
            {
                const Vector D(Fp::st(fp.sub(s.getCenter().x, begin.x)), Fp::st(fp.sub(s.getCenter().y, begin.y)), Fp::st(fp.sub(s.getCenter().z, begin.z)));
                const float t = Fp::st(fp.add(fp.add(fp.mul(D.y, dir.y), fp.mul(D.z, dir.z)), fp.mul(D.x, dir.x)));
                if (!(t < 0.0f))
                    hit = fp.sub(rsq, fp.sub(fp.lengthSq(D), fp.mul(t, t))) > 0.0;
            }
            if (hit)
                results.push_back(contents[i]);
        }
        for (size_t i = 0; i < children.size(); ++i)
        {
            const SphereTreeNode *c = children[i];
            const float r = c->realSphere.getRadius();
            const double rsq = fp.mul(r, r);
            if (!(rsq < fp.distSq(c->realSphere.getCenter(), begin)))
            {
                c->findOnRay(begin, dir, results);
                continue;
            }
            const double dx = fp.sub(c->realSphere.getCenter().x, begin.x);
            const double dy = fp.sub(c->realSphere.getCenter().y, begin.y);
            const double dz = fp.sub(c->realSphere.getCenter().z, begin.z);
            const double t = fp.add(fp.add(fp.mul(dz, dir.z), fp.mul(dy, dir.y)), fp.mul(dx, dir.x));
            if (t < 0.0)
                continue;
            const double len2 = fp.add(fp.add(fp.mul(dz, dz), fp.mul(dx, dx)), fp.mul(dy, dy));
            if (fp.sub(rsq, fp.sub(len2, fp.mul(t, t))) > 0.0)
                c->findOnRay(begin, dir, results);
        }
    }

    // the root level of SphereTree::findOnRay: the vector to the centre is formed as floats for the contents and the child tests, the dot
    // product is accumulated z, y, x and stays in a register, the squared length is (y*y + z*z) + x*x
    void findOnRayRoot(const Vector &begin, const Vector &dir, std::vector<ObjectType> &results) const
    {
        using SphereTreeDetail::Fp;
        const Fp fp;
        for (size_t i = 0; i < contents.size(); ++i)
        {
            const Sphere s = getSphere(contents[i]);
            const float rsq = Fp::st(fp.mul(s.getRadius(), s.getRadius()));
            bool hit = fp.distSq(s.getCenter(), begin) <= rsq;
            if (!hit)
            {
                const Vector D(Fp::st(fp.sub(s.getCenter().x, begin.x)), Fp::st(fp.sub(s.getCenter().y, begin.y)), Fp::st(fp.sub(s.getCenter().z, begin.z)));
                const double t = fp.add(fp.add(fp.mul(D.z, dir.z), fp.mul(D.y, dir.y)), fp.mul(D.x, dir.x));
                if (!(t < 0.0))
                {
                    const double len2 = fp.add(fp.add(fp.mul(D.y, D.y), fp.mul(D.z, D.z)), fp.mul(D.x, D.x));
                    hit = fp.sub(rsq, fp.sub(len2, fp.mul(t, t))) > 0.0;
                }
            }
            if (hit)
                results.push_back(contents[i]);
        }
        for (size_t i = 0; i < children.size(); ++i)
        {
            const SphereTreeNode *c = children[i];
            const float r = c->realSphere.getRadius();
            const double rsq = fp.mul(r, r);
            bool descend = !(rsq < fp.distSq(c->realSphere.getCenter(), begin));
            if (!descend)
            {
                const Vector D(Fp::st(fp.sub(c->realSphere.getCenter().x, begin.x)), Fp::st(fp.sub(c->realSphere.getCenter().y, begin.y)),
                               Fp::st(fp.sub(c->realSphere.getCenter().z, begin.z)));
                const double t = fp.add(fp.add(fp.mul(D.z, dir.z), fp.mul(D.y, dir.y)), fp.mul(D.x, dir.x));
                if (!(t < 0.0))
                {
                    const double len2 = fp.add(fp.add(fp.mul(D.y, D.y), fp.mul(D.z, D.z)), fp.mul(D.x, D.x));
                    descend = fp.sub(rsq, fp.sub(len2, fp.mul(t, t))) > 0.0;
                }
            }
            if (descend)
                c->findOnRay(begin, dir, results);
        }
    }

    // sphere vs segment (form): the closest point on the segment and dist^2 <= r^2, everything in registers
    static bool sphereTouchesSegment(const SphereTreeDetail::Fp &fp, const Sphere &s, const Vector &begin, const Vector &end)
    {
        const Vector closest = s.getCenter().findClosestPointOnLineSegment(begin, end);
        return !(fp.mul(s.getRadius(), s.getRadius()) < fp.distSq(s.getCenter(), closest));
    }
    void findOnSegment(const Vector &begin, const Vector &end, const Filter *filter, std::vector<ObjectType> &results) const
    {
        const SphereTreeDetail::Fp fp;
        for (size_t i = 0; i < contents.size(); ++i)
        {
            if (filter && !(*filter)(contents[i]))
                continue;
            if (sphereTouchesSegment(fp, getSphere(contents[i]), begin, end))
                results.push_back(contents[i]);
        }
        for (size_t i = 0; i < children.size(); ++i)
            if (sphereTouchesSegment(fp, children[i]->realSphere, begin, end))
                children[i]->findOnSegment(begin, end, nullptr, results);   // the original passes no filter down
    }
    void findAtPoint(const Vector &point, std::vector<ObjectType> &results) const
    {
        const SphereTreeDetail::Fp fp;
        for (size_t i = 0; i < contents.size(); ++i)
        {
            const Sphere s = getSphere(contents[i]);
            if (!(fp.mul(s.getRadius(), s.getRadius()) < fp.distSq(s.getCenter(), point)))
                results.push_back(contents[i]);
        }
        for (size_t i = 0; i < children.size(); ++i)
        {
            const Sphere &s = children[i]->realSphere;
            if (!(fp.mul(s.getRadius(), s.getRadius()) < fp.distSq(s.getCenter(), point)))
                children[i]->findAtPoint(point, results);
        }
    }

    // ---- closest object queries -------------------------------------------------------------------------------------------------
    // The node distance is kept in a register, the object distance is stored as a float.
    bool findClosest(const Vector &begin, float maxDistance, ObjectType &outClosest, float &outMinDistance, float &outMaxDistance, int &testCounter) const
    {
        using SphereTreeDetail::Fp;
        const Fp fp;
        ++testCounter;
        const double minDist = fp.sub(fp.sqrt(fp.distSq(realSphere.getCenter(), begin)), realSphere.getRadius());
        if (!(minDist < maxDistance))
            return false;
        if (!(minDist < outMinDistance))
            return false;
        bool found = false;
        for (size_t i = 0; i < contents.size(); ++i)
        {
            const Sphere s = getSphere(contents[i]);
            ++testCounter;
            const float dist = Fp::st(fp.sqrt(fp.distSq(s.getCenter(), begin)));
            const double minD = fp.sub(dist, s.getRadius());
            if (minD < maxDistance && minD < outMinDistance)
            {
                outClosest = contents[i];
                outMinDistance = Fp::st(minD);
                outMaxDistance = Fp::st(fp.add(s.getRadius(), dist));
                found = true;
            }
        }
        for (size_t i = 0; i < children.size(); ++i)
            found |= children[i]->findClosest(begin, maxDistance, outClosest, outMinDistance, outMaxDistance, testCounter);
        return found;
    }
    // the same in the x/z plane
    bool findClosest2d(const Vector &begin, float maxDistance, ObjectType &outClosest, float &outMinDistance, float &outMaxDistance, int &testCounter) const
    {
        using SphereTreeDetail::Fp;
        const Fp fp;
        ++testCounter;
        const double dx = fp.sub(realSphere.getCenter().x, begin.x);
        const double dz = fp.sub(realSphere.getCenter().z, begin.z);
        const double minDist = fp.sub(fp.sqrt(fp.add(fp.mul(dz, dz), fp.mul(dx, dx))), realSphere.getRadius());
        if (!(minDist < maxDistance))
            return false;
        if (!(minDist < outMinDistance))
            return false;
        return findClosest2dBody(fp, begin, maxDistance, outClosest, outMinDistance, outMaxDistance, testCounter);
    }
    bool findClosest2dBody(const SphereTreeDetail::Fp &fp, const Vector &begin, float maxDistance, ObjectType &outClosest, float &outMinDistance, float &outMaxDistance,
                           int &testCounter) const
    {
        using SphereTreeDetail::Fp;
        bool found = false;
        for (size_t i = 0; i < contents.size(); ++i)
        {
            const Sphere s = getSphere(contents[i]);
            ++testCounter;
            const double dx = fp.sub(s.getCenter().x, begin.x);
            const double dz = fp.sub(s.getCenter().z, begin.z);
            const float dist = Fp::st(fp.sqrt(fp.add(fp.mul(dz, dz), fp.mul(dx, dx))));
            const double minD = fp.sub(dist, s.getRadius());
            if (minD < maxDistance && minD < outMinDistance)
            {
                outClosest = contents[i];
                outMinDistance = Fp::st(minD);
                outMaxDistance = Fp::st(fp.add(s.getRadius(), dist));
                found = true;
            }
        }
        for (size_t i = 0; i < children.size(); ++i)
            found |= children[i]->findClosest2d(begin, maxDistance, outClosest, outMinDistance, outMaxDistance, testCounter);
        return found;
    }

    // ---- validation -------------------------------------------------------------------------------------------------------------
    // release build: the conditions are evaluated, the DEBUG_FATALs compile to nothing
    void validate() const
    {
        using SphereTreeDetail::isValidSphere;
        isValidSphere(maxSphere);
        isValidSphere(realSphere);
        for (size_t i = 0; i < contents.size(); ++i)
            isValidSphere(getSphere(contents[i]));
        for (size_t i = 0; i < children.size(); ++i)
        {
            isValidSphere(children[i]->realSphere);
            children[i]->validate();
        }
    }

    static std::vector<SphereTreeNode *> &getNodeFreeList()
    {
        static SphereTreeDetail::VectorPointerPool<SphereTreeNode> freeList;
        return *(freeList.v);
    }
    static SphereTreeNode *getNode()
    {
        SphereTreeNode *result = nullptr;
        if (!getNodeFreeList().empty())
        {
            result = getNodeFreeList().back();
            result->reinitialize();
            getNodeFreeList().pop_back();
        }
        else
            result = new SphereTreeNode;
        return result;
    }
    static void releaseNode(SphereTreeNode *node)
    {
        for (size_t i = 0; i < node->children.size(); ++i)
            releaseNode(node->children[i]);
        node->children.clear();
        node->parent = nullptr;
        node->contents.clear();
        getNodeFreeList().push_back(node);
    }

    // the minimum radius of the node code
    static Sphere getSphere(ObjectType object)
    {
        Sphere temp = ExtentAccessor::getExtent(object);
        if (temp.getRadius() < 0.5f)
            temp.setRadius(0.5f);
        return temp;
    }

private:
    void reinitialize()
    {
        children.clear();
        contents.clear();
        maxSphere = Sphere(Vector::zero, SphereTreeDetail::kEpsilon);
        parent = nullptr;
        realSphere = Sphere::zero;
    }
    void eraseContent(ObjectType o)
    {
        for (size_t i = 0; i < contents.size(); ++i)
            if (contents[i] == o)
            {
                contents[i] = contents.back();
                contents.pop_back();
                break;
            }
    }
    // root growth ("dirty hack" of the original: keep doubling until the sphere fits); see addObject for `inRegisters`
    void growRootSphere(const SphereTreeDetail::Fp &fp, const Sphere &sphere, bool inRegisters)
    {
        using namespace SphereTreeDetail;
        const double r10 = fp.mul(sphere.getRadius(), kLeafScale);
        if (maxSphere.getRadius() < r10)
            maxSphere.setRadius(Fp::st(r10));
        while (!(inRegisters ? fp.contains(maxSphere, sphere) : fp.containsStored(maxSphere, sphere)))
            maxSphere.setRadius(Fp::st(fp.add(maxSphere.getRadius(), maxSphere.getRadius())));
    }
    void growRealSphere(const SphereTreeDetail::Fp &fp, const Sphere &sphere)
    {
        using namespace SphereTreeDetail;
        const Vector d(Fp::st(fp.sub(sphere.getCenter().x, realSphere.getCenter().x)), Fp::st(fp.sub(sphere.getCenter().y, realSphere.getCenter().y)),
                       Fp::st(fp.sub(sphere.getCenter().z, realSphere.getCenter().z)));
        const double newSize = fp.add(fp.sqrt(fp.lengthSq(d)), fp.add(sphere.getRadius(), kEpsilon));
        if (newSize > realSphere.getRadius())
            internalResizeRealSphere(Fp::st(newSize));
    }
    void getContents(const Filter *filter, std::vector<ObjectType> &results)
    {
        for (size_t i = 0; i < contents.size(); ++i)
            if (!filter || (*filter)(contents[i]))
                results.push_back(contents[i]);
        for (size_t i = 0; i < children.size(); ++i)
            children[i]->getContents(filter, results);
    }

    std::vector<SphereTreeNode *> children;
    std::vector<ObjectType> contents;
    Sphere maxSphere;
    SphereTreeNode *parent;
    Sphere realSphere;
};

// SphereTree<ObjectType, ExtentAccessor>: vtable, constructor, destructor.  The functions below are the
// tree level code of the instantiation; the root node is inlined into them in the original, the root specific numerics are kept where they differ.
template <class ObjectType, class ExtentAccessor>
class SphereTree : public SpatialSubdivision<ObjectType, Sphere, ExtentAccessor>
{
public:
    typedef SphereTreeNode<ObjectType, ExtentAccessor> NodeType;
    typedef SpatialSubdivisionFilter<ObjectType> Filter;

    SphereTree() : root() {}
    virtual ~SphereTree() {}

    virtual SpatialSubdivisionHandle *addObject(ObjectType object) { return root.addObject(object); }
    // The insertion the ClientWorld notifications inline after taking an object out of its tree (positionChanged / extentChanged):
    // addObject, except that the root growth tests containment with Sphere::contains (R - r kept in a register).
    SpatialSubdivisionHandle *reinsertObject(ObjectType object) { return root.addObject(object, true); }
    virtual bool canSee(SpatialSubdivisionHandle *, const Vector &, float, float = 0.0f) const { return true; }
    virtual void findInRange(const Vector &origin, float distance, const Filter &filter, std::vector<ObjectType> &results) const
    {
        root.findInRangeRoot(SphereTreeDetail::makeSphere(origin, distance), &filter, results);
    }
    virtual void findInRange(const Vector &origin, float distance, std::vector<ObjectType> &results) const
    {
        root.findInRangeRoot(SphereTreeDetail::makeSphere(origin, distance), nullptr, results);
    }
    // slot 5: the direction is normalised on a copy
    virtual void findOnRay(const Vector &begin, const Vector &dir, std::vector<ObjectType> &results) const
    {
        Vector normDir = dir;
        normDir.normalize();
        root.findOnRayRoot(begin, normDir, results);
    }
    virtual void findOnSegment(const Vector &begin, const Vector &end, std::vector<ObjectType> &results) const { root.findOnSegment(begin, end, nullptr, results); }
    virtual void findOnSegment(const Vector &begin, const Vector &end, const Filter &filter, std::vector<ObjectType> &results) const
    {
        root.findOnSegment(begin, end, &filter, results);
    }
    virtual void move(SpatialSubdivisionHandle *object)
    {
        if (object)
            static_cast<typename NodeType::NodeHandle *>(object)->move();
    }
    virtual void removeObject(SpatialSubdivisionHandle *object)
    {
        if (object)
            static_cast<typename NodeType::NodeHandle *>(object)->removeObject();
    }
    virtual void findInRange(const Capsule &range, const Filter &filter, std::vector<ObjectType> &results) const { root.findInRange(range, &filter, results); }
    virtual void findInRange(const Capsule &range, std::vector<ObjectType> &results) const { root.findInRange(range, nullptr, results); }
    virtual void findInRange(const Vector &origin, float distance, const Filter &filter, std::vector<ObjectType> &results, int &testCounter) const
    {
        root.findInRangeRootFilterCounted(SphereTreeDetail::makeSphere(origin, distance), filter, results, testCounter);
    }
    virtual void findInRange(const Vector &origin, float distance, std::vector<ObjectType> &results, int &testCounter) const
    {
        root.findInRangeRootCounted(SphereTreeDetail::makeSphere(origin, distance), results, testCounter);
    }
    virtual void findAtPoint(const Vector &point, std::vector<ObjectType> &results) const { root.findAtPoint(point, results); }
    virtual bool findClosest(const Vector &begin, float maxDistance, ObjectType &outClosest, float &outMinDistance, float &outMaxDistance, int &testCounter) const
    {
        outMinDistance = maxDistance;
        return root.findClosest(begin, maxDistance, outClosest, outMinDistance, outMaxDistance, testCounter);
    }
    virtual bool findClosest(const Vector &begin, float maxDistance, ObjectType &outClosest, float &outMinDistance, float &outMaxDistance) const
    {
        int counter = 0;
        return findClosest(begin, maxDistance, outClosest, outMinDistance, outMaxDistance, counter);
    }
    // slot 17 / slot 18: the root test forms the difference vector as floats (y cleared) before the squares
    virtual bool findClosest2d(const Vector &begin, float maxDistance, ObjectType &outClosest, float &outMinDistance, float &outMaxDistance, int &testCounter) const
    {
        using SphereTreeDetail::Fp;
        const Fp fp;
        outMinDistance = maxDistance;
        ++testCounter;
        const Sphere &rs = root.getRealSphere();
        const Vector d(Fp::st(fp.sub(rs.getCenter().x, begin.x)), 0.0f, Fp::st(fp.sub(rs.getCenter().z, begin.z)));
        const double minDist = fp.sub(fp.sqrt(fp.add(fp.mul(d.z, d.z), fp.mul(d.x, d.x))), rs.getRadius());
        if (!(minDist < maxDistance))
            return false;
        if (!(minDist < outMinDistance))
            return false;
        return root.findClosest2dBody(fp, begin, maxDistance, outClosest, outMinDistance, outMaxDistance, testCounter);
    }
    virtual bool findClosest2d(const Vector &begin, float maxDistance, ObjectType &outClosest, float &outMinDistance, float &outMaxDistance) const
    {
        int counter = 0;
        return findClosest2d(begin, maxDistance, outClosest, outMinDistance, outMaxDistance, counter);
    }
    virtual void validate() const { root.validate(); }
    virtual int getNodeCount() const { return root.getNodeCount(); }
    virtual int getObjectCount() const { return root.getObjectCount(); }

    void dumpSphereTreeObjects(std::vector<ObjectType> &results) const { root.dumpSphereTreeObjects(results); }
    bool empty() const { return root.empty(); }
    const NodeType &getRoot() const { return root; }

private:
    SphereTree(const SphereTree &);
    SphereTree &operator=(const SphereTree &);

    NodeType root;
};

// BaseSphereTreeAccessor: the base of the extent accessors, supplies the node handle allocator
template <class ObjectType, class ExtentAccessor>
class BaseSphereTreeAccessor
{
public:
    static typename SphereTreeNode<ObjectType, ExtentAccessor>::NodeHandle *allocateNodeHandle()
    {
        return new typename SphereTreeNode<ObjectType, ExtentAccessor>::NodeHandle;
    }
};

#endif
