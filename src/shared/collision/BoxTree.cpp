// BoxTree.cpp -- see BoxTree.h.
#include "BoxTree.h"

#include "CollisionIff.h"
#include "ExitChain.h"
#include "Intersect3d.h"
#include "MemoryBlockManager.h"
#include "X87Precision.h"

#include <cmath>

namespace
{
    const Tag TAG_BTRE = TAG(B, T, R, E);
    const Tag TAG_NODS = TAG(N, O, D, S);
    const Tag TAG_0000 = TAG_STR("0000");

    MemoryBlockManager *s_memoryBlockManager = nullptr;

    inline float f(double v) { return static_cast<float>(v); }

    // erase by overwriting with the last element (order is not preserved)
    inline void eraseUnordered(std::vector<BoxTreeNode *> &nodes, int which)
    {
        nodes[static_cast<size_t>(which)] = nodes.back();
        nodes.pop_back();
    }

    // indices of the pair of nodes whose merged box has the smallest volume
    void findClosestPair(const std::vector<BoxTreeNode *> &nodes, int &outA, int &outB)
    {
        const X87::Rounder q;
        const int count = static_cast<int>(nodes.size());
        float minValue = SharedMath::REAL_MAX;
        outA = -1;
        outB = -1;
        for (int i = 0; i < count - 1; ++i)
        {
            for (int j = i + 1; j < count; ++j)
            {
                AxialBox temp(nodes[static_cast<size_t>(i)]->m_box);     // copy of A, then add(B)
                temp.add(nodes[static_cast<size_t>(j)]->m_box);
                // (dy * dz) * dx in x87 registers, every step rounded to the precision control (24 bits in the
                // retail client's collision update -- CollisionMesh::buildBoxTree picks other pairs on near ties at 24 than at 53),
                // compared against the stored float minimum and stored as the new minimum
                const X87::Ext dy = q.e(temp.getMax().y) - temp.getMin().y;
                const X87::Ext dz = q.e(temp.getMax().z) - temp.getMin().z;
                const X87::Ext dx = q.e(temp.getMax().x) - temp.getMin().x;
                const X87::Ext volume = (dy * dz) * dx;
                if (volume < static_cast<double>(minValue))
                {
                    minValue = volume.toFloat();
                    outA = i;
                    outB = j;
                }
            }
        }
    }

    // per axis: the minimum when the point is below it, the maximum when above, the point otherwise.  An unordered compare (a NaN
    // coordinate) keeps the point: the compare against the minimum takes the maximum branch, and the compare against the maximum
    // then keeps the point.
    inline float clampToSlab(float v, float lo, float hi)
    {
        return (v < lo) ? lo : ((v > hi) ? hi : v);
    }

    // recursion of the four overlap queries: preorder, a node is entered only
    // if the shape overlaps its box
    template <class TestShape, class Test>
    void collectOverlaps(const BoxTreeNode *node, const TestShape &shape, Test test, std::vector<int> &outIds)
    {
        while (test(shape, node->m_box))
        {
            if (node->m_userId != -1)
                outIds.push_back(node->m_userId);
            if (node->m_childA)
                collectOverlaps(node->m_childA, shape, test, outIds);
            node = node->m_childB;
            if (!node)
                break;
        }
    }

    template <class TestShape, class Test>
    bool testOverlapImpl(const BoxTreeNode *root, const TestShape &shape, Test test, std::vector<int> &outIds)
    {
        if (!root)
            return false;
        const size_t oldSize = outIds.size();
        if (test(shape, root->m_box))
        {
            if (root->m_userId != -1)
                outIds.push_back(root->m_userId);
            if (root->m_childA)
                collectOverlaps(root->m_childA, shape, test, outIds);
            if (root->m_childB)
                collectOverlaps(root->m_childB, shape, test, outIds);
        }
        return oldSize != outIds.size();
    }
}

// ======================================================================
// BoxTreeNode

void BoxTreeNode::install()
{
    s_memoryBlockManager = new MemoryBlockManager("BoxTreeNode::memoryBlockManager", true, memoryBlockElementSize<BoxTreeNode>(0x28), 0, 0, 0);
    ExitChain::add(BoxTreeNode::remove, "BoxTreeNode::remove", 0, false);
}

void BoxTreeNode::remove()
{
    delete s_memoryBlockManager;
    s_memoryBlockManager = nullptr;
}

