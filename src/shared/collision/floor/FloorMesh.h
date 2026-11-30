// FloorMesh.h -- a floor mesh (.flr): vertices, FloorTris with neighbour links and edge types, the boundary edge lists and the
// optional path graph; answers the walk / drop / entrance queries of Floor.
#ifndef SWG_SHARED_COLLISION_FLOOR_FLOORMESH_H
#define SWG_SHARED_COLLISION_FLOOR_FLOORMESH_H

#include "BaseClass.h"
#include "CollisionMesh.h"
#include "DataResource.h"
#include "FloorEnums.h"
#include "FloorGeometry.h"
#include "FloorLocator.h"
#include "FloorTri.h"
#include "Tag.h"

#include <string>
#include <utility>
#include <vector>
#include "../../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class Appearance;
class Iff;

typedef std::vector<Vector> VectorVector;
typedef std::vector<int> IntVector;
typedef std::vector<FloorTri> FloorTriVec;

class FloorEdgeId
{
public:
    FloorEdgeId() : triId(-1), edgeId(-1) {}
    FloorEdgeId(int triangle, int edge) : triId(triangle), edgeId(edge) {}
    int triId;
    int edgeId;
};
SWG_ORIGINAL_LAYOUT(sizeof(FloorEdgeId) == 8, "FloorEdgeId is two ints (the edge lists use an 8 byte stride)");

typedef std::vector<FloorEdgeId> FloorEdgeIdVec;
typedef std::vector<FloorLocator> FloorLocatorVec;

class FloorMesh : public CollisionMesh, public DataResource
{
public:
    explicit FloorMesh(const std::string &filename);
    FloorMesh(const VectorVector &vertices, const IntVector &indices);
    virtual ~FloorMesh();

    static void install();                                                // registers TAG_FLOR with the DataResourceList
    static void remove();
    static FloorMesh *create(const std::string &filename);

    // ---- CollisionMesh interface ----
    virtual void calcBounds() const;
    virtual int getVertexCount() const;
    virtual const Vector &getVertex(int whichVertex) const;
    virtual void setVertex(int whichVertex, const Vector &newPoint);
    virtual int getTriCount() const;
    virtual const IndexedTri &getIndexedTri(int whichTri) const;
    virtual void setIndexedTri(int whichTri, const IndexedTri &newTri);
    virtual Triangle3d getTriangle(int whichTri) const;
    virtual void deleteVertex(int whichVertex);
    virtual void deleteVertices(const std::vector<int> &vertIndices);
    virtual void deleteTri(int whichTri);
    virtual void deleteTris(const std::vector<int> &triIndices);
    virtual const Transform &getTransform_o2p() const;
    virtual void clear();

    void clearMarks(int clearMarkValue);
    void setObjectFloor(bool objectFloor) { m_objectFloor = objectFloor; }
    void setAppearance(const Appearance *appearance);

    void addTriangle(const Triangle3d &newTri);
    void addTriangle(int iA, int iB, int iC);
    void build(const VectorVector &verts, const IntVector &indices);

    FloorTri &getFloorTri(int whichTri);
    const FloorTri &getFloorTri(int whichTri) const;
    const FloorEdgeIdVec &getEdgeList(FloorEdgeType edgeType) const;

    BaseClass *getPathGraph() { return m_pathGraph; }
    const BaseClass *getPathGraph() const { return m_pathGraph; }
    void attachPathGraph(BaseClass *newGraph);

    void addCrossableEdges(const IntVector &edgePairs);
    void addRampEdges(const IntVector &edgePairs);
    void addFallthroughTris(const IntVector &triIDs);
    bool flagPortalEdges(const VectorVector &portalVerts, int portalId);
    void clearPortalEdges();

    void write(Iff &iff);                                                 // UNIMPLEMENTED: the reconstruction's Iff is read-only
    void read(Iff &iff);
    void read_0000(Iff &iff);
    void read_0001(Iff &iff);
    void read_0002(Iff &iff);
    void read_0003(Iff &iff);
    void read_0004(Iff &iff);
    void read_0005(Iff &iff);
    void read_0006(Iff &iff);

    void compile();

    // ---- floor queries ----
    bool findFloorTri(const FloorLocator &testLoc, float heightTolerance, bool bAllowJump, FloorLocator &outLoc) const;
    bool findFloorTri(const FloorLocator &testLoc, bool bAllowJump, FloorLocator &outLoc) const;

    PathWalkResult pathWalkPoint(const FloorLocator &startLoc, const Vector &delta, int &outHitTriId, int &outHitEdge, float &outHitTime) const;
    PathWalkResult pathWalkCircle(const FloorLocator &startLoc, const Vector &delta, int ignoreTriId, int ignoreEdge, FloorLocator &result) const;
    PathWalkResult pathWalkCircleGetIds(const FloorLocator &startLoc, const Vector &delta, int ignoreTriId, int ignoreEdge, float &outHitTime,
                                        int &outHitTriId, int &outHitEdge, int &outCenterTriId) const;

