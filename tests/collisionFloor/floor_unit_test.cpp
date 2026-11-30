// floor_unit_test -- behaviour of the floor / path graph code on hand made inputs (no external files).
//
// The expected values are derived by hand from the semantics of the original (documented per case), not computed by the code under test.
#include "ConfigSharedCollision.h"
#include "Fatal.h"
#include "FloorGeometry.h"
#include "FloorLocator.h"
#include "FloorManager.h"
#include "FloorMesh.h"
#include "MultiList.h"
#include "PathSearch.h"
#include "PerThreadData.h"
#include "SimpleExtent.h"
#include "SimplePathGraph.h"

#include <cmath>
#include <cstdio>

namespace
{
    int g_failures = 0, g_checks = 0;

#define CHECK(cond)                                                                                  \
    do                                                                                               \
    {                                                                                                \
        ++g_checks;                                                                                  \
        if (!(cond))                                                                                 \
        {                                                                                            \
            ++g_failures;                                                                            \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                              \
        }                                                                                            \
    } while (0)

    // exposes the protected height function pass (the file readers run it after loading; the builders leave it to the writer path)
    struct TestMesh : FloorMesh
    {
        TestMesh(const VectorVector &v, const IntVector &i) : FloorMesh(v, i) {}
        void flipNormals()
        {
            for (int k = 0; k < getTriCount(); ++k)
            {
                const Vector n = getFloorTri(k).getNormal();
                getFloorTri(k).setNormal(Vector(-n.x, -n.y, -n.z));
            }
        }
        using FloorMesh::calcHeightFuncs;
    };

    // a 10 x 10 square floor at height 1 made of two triangles, facing up: (0,1,0) (10,1,0) (10,1,10) (0,1,10)
    TestMesh *makeSquare()
    {
        VectorVector verts;
        verts.push_back(Vector(0.0f, 1.0f, 0.0f));
        verts.push_back(Vector(10.0f, 1.0f, 0.0f));
        verts.push_back(Vector(10.0f, 1.0f, 10.0f));
        verts.push_back(Vector(0.0f, 1.0f, 10.0f));
        IntVector idx;
        // the collision triangle normal is (B - A) x (C - A): this winding faces up.  The builder computes the FloorTri normal as
        // (C - A) x (B - A) (upside down, which is why the readers of versions below 7 negate it), so the test does the same below
        idx.push_back(0); idx.push_back(2); idx.push_back(1);
        idx.push_back(0); idx.push_back(3); idx.push_back(2);
        TestMesh *mesh = new TestMesh(verts, idx);
        return mesh;
    }

    void testMultiList()
    {
        // two handles of different colours connected by one node: iterating the red handle yields the blue handle's object
        BaseClass redObject, blueObject;
        MultiListHandle red(&redObject, 0);
        MultiListHandle blue(&blueObject, 1);
        CHECK(red.isEmpty() && !red.isConnected());
        red.connectTo(blue, nullptr);
        CHECK(red.isConnected() && blue.isConnected());
        CHECK(red.find(blue) != nullptr);
        CHECK(blue.find(red) == red.find(blue));
        MultiListIterator<BaseClass> it(red);
        CHECK(*it == &blueObject);
        ++it;
        CHECK(!static_cast<bool>(it));
        CHECK(red.disconnect(blue));
        CHECK(red.isEmpty() && blue.isEmpty());
        CHECK(!red.disconnect(blue));
    }

    void testPathSearch()
    {
        // a line of 4 nodes 0-1-2-3 (cell graph, x spacing 5) plus a shortcut node 4 between 0 and 3
        SimplePathGraph::NodeList *nodes = new SimplePathGraph::NodeList();
        for (int i = 0; i < 5; ++i)
        {
            PathNode n(Vector(i < 4 ? 5.0f * static_cast<float>(i) : 7.0f, 0.0f, i < 4 ? 0.0f : 20.0f));
            n.setType(PNT_CellWaypoint);
            nodes->push_back(n);
        }
        SimplePathGraph::EdgeList *edges = new SimplePathGraph::EdgeList();
        const int pairs[][2] = {{0, 1}, {1, 2}, {2, 3}, {0, 4}, {4, 3}};
        for (int i = 0; i < 5; ++i)
        {
            edges->push_back(PathEdge(pairs[i][0], pairs[i][1]));
            edges->push_back(PathEdge(pairs[i][1], pairs[i][0]));
        }
        SimplePathGraph graph(nodes, edges, PGT_Cell);
        CHECK(graph.getNodeCount() == 5);
        CHECK(graph.getEdgeCount(0) == 2 && graph.getEdgeCount(1) == 2 && graph.getEdgeCount(4) == 2);
        // the edges of node 0 are sorted: (0,1) then (0,4)
        CHECK(graph.getEdge(0, 0)->getIndexB() == 1 && graph.getEdge(0, 1)->getIndexB() == 4);
        graph.setPartTags();
        CHECK(graph.getPartCount() == 1);
        CHECK(graph.findNearestNode(Vector(14.0f, 3.0f, 0.5f)) == 3);
        CHECK(graph.findNearestNode(PNT_CellWaypoint, Vector(7.0f, 0.0f, 19.0f)) == 4);

        PathSearch search;
        // 0 -> 3 over the line costs 15, over the shortcut sqrt(7^2+20^2) + sqrt(8^2+20^2) = 21.19 + 21.54: the line wins
        CHECK(search.search(&graph, 0, 3));
        const std::vector<int> &path = search.getPath();
        CHECK(path.size() == 4 && path[0] == 0 && path[1] == 1 && path[2] == 2 && path[3] == 3);
        // multiple goals: the nearer goal (node 1) is reached first
        std::vector<int> goals;
        goals.push_back(3);
        goals.push_back(1);
        CHECK(search.search(&graph, 0, goals));
        CHECK(search.getPath().size() == 2 && search.getPath()[1] == 1);
        // a start node that does not exist fails
        CHECK(!search.search(&graph, 99, 3));
        // the marks are clean afterwards
        CHECK(graph.getNode(2)->getMark(3) == -1);
    }

