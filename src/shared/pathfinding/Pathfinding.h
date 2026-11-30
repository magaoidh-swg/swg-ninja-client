// Pathfinding.h -- sharedPathfinding glue: the path graph factory / writer / renderer that FloorManager calls for the PGRF form
// (or the legacy PNOD chunk) embedded in a floor mesh.
#ifndef SWG_SHARED_PATHFINDING_PATHFINDING_H
#define SWG_SHARED_PATHFINDING_PATHFINDING_H

class BaseClass;
class DebugShapeRenderer;
class Iff;

class Pathfinding
{
public:
    static void install();
    static void remove() {}
    static BaseClass *graphFactory(Iff &iff);
    static void graphWriter(const BaseClass *graph, Iff &iff);
    static void graphRenderer(const BaseClass *graph, DebugShapeRenderer *renderer);
};

#endif