void *BoxTreeNode::operator new(size_t)
{
    if (!s_memoryBlockManager)
        Fatal("BoxTreeNode is not installed");
    return s_memoryBlockManager->allocate(false);
}

void BoxTreeNode::operator delete(void *pointer)
{
    if (pointer && s_memoryBlockManager)
        s_memoryBlockManager->free(pointer);
}

BoxTreeNode::BoxTreeNode() : m_box(), m_index(-1), m_userId(-1), m_childA(nullptr), m_childB(nullptr) {}

BoxTreeNode::BoxTreeNode(const AxialBox &box, int userId) : m_box(box), m_index(-1), m_userId(userId), m_childA(nullptr), m_childB(nullptr) {}

BoxTreeNode::BoxTreeNode(BoxTreeNode *childA, BoxTreeNode *childB) : m_box(), m_index(-1), m_userId(-1), m_childA(childA), m_childB(childB)
{
    if (m_childA)
        m_box.add(m_childA->m_box);
    if (m_childB)
        m_box.add(m_childB->m_box);
}

int BoxTreeNode::getNodeCount() const
{
    int count = 1;
    if (m_childA)
        count = m_childA->getNodeCount() + 1;
    if (m_childB)
        count += m_childB->getNodeCount();
    return count;
}

float BoxTreeNode::calcWeight() const
{
    if (!m_childA && !m_childB)
        return 1.0f;
    float weight = 0.0f;
    if (m_childA)
        weight = m_childA->calcWeight();
    if (m_childB)
        weight = static_cast<float>(static_cast<double>(m_childB->calcWeight()) + weight);
    return weight;
}

float BoxTreeNode::calcBalance() const
{
    if (!m_childA && !m_childB)
        return 1.0f;
    if (m_childA && m_childB)
        return f(static_cast<double>(m_childA->calcWeight()) / m_childB->calcWeight());
    return 0.0f;
}

void BoxTreeNode::assignIndices()
{
    int counter = 0;
    assignIndices(counter);
}

void BoxTreeNode::assignIndices(int &counter)
{
    BoxTreeNode *node = this;
    do
    {
        node->m_index = counter;
        ++counter;
        if (node->m_childA)
            node->m_childA->assignIndices(counter);
        node = node->m_childB;
    } while (node);
}

void BoxTreeNode::recursePackInto(BoxTreeNode *&nodeCursor, BoxTreeNode *base) const
{
    const BoxTreeNode *node = this;
    do
    {
        node->packInto(nodeCursor, base);
        ++nodeCursor;
        if (node->m_childA)
            node->m_childA->recursePackInto(nodeCursor, base);
        node = node->m_childB;
    } while (node);
}

void BoxTreeNode::packInto(BoxTreeNode *flatNode, BoxTreeNode *base) const
{
    flatNode->m_box = m_box;
    flatNode->m_index = m_index;
    flatNode->m_childA = m_childA ? base + m_childA->m_index : nullptr;
    flatNode->m_childB = m_childB ? base + m_childB->m_index : nullptr;
    flatNode->m_userId = m_userId;
}

void BoxTreeNode::deleteChildren()
{
    if (m_childA)
        m_childA->deleteChildren();
    if (m_childB)
        m_childB->deleteChildren();
    delete m_childA;
    m_childA = nullptr;
    delete m_childB;
    m_childB = nullptr;
}

// chunk data: max vector, min vector, index, userId, index of A (or -1), index of B (or -1).
// UNIMPLEMENTED: the Iff is read-only.
void BoxTreeNode::write(Iff &, BoxTreeNode *) const
{
    Warning("UNIMPLEMENTED: BoxTreeNode::write: Iff writing is not part of the reconstruction");
}

void BoxTreeNode::read(Iff &iff, BoxTreeNode *base)
{
    const Vector max = CollisionIff::readFloatVector(iff);
    const Vector min = CollisionIff::readFloatVector(iff);
    m_box = AxialBox(min, max);
    m_index = iff.read_int32();
    m_userId = iff.read_int32();
    const int indexA = iff.read_int32();
    const int indexB = iff.read_int32();
    m_childA = (indexA != -1) ? base + indexA : nullptr;
    m_childB = (indexB != -1) ? base + indexB : nullptr;
}