    void testFloorMesh()
    {
        std::printf("A\n");
        TestMesh *mesh = makeSquare();
        std::printf("B\n");
        CHECK(mesh->getTriCount() == 2 && mesh->getVertexCount() == 4);
        CHECK(mesh->getFloorTri(0).getNormal().y < -0.99f);   // the builder's upside down normal
        mesh->flipNormals();                                  // what FloorMesh::read does for versions below 7
        CHECK(mesh->getFloorTri(0).getNormal().y > 0.99f);

        // link the triangles through compile(): tri 0 (0,2,1) and tri 1 (0,3,2) share the diagonal 0-2
        mesh->compile();
        mesh->calcHeightFuncs();
        std::printf("C\n");
        const FloorTri &t0 = mesh->getFloorTri(0);
        const FloorTri &t1 = mesh->getFloorTri(1);
        int sharedEdge0 = -1, sharedEdge1 = -1;
        for (int e = 0; e < 3; ++e)
        {
            if (t0.getNeighborIndex(e) == 1) sharedEdge0 = e;
            if (t1.getNeighborIndex(e) == 0) sharedEdge1 = e;
        }
        CHECK(sharedEdge0 != -1 && sharedEdge1 != -1);
        CHECK(t0.getEdgeType(sharedEdge0) == FET_Crossable);
        // the four outer edges are uncrossable boundary edges
        CHECK(mesh->getEdgeList(FET_Uncrossable).size() == 4);
        CHECK(mesh->getEdgeList(FET_Crossable).empty());
        // bounds: the vertex bounds grown by 2 above and 1 below
        const AxialBox box = mesh->getBoundingABox();
        CHECK(box.getMin().y == 0.0f && box.getMax().y == 3.0f && box.getMax().x == 10.0f);

        std::printf("D\n");
        // height functions: a flat floor at y = 1
        CHECK(std::fabs(mesh->getFloorTri(0).getHeightAt(3.0f, 4.0f) - 1.0) < 1e-6);

        std::printf("E\n");
        // dropTest from above hits the floor 0.5 below the point; below the floor by less than the hop height snaps up
        FloorLocator start(static_cast<const CollisionSurface *>(mesh), Vector(3.0f, 1.5f, 2.0f));
        FloorLocator hit;
        CHECK(mesh->dropTest(start, hit));
        CHECK(hit.isAttached());
        CHECK(std::fabs(hit.getPosition_l().y - 1.0f) < 1e-5f && std::fabs(hit.getOffset() - 0.5f) < 1e-5f);
        FloorLocator below(static_cast<const CollisionSurface *>(mesh), Vector(3.0f, 0.9f, 2.0f));
        CHECK(mesh->dropTest(below, hit));                       // 0.1 below: within the 0.3 hop height
        FloorLocator wayBelow(static_cast<const CollisionSurface *>(mesh), Vector(3.0f, 0.2f, 2.0f));
        CHECK(!mesh->dropTest(wayBelow, hit));                   // 0.8 below: too far for a hop
        FloorLocator outside(static_cast<const CollisionSurface *>(mesh), Vector(30.0f, 1.5f, 2.0f));
        CHECK(!mesh->dropTest(outside, hit));                    // outside the bounds

        // findFloorTri without jumps accepts a point above the floor only
        CHECK(mesh->findFloorTri(start, false, hit));
        FloorLocator tooLow(static_cast<const CollisionSurface *>(mesh), Vector(3.0f, 0.2f, 2.0f));
        CHECK(!mesh->findFloorTri(tooLow, false, hit));
        CHECK(mesh->findFloorTri(tooLow, true, hit));            // allowing jumps takes any triangle above the point

        // pathWalkPoint inside the floor: from (2,1,1) by (4,0,2) stays on the floor
        FloorLocator onFloor;
        CHECK(mesh->dropTest(FloorLocator(static_cast<const CollisionSurface *>(mesh), Vector(2.0f, 1.2f, 1.0f)), onFloor));
        int hitTri = -1, hitEdge = -1;
        float hitTime = 0.0f;
        CHECK(mesh->pathWalkPoint(onFloor, Vector(4.0f, 0.0f, 2.0f), hitTri, hitEdge, hitTime) == PWR_WalkOk);
        // walking off the south edge z = 0 hits the uncrossable boundary edge
        CHECK(mesh->pathWalkPoint(onFloor, Vector(0.0f, 0.0f, -3.0f), hitTri, hitEdge, hitTime) == PWR_HitEdge);
        CHECK(hitTri != -1 && hitEdge != -1 && std::fabs(hitTime - 1.0f / 3.0f) < 1e-5f);

        // a circle of radius 0.5 walking south stops 0.5 before the edge: the center edge hit time is 1/3, the circle hit earlier
        onFloor.setRadius(0.5f);
        FloorLocator result;
        const PathWalkResult circle = mesh->pathWalkCircle(onFloor, Vector(0.0f, 0.0f, -3.0f), -1, -1, result);
        CHECK(circle == PWR_HitEdge);
        CHECK(std::fabs(result.getTime() - 1.0f / 6.0f) < 1e-4f);    // (1 - 0.5) / 3

        // testClear: a circle at the middle is clear, one touching the boundary edge is not
        FloorLocator middle, edge;
        CHECK(mesh->dropTest(FloorLocator(static_cast<const CollisionSurface *>(mesh), Vector(5.0f, 1.2f, 5.0f)), middle));
        middle.setRadius(0.5f);
        CHECK(mesh->testClear(middle));
        CHECK(mesh->dropTest(FloorLocator(static_cast<const CollisionSurface *>(mesh), Vector(5.0f, 1.2f, 0.2f)), edge));
        edge.setRadius(0.5f);
        CHECK(!mesh->testClear(edge));

        delete mesh;
    }

