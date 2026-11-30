// BoxTree.h -- bounding box hierarchy built bottom-up over a set of boxes, stored packed in a flat array.
#ifndef SWG_SHARED_COLLISION_BOXTREE_H
#define SWG_SHARED_COLLISION_BOXTREE_H

#include "AxialBox.h"
#include "Shapes3d.h"
#include <cstddef>
#include <vector>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Iff;

class BoxTreeNode
{
public:
    static void install();
    static void remove();
    static void *operator new(size_t size);
    static void operator delete(void *pointer);

    BoxTreeNode();
    BoxTreeNode(const AxialBox &box, int userId);
    BoxTreeNode(BoxTreeNode *childA, BoxTreeNode *childB);

    int getNodeCount() const;
    float calcWeight() const;
    float calcBalance() const;
    void assignIndices();
    void assignIndices(int &counter);
    void recursePackInto(BoxTreeNode *&nodeCursor, BoxTreeNode *base) const;
    void packInto(BoxTreeNode *flatNode, BoxTreeNode *base) const;
    void deleteChildren();
    void read(Iff &iff, BoxTreeNode *base);
    void write(Iff &iff, BoxTreeNode *base) const;    // UNIMPLEMENTED: the Iff is read-only
    bool findClosest(const Vector &v, float maxDistance, float &outDistance, int &outId) const;

    AxialBox m_box;
    int m_index;
    int m_userId;
    BoxTreeNode *m_childA;
    BoxTreeNode *m_childB;
};

SWG_ORIGINAL_LAYOUT(sizeof(BoxTreeNode) == 0x28, "BoxTreeNode is 0x28 bytes (MemoryBlockManager element size)");

class BoxTree
{
public:
    static void install();

    BoxTree();
    ~BoxTree();

    const BoxTreeNode *getRoot() const { return m_root; }

    void build(const std::vector<AxialBox> &boxes);
    int getNodeCount() const;
    float calcWeight() const;
    float calcBalance() const;

    bool testOverlap(const AxialBox &box, std::vector<int> &outIds) const;
    bool testOverlap(const Line3d &line, std::vector<int> &outIds) const;
    bool testOverlap(const Ray3d &ray, std::vector<int> &outIds) const;
    bool testOverlap(const Segment3d &segment, std::vector<int> &outIds) const;
    bool findClosest(const Vector &v, float maxDistance, float &outDistance, int &outId) const;

    void clearTestCounter() { m_testCounter = 0; }
    int getTestCounter() const { return m_testCounter; }

    void write(Iff &iff) const;     // UNIMPLEMENTED: the Iff is read-only
    void read(Iff &iff);

    // the box grown by `amount` on every side
    static AxialBox grow(const AxialBox &box, float amount);

    // box overlap / distance primitives used by the queries (exposed for the tests)
    static bool overlapBoxBox(const AxialBox &a, const AxialBox &b);
    static bool overlapLineBox(const Line3d &line, const AxialBox &box);
    static bool overlapRayBox(const Ray3d &ray, const AxialBox &box);
    static bool overlapSegmentBox(const Segment3d &segment, const AxialBox &box);
    static double distanceSquaredPointBox(const Vector &v, const AxialBox &box);
    // Distance3d::ClosestPointABox.  The one copy; FloorGeometry::Distance3d::ClosestPointABox
    // Distance2PointABox (and through them ShapeTests::closestPointABox) call these
    static Vector closestPointBox(const Vector &v, const AxialBox &box);

protected:
    void clear();
    void read_0000(Iff &iff);
    void pack();
    bool isFlat() const { return m_flatNodes != nullptr; }

    std::vector<BoxTreeNode> *m_flatNodes;
    BoxTreeNode *m_root;
    int m_testCounter;

private:
    BoxTree(const BoxTree &);
    BoxTree &operator=(const BoxTree &);
};

SWG_ORIGINAL_LAYOUT(sizeof(BoxTree) == 0xc, "BoxTree is 0xc bytes (operator new(0xc))");

#endif
