// ClientBattlefieldMarkerOutlineObject.h -- the circle drawn around a battlefield marker: a marker object per point of the circle and a ribbon through them, lying
// on the terrain.
//
#ifndef SWG_CLIENT_GAME_STRUCTURE_CLIENTBATTLEFIELDMARKEROUTLINEOBJECT_H
#define SWG_CLIENT_GAME_STRUCTURE_CLIENTBATTLEFIELDMARKEROUTLINEOBJECT_H

#include "Object.h"
#include "StructureVisualCommon.h"

class ObjectList;

class ClientBattlefieldMarkerOutlineObject : public Object
{
public:
    static void install();
    static const StructureVisualSettings &getSettings();

    ClientBattlefieldMarkerOutlineObject(int numberOfPoints, float radius);
    virtual ~ClientBattlefieldMarkerOutlineObject();

    void resetBoundary();

    ObjectList *getObjectList() { return m_objectList; }
    Object *getRibbonObject() { return m_ribbonObject; }

private:
    ClientBattlefieldMarkerOutlineObject();
    ClientBattlefieldMarkerOutlineObject(const ClientBattlefieldMarkerOutlineObject &);
    ClientBattlefieldMarkerOutlineObject &operator=(const ClientBattlefieldMarkerOutlineObject &);

    void create(int numberOfPoints, float radius);

    ObjectList *m_objectList;   // +0xa0
    Object *m_ribbonObject;     // +0xa4
};

#endif
