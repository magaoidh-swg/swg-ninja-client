// w64b_04_pathsearch_unit_test.cpp -- PathSearch on generated graphs against an independent shortest-path reference.
//
// The search nodes live in the int node marks on x86 and in a side table on x64; whichever store, the search must
// (1) return a path whose cost is within [1, 3] x the Dijkstra optimum (the original's heuristic is 3 x the distance, a weighted A*), (2) start and end on the
// requested nodes along existing edges, (3) leave every node mark at -1 afterwards, (4) repeat itself exactly over hundreds of searches (a leaking or
// stale side table would show up as a changed path or a left-over mark), on grid graphs of cell type with random link subsets.
#include "Fatal.h"
#include "PathEdge.h"
#include "PathGraph.h"
#include "PathNode.h"
#include "PathSearch.h"
#include "PerThreadData.h"
#include "SimplePathGraph.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <queue>
#include <set>
#include <vector>

namespace
{
    int g_failures = 0;
#define CHECK(c) do { if (!(c)) { ++g_failures; if (g_failures <= 25) std::printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

    uint32_t s_state = 12345u;
    uint32_t rnd() { s_state = s_state * 1664525u + 1013904223u; return s_state >> 8; }

    double dist(const PathNode *a, const PathNode *b)
    {
        const double dx = static_cast<double>(a->getPosition_p().x) - static_cast<double>(b->getPosition_p().x);
        const double dz = static_cast<double>(a->getPosition_p().z) - static_cast<double>(b->getPosition_p().z);
        return std::sqrt(dx * dx + dz * dz);
    }

    double dijkstra(const SimplePathGraph &graph, int from, const std::set<int> &goals, bool &reached)
    {
        const int n = graph.getNodeCount();
        std::vector<double> d(static_cast<size_t>(n), 1e30);
        typedef std::pair<double, int> Item;
        std::priority_queue<Item, std::vector<Item>, std::greater<Item>> q;
        d[static_cast<size_t>(from)] = 0;
        q.push(Item(0, from));
        while (!q.empty())
        {
            const Item it = q.top();
            q.pop();
            if (it.first > d[static_cast<size_t>(it.second)])
                continue;
            if (goals.count(it.second))
            {
                reached = true;
                return it.first;
            }
            for (int e = 0; e < graph.getEdgeCount(it.second); ++e)
            {
                const int to = graph.getEdge(it.second, e)->getIndexB();
                const double nd = it.first + dist(graph.getNode(it.second), graph.getNode(to));
                if (nd < d[static_cast<size_t>(to)])
                {
                    d[static_cast<size_t>(to)] = nd;
                    q.push(Item(nd, to));
                }
            }
        }
        reached = false;
        return 0;
    }

    bool hasEdge(const SimplePathGraph &graph, int a, int b)
    {
        for (int e = 0; e < graph.getEdgeCount(a); ++e)
            if (graph.getEdge(a, e)->getIndexB() == b)
                return true;
        return false;
    }

    void run(int width, int height, int dropPercent, int searches, std::vector<int> *digest)
    {
        SimplePathGraph::NodeList *nodes = new SimplePathGraph::NodeList();
        for (int z = 0; z < height; ++z)
            for (int x = 0; x < width; ++x)
            {
                PathNode n(Vector(4.0f * static_cast<float>(x) + static_cast<float>(rnd() % 100) * 0.01f, 0.0f,
                                  4.0f * static_cast<float>(z) + static_cast<float>(rnd() % 100) * 0.01f));
                n.setType(PNT_CellWaypoint);
                nodes->push_back(n);
            }
        SimplePathGraph::EdgeList *edges = new SimplePathGraph::EdgeList();
        for (int z = 0; z < height; ++z)
            for (int x = 0; x < width; ++x)
            {
                const int me = z * width + x;
                const int neighbours[2] = {x + 1 < width ? me + 1 : -1, z + 1 < height ? me + width : -1};
                for (const int other : neighbours)
                    if (other >= 0 && static_cast<int>(rnd() % 100) >= dropPercent)
                    {
                        edges->push_back(PathEdge(me, other));
                        edges->push_back(PathEdge(other, me));
                    }
            }
        SimplePathGraph graph(nodes, edges, PGT_Cell);
        PathSearch search;
        const int n = graph.getNodeCount();
        for (int s = 0; s < searches; ++s)
        {
            const int a = static_cast<int>(rnd() % static_cast<uint32_t>(n));
            std::vector<int> goals;
            const int goalCount = (s % 3 == 2) ? 1 + static_cast<int>(rnd() % 3) : 1;
            for (int k = 0; k < goalCount; ++k)
                goals.push_back(static_cast<int>(rnd() % static_cast<uint32_t>(n)));
            const bool found = goalCount == 1 ? search.search(&graph, a, goals[0]) : search.search(&graph, a, goals);
            bool reached = false;
            const double best = dijkstra(graph, a, std::set<int>(goals.begin(), goals.end()), reached);
            CHECK(found == reached);
            if (found)
            {
                const PathSearch::IndexList &path = search.getPath();
                CHECK(!path.empty() && path.front() == a);
                bool goalEnd = false;
                for (const int goal : goals)
                    goalEnd = goalEnd || path.back() == goal;
                CHECK(goalEnd);
                double cost = 0;
                for (size_t i = 1; i < path.size(); ++i)
                {
                    CHECK(hasEdge(graph, path[i - 1], path[i]));
                    cost += dist(graph.getNode(path[i - 1]), graph.getNode(path[i]));
                }
                // the original's heuristic is 3 x the straight distance: a weighted A*, so the path is no better than the optimum and no
                // worse than 3 x the optimum
                CHECK(cost >= best - 1e-3 * (1.0 + best) && cost <= 3.0 * best + 1e-3 * (1.0 + best));
                if (digest)
                    for (const int index : path)
                        digest->push_back(index);
            }
            else if (digest)
                digest->push_back(-1);
            for (int i = 0; i < n; ++i)
                if (graph.getNode(i)->getMark(3) != -1)
                {
                    CHECK(false);
                    break;
                }
        }
    }
}

int main()
{
    PerThreadData::install();
    FoundationDebug::setThrowOnFatal(true);
    PathSearch::install();
    run(12, 9, 0, 300, nullptr);
    run(30, 30, 25, 400, nullptr);
    run(8, 40, 45, 400, nullptr);
    // the same graph and seed twice: the paths are equal (no state survives a search)
    std::vector<int> first, second;
    s_state = 777u;
    run(20, 20, 20, 300, &first);
    s_state = 777u;
    run(20, 20, 20, 300, &second);
    CHECK(first == second && !first.empty());
    std::printf("w64b_04_pathsearch_unit_test: %s (%d failures)\n", g_failures ? "FAILED" : "PASSED", g_failures);
    return g_failures ? 1 : 0;
}
