// ClientStructureFootprintObject.h -- the outline of a structure footprint drawn on the terrain (a beacon object at every corner point and a ribbon through the
// outline) while a structure is being placed or has a footprint outline template flag.
//
#ifndef SWG_CLIENT_GAME_STRUCTURE_CLIENTSTRUCTUREFOOTPRINTOBJECT_H
#define SWG_CLIENT_GAME_STRUCTURE_CLIENTSTRUCTUREFOOTPRINTOBJECT_H

#include "Object.h"
#include "StructureVisualCommon.h"

#include <vector>

class ObjectList;
class StructureFootprint;

class ClientStructureFootprintObject : public Object
{
public:
    // an outline edge in whole meters
    struct Edge
    {
        int x0, z0, x1, z1;
        bool operator==(const Edge &r) const { return x0 == r.x0 && z0 == r.z0 && x1 == r.x1 && z1 == r.z1; }
    };

    static void install();
    static const StructureVisualSettings &getSettings();

    explicit ClientStructureFootprintObject(const StructureFootprint *structureFootprint);
    virtual ~ClientStructureFootprintObject();

    void resetBoundary();

    // the edge geometry, exposed for the tests
    static void addBorderEdges(std::vector<Edge> &edges, const StructureFootprint &footprint, int x, int z, float chunkWidth);
    static void addEdge(std::vector<Edge> &edges, const Edge &edge);
    static void chainEdges(std::vector<Edge> &edges, std::vector<Vector> &points);                                              // consumes the edges
    static void getOutlinePoints(const StructureFootprint &footprint, float chunkWidth, std::vector<Vector> &points);          // the first half

    ObjectList *getObjectList() { return m_objectList; }
    Object *getRibbonObject() { return m_ribbonObject; }

private:
    ClientStructureFootprintObject();
    ClientStructureFootprintObject(const ClientStructureFootprintObject &);
    ClientStructureFootprintObject &operator=(const ClientStructureFootprintObject &);

    void create(const StructureFootprint &structureFootprint);

    ObjectList *m_objectList;   // +0xa0
    Object *m_ribbonObject;     // +0xa4
};

#endif