    void makeHitResult(const Vector &begin, const Vector &delta, int hitTriId, int hitEdgeId, float hitTime, FloorLocator &result) const;
    void makeHitResult2(const Vector &begin, const Vector &delta, int centerTriId, int hitTriId, int hitEdgeId, float hitTime, FloorLocator &result) const;
    void makeExitResult(const Vector &begin, const Vector &delta, int hitTriId, int hitEdgeId, float hitTime, FloorLocator &result) const;
    void makeSuccessResult(const FloorLocator &loc, FloorLocator &result) const;
    void makeFailureResult(FloorLocator &result) const;

    bool calcHitTime(const Segment3d &moveSeg, int triId, int edgeId, float &outHitTime) const;
    bool attach(FloorLocator &loc) const;

    bool intersectBoundary(const FloorLocator &startLoc, const Vector &delta, bool useRadius, FloorLocatorVec &results) const;
    bool intersectBoundary(const FloorEdgeIdVec *edgeList, const FloorLocator &startLoc, const Vector &delta, bool useRadius, FloorLocatorVec &results) const;
    bool intersectEdge(const FloorLocator &startLoc, const Vector &delta, const FloorEdgeId &id, bool useRadius, bool testFront, FloorLocator &outLoc) const;

    bool findEntrance(const FloorLocator &startLoc, const Vector &delta, bool useRadius, FloorLocator &outLoc) const;
    PathWalkResult findStartingTri(const FloorLocator &startLoc, const Vector &delta, bool useRadius, int &outTriId) const;

    bool findClosestLocation(const FloorLocator &testLoc, FloorLocator &outLoc) const;

    bool dropTest(const FloorLocator &testLoc, FloorLocator &outLoc) const;
    bool dropTest(const FloorLocator &testLoc, float hopHeight, FloorLocator &outLoc) const;
    bool dropTest(const FloorLocator &testLoc, int triId, FloorLocator &outLoc) const;

    bool validate(const FloorLocator &loc) const;

    bool testClear(const FloorLocator &testLoc) const;
    bool testAboveCrossables(const FloorLocator &testLoc) const;
    bool testAboveCrossables(const FloorLocator &testLoc, const Vector &delta) const;
    bool getClosestCollidableEdge(const FloorLocator &testLoc, int &outTriId, int &outEdgeId, float &outDist) const;

    bool testConnectable(const FloorLocator &a, const FloorLocator &b) const;

    void loadFromIff(Iff &file) { load(file); }                                                                                               // 0x1275?? (inline)
    bool getGoodLocation(float radius, Vector &outLoc) const;

    bool canEnterEdge(const FloorLocator &enterLoc) const;
    bool canExitEdge(const FloorLocator &exitLoc, const Vector &delta, bool useRadius) const;
    bool canEnterEdge(const FloorLocator &startLoc, const Vector &delta, const FloorEdgeId &id, bool useRadius) const;
    bool canExitEdge(const FloorLocator &startLoc, const Vector &delta, const FloorEdgeId &id, bool useRadius) const;

    bool getDistanceUncrossable2d(const Vector &position_l, float maxDistance, float &outDistance, FloorEdgeId &outEdgeId) const;

    int getPartCount() const;

    // ---- queries the original keeps on CollisionMesh (FloorLocator results, hence the floor library) ----
    bool intersectClosest(const Line3d &line, FloorLocator &outLoc) const;
    bool intersectClosest(const Ray3d &ray, FloorLocator &outLoc) const;
    bool intersectClosest(const Segment3d &seg, FloorLocator &outLoc) const;
    bool findClosestPair(const Line3d &line, int ignoreId, FloorLocator &outClosestFront, FloorLocator &outClosestBack) const;

    // ---- DataResource interface ----
    void load(Iff &iff);                                                                                                                      // vtable slot of DataResource::load -> read
    Tag getId() const;
    virtual void release() const;

    // flag the way a mesh is used (cell floors vs. object floors): affects the fall height of dropTest / findEntrance
    bool isObjectFloor() const { return m_objectFloor; }

    // SimpleExtent of the bounds, rebuilt by calcBounds
    const Appearance *getAppearance() const { return m_appearance; }

    // the lazily built list of boundary edges (also rebuilt after load for versions before 5)
    void buildBoundaryEdgeList();

protected:
    virtual void finalizeData();

    void sweep();
    void link();
    void flagCrossableEdges();
    void assignIndices();
    void setPartTags();
    void calcHeightFuncs();
    int getTriMarkValue() const;

    typedef std::pair<int, int> EdgeId;
    typedef std::vector<EdgeId> EdgeIdVec;

    void findAdjacentBoundaryEdges(const VectorVector &polyVerts, EdgeIdVec &outIds) const;
    static bool matchSegmentToPoly(const Vector &a, const Vector &b, const VectorVector &polyVerts);

private:
    FloorMesh(const FloorMesh &);
    FloorMesh &operator=(const FloorMesh &);

    VectorVector *m_vertices;
    FloorTriVec *m_floorTris;
    FloorEdgeIdVec *m_crossableEdges;
    FloorEdgeIdVec *m_uncrossableEdges;
    FloorEdgeIdVec *m_wallBaseEdges;
    FloorEdgeIdVec *m_wallTopEdges;
    BaseClass *m_pathGraph;
    const Appearance *m_appearance;
    mutable int m_triMarkCounter;
    mutable bool m_objectFloor;
};

#endif