bool BoxTreeNode::findClosest(const Vector &v, float maxDistance, float &outDistance, int &outId) const
{
    const double dist = BoxTree::distanceSquaredPointBox(v, m_box);
    if (static_cast<double>(maxDistance) <= dist)
        return false;
    if (!m_childA && !m_childB)
    {
        outDistance = f(dist);
        outId = m_userId;
        return true;
    }
    float distanceA = SharedMath::REAL_MAX, distanceB = SharedMath::REAL_MAX;
    int idA = -1, idB = -1;
    const bool closerA = m_childA->findClosest(v, maxDistance, distanceA, idA);
    if (closerA)
        maxDistance = distanceA;
    const bool closerB = m_childB->findClosest(v, maxDistance, distanceB, idB);
    if (!closerA && !closerB)
        return false;
    if (distanceA < distanceB)
    {
        outDistance = distanceA;
        outId = idA;
    }
    else
    {
        outDistance = distanceB;
        outId = idB;
    }
    return true;
}

// ======================================================================
// BoxTree

void BoxTree::install()
{
    BoxTreeNode::install();
}

BoxTree::BoxTree() : m_flatNodes(nullptr), m_root(nullptr), m_testCounter(0) {}

BoxTree::~BoxTree()
{
    clear();
}

void BoxTree::clear()
{
    if (m_root && !isFlat())
    {
        m_root->deleteChildren();
        delete m_root;
        m_root = nullptr;
    }
    delete m_flatNodes;
    m_flatNodes = nullptr;
}

void BoxTree::build(const std::vector<AxialBox> &boxes)
{
    if (boxes.empty())
        return;
    std::vector<BoxTreeNode *> nodes(boxes.size(), nullptr);
    for (size_t i = 0; i < boxes.size(); ++i)
        nodes[i] = new BoxTreeNode(boxes[i], static_cast<int>(i));
    while (nodes.size() > 1)
    {
        int a, b;
        findClosestPair(nodes, a, b);
        BoxTreeNode *merged = new BoxTreeNode(nodes[static_cast<size_t>(a)], nodes[static_cast<size_t>(b)]);
        // erase the higher index first (swaps the last element into the hole)
        if (a == b)
            eraseUnordered(nodes, a);
        else if (b < a)
        {
            eraseUnordered(nodes, a);
            eraseUnordered(nodes, b);
        }
        else
        {
            eraseUnordered(nodes, b);
            eraseUnordered(nodes, a);
        }
        nodes.push_back(merged);
    }
    m_root = nodes[0];
    pack();
    m_root->deleteChildren();
    delete m_root;
    m_root = &m_flatNodes->front();
}

void BoxTree::pack()
{
    if (!m_root || m_flatNodes)
        return;
    const int nodeCount = getNodeCount();
    m_flatNodes = new std::vector<BoxTreeNode>(static_cast<size_t>(nodeCount));
    BoxTreeNode *cursor = &m_flatNodes->front();
    m_root->assignIndices();
    m_root->recursePackInto(cursor, &m_flatNodes->front());
}

int BoxTree::getNodeCount() const
{
    if (m_flatNodes)
        return static_cast<int>(m_flatNodes->size());
    if (m_root)
        return m_root->getNodeCount();
    return 0;
}

float BoxTree::calcWeight() const
{
    return m_root ? m_root->calcWeight() : 0.0f;
}

float BoxTree::calcBalance() const
{
    return m_root ? m_root->calcBalance() : 1.0f;
}

// ----------------------------------------------------------------------
// node tests.  The original builds the axis ranges with the half-line helpers and intersects them with
// the NaN-sensitive min/max choices; the result is "the intersection range is not empty".

bool BoxTree::overlapBoxBox(const AxialBox &a, const AxialBox &b)
{
    const Vector &amin = a.getMin(), &amax = a.getMax(), &bmin = b.getMin(), &bmax = b.getMax();
    if (amin.x > bmax.x) return false;
    if (amin.y > bmax.y) return false;
    if (amin.z > bmax.z) return false;
    if (bmin.x > amax.x) return false;
    if (bmin.y > amax.y) return false;
    if (bmin.z > amax.z) return false;
    return true;
}

bool BoxTree::overlapLineBox(const Line3d &line, const AxialBox &box)
{
    const Range r = Intersect3d::IntersectLineABox(line, box);
    return r.getMin() <= r.getMax();
}

bool BoxTree::overlapRayBox(const Ray3d &ray, const AxialBox &box)
{
    const Range r = Intersect3d::IntersectRayABox(ray, box);
    return r.getMin() <= r.getMax();
}