    void testGeometry()
    {
        using namespace FloorGeometry;
        // closest point on a segment (2d): the perpendicular foot clamped to the ends
        const Segment3d seg(Vector(0.0f, 0.0f, 0.0f), Vector(10.0f, 5.0f, 0.0f));
        const Vector foot = Distance2d::ClosestPointSeg(Vector(4.0f, 0.0f, 3.0f), seg);
        CHECK(std::fabs(foot.x - 4.0f) < 1e-6f && std::fabs(foot.y - 2.0f) < 1e-6f && foot.z == 0.0f);
        const Vector clamped = Distance2d::ClosestPointSeg(Vector(-5.0f, 0.0f, 1.0f), seg);
        CHECK(clamped.x == 0.0f && clamped.z == 0.0f);
        CHECK(std::fabs(Distance2d::DistancePointSeg(Vector(4.0f, 0.0f, 3.0f), seg) - 3.0) < 1e-12);
        // circle versus segment: a unit circle moving toward the segment along +z from z = -3 touches it after 2
        const Circle circle(Vector(5.0f, 0.0f, -3.0f), 1.0f);
        const Segment3d wall(Vector(0.0f, 0.0f, 0.0f), Vector(10.0f, 0.0f, 0.0f));
        const Range range = Intersect2d::IntersectCircleSeg(circle, Vector(0.0f, 0.0f, 1.0f), wall);
        CHECK(!range.isEmpty() && std::fabs(range.getMin() - 2.0f) < 1e-5f && std::fabs(range.getMax() - 4.0f) < 1e-5f);
        // point in triangle (x-z plane, the triangle is wound so the interior is on the inside side of every edge)
        const Triangle3d tri(Vector(0.0f, 0.0f, 0.0f), Vector(0.0f, 0.0f, 4.0f), Vector(4.0f, 0.0f, 0.0f));
        CHECK(Overlap2d::TestPointTri(Vector(1.0f, 0.0f, 1.0f), tri) != Overlap2d::TestPointTri(Vector(-1.0f, 0.0f, 1.0f), tri));
    }
}

int realMain();
int main()
{
    try
    {
        return realMain();
    }
    catch (const std::exception &e)
    {
        std::printf("EXCEPTION: %s\n", e.what());
        return 3;
    }
}

int realMain()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    PerThreadData::install();
    FoundationDebug::setThrowOnFatal(true);
    SimpleExtent::install();
    std::printf("multilist\n");
    testMultiList();
    std::printf("pathsearch\n");
    testPathSearch();
    std::printf("geometry\n");
    testGeometry();
    std::printf("floormesh\n");
    testFloorMesh();
    std::printf("%s: %d checks, %d failures\n", g_failures ? "FAILED" : "PASSED", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
