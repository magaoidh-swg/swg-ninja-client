// Pathfinding.cpp -- see Pathfinding.h.
#include "Pathfinding.h"

#include "FloorManager.h"
#include "Iff.h"
#include "PathSearch.h"
#include "SimplePathGraph.h"
#include "Tag.h"

namespace
{
    const Tag TAG_PGRF = TAG(P, G, R, F);
    const Tag TAG_PNOD = TAG(P, N, O, D);
}

void Pathfinding::install()
{
    FloorManager::setPathGraphFactory(&Pathfinding::graphFactory);
    FloorManager::setPathGraphWriter(&Pathfinding::graphWriter);
    FloorManager::setPathGraphRenderer(&Pathfinding::graphRenderer);
    PathSearch::install();
}

BaseClass *Pathfinding::graphFactory(Iff &iff)
{
    if (iff.getCurrentName() == TAG_PGRF)
    {
        SimplePathGraph *graph = new SimplePathGraph(PGT_None);
        graph->read(iff);
        graph->setPartTags();
        return graph;
    }
    if (iff.getCurrentName() == TAG_PNOD)
    {
        // an old IFF: the path information is not in a PGRF form
        SimplePathGraph *graph = new SimplePathGraph(PGT_None);
        graph->read_old(iff);
        graph->setPartTags();
        return graph;
    }
    return nullptr;
}

void Pathfinding::graphWriter(const BaseClass *graph, Iff &iff)
{
    static_cast<const SimplePathGraph *>(graph)->write(iff);
}

void Pathfinding::graphRenderer(const BaseClass *graph, DebugShapeRenderer *renderer)
{
    static_cast<const PathGraph *>(graph)->drawDebugShapes(renderer);
}
