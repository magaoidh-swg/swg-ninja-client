// PathSearch.h -- A* search over a PathGraph.
#ifndef SWG_SHARED_PATHFINDING_PATHSEARCH_H
#define SWG_SHARED_PATHFINDING_PATHSEARCH_H

#include <cstddef>
#include <vector>

class PathGraph;
class PathNode;
class PathSearchNode;
class PathSearchQueue;

typedef std::vector<int> PathIndexList;

class PathSearch
{
public:
    typedef std::vector<int> IndexList;
    typedef std::vector<const PathNode *> NodeList;

    PathSearch();
    ~PathSearch();

    static void install();

    bool search(const PathGraph *graph, int startIndex, int goalIndex);
    bool search(const PathGraph *graph, int startIndex, const IndexList &goalIndices);
    const IndexList &getPath() const { return *m_path; }

    // search time accumulated by both search entry points ("Path search time", milliseconds of the original timer)
    static float getSearchTime();

protected:
    PathSearchNode *search();
    double costBetween(const PathNode *A, const PathNode *B) const;   // extended precision result
    double calcHeuristic(const PathNode *A) const;
    double calcHeuristic(const PathNode *A, const PathNode *goal) const;
    void cleanup();
    bool buildPath(PathSearchNode *endNode);
    bool atGoal(PathSearchNode *endNode) const;

    friend class PathSearchNode;

    const PathGraph *m_graph;
    const PathNode *m_start;
    const PathNode *m_goal;
    bool m_multiGoal;
    NodeList *m_goals;
    PathSearchQueue *m_queue;
    IndexList *m_path;
    NodeList *m_visitedNodes;

private:
    PathSearch(const PathSearch &);
    PathSearch &operator=(const PathSearch &);
};

#endif