bool BoxTree::overlapSegmentBox(const Segment3d &segment, const AxialBox &box)
{
    const Range r = Intersect3d::IntersectSegABox(segment, box);
    return r.getMin() <= r.getMax();
}

// The closest point of the box and its squared distance: ((dz*dz + dx*dx) + dy*dy), left in an x87 register.  Every
// difference, product and sum is rounded to the precision control (24 bits in the retail client's collision update); the result is that register value
double BoxTree::distanceSquaredPointBox(const Vector &v, const AxialBox &box)
{
    const X87::Rounder q;
    const Vector c = closestPointBox(v, box);
    const X87::Ext dx = q.e(c.x) - v.x, dy = q.e(c.y) - v.y, dz = q.e(c.z) - v.z;
    return ((dz * dz + dx * dx) + dy * dy).v;
}

Vector BoxTree::closestPointBox(const Vector &v, const AxialBox &box)
{
    const Vector &lo = box.getMin();
    const Vector &hi = box.getMax();
    return Vector(clampToSlab(v.x, lo.x, hi.x), clampToSlab(v.y, lo.y, hi.y), clampToSlab(v.z, lo.z, hi.z));
}

// min - amount / amount + max, each stored as a float, then the AxialBox(corner, corner) constructor
AxialBox BoxTree::grow(const AxialBox &box, float amount)
{
    const Vector minV(f(static_cast<double>(box.getMin().x) - amount), f(static_cast<double>(box.getMin().y) - amount), f(static_cast<double>(box.getMin().z) - amount));
    const Vector maxV(f(static_cast<double>(amount) + box.getMax().x), f(static_cast<double>(amount) + box.getMax().y), f(static_cast<double>(amount) + box.getMax().z));
    return AxialBox(maxV, minV);
}

bool BoxTree::testOverlap(const AxialBox &box, std::vector<int> &outIds) const
{
    return testOverlapImpl(m_root, box, [](const AxialBox &s, const AxialBox &b) { return BoxTree::overlapBoxBox(s, b); }, outIds);
}

bool BoxTree::testOverlap(const Line3d &line, std::vector<int> &outIds) const
{
    return testOverlapImpl(m_root, line, [](const Line3d &s, const AxialBox &b) { return BoxTree::overlapLineBox(s, b); }, outIds);
}

bool BoxTree::testOverlap(const Ray3d &ray, std::vector<int> &outIds) const
{
    return testOverlapImpl(m_root, ray, [](const Ray3d &s, const AxialBox &b) { return BoxTree::overlapRayBox(s, b); }, outIds);
}

bool BoxTree::testOverlap(const Segment3d &segment, std::vector<int> &outIds) const
{
    return testOverlapImpl(m_root, segment, [](const Segment3d &s, const AxialBox &b) { return BoxTree::overlapSegmentBox(s, b); }, outIds);
}

bool BoxTree::findClosest(const Vector &v, float maxDistance, float &outDistance, int &outId) const
{
    return m_root->findClosest(v, maxDistance, outDistance, outId);
}

// FORM BTRE > 0000 > NODS(count, nodes...).  UNIMPLEMENTED: the Iff is read-only.
void BoxTree::write(Iff &) const
{
    Warning("UNIMPLEMENTED: BoxTree::write: Iff writing is not part of the reconstruction");
}

void BoxTree::read_0000(Iff &iff)
{
    clear();
    CollisionIff::enterForm(iff, TAG_0000);
    CollisionIff::enterChunk(iff, TAG_NODS);
    const int nodeCount = iff.read_int32();
    m_flatNodes = new std::vector<BoxTreeNode>(static_cast<size_t>(nodeCount));
    BoxTreeNode *base = nodeCount > 0 ? &m_flatNodes->front() : nullptr;
    for (int i = 0; i < nodeCount; ++i)
        (*m_flatNodes)[static_cast<size_t>(i)].read(iff, base);
    CollisionIff::exitChunk(iff);
    CollisionIff::exitForm(iff);
}

void BoxTree::read(Iff &iff)
{
    CollisionIff::enterForm(iff, TAG_BTRE);
    if (iff.getCurrentName() == TAG_0000)
        read_0000(iff);
    else
        Fatal("FloorMesh::Invalid version");
    CollisionIff::exitForm(iff);
    if (m_flatNodes && !m_flatNodes->empty())
        m_root = &m_flatNodes->front();
}
