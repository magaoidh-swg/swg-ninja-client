// ClientPathObject.h -- the guide path the client draws to a destination: one arrow object per path point (turned toward the next point), a marker at the last
// point and a ribbon through all points, lying on the terrain.
//
#ifndef SWG_CLIENT_GAME_STRUCTURE_CLIENTPATHOBJECT_H
#define SWG_CLIENT_GAME_STRUCTURE_CLIENTPATHOBJECT_H

#include "Object.h"
#include "StructureVisualCommon.h"

#include <vector>

class ObjectList;

class ClientPathObject : public Object
{
public:
    static void install();   // ClientPathObject::install (InstallTimer) + the data file
    static const StructureVisualSettings &getSettings();

    explicit ClientPathObject(const std::vector<Vector> &pointList);
    virtual ~ClientPathObject();

    void resetBoundary();   // the nodes and the ribbon follow the terrain

    ObjectList *getObjectList() { return m_objectList; }
    Object *getRibbonObject() { return m_ribbonObject; }

private:
    ClientPathObject();
    ClientPathObject(const ClientPathObject &);
    ClientPathObject &operator=(const ClientPathObject &);

    void create(const std::vector<Vector> &pointList);

    ObjectList *m_objectList;   // +0xa0
    Object *m_ribbonObject;     // +0xa4
};

#endif
