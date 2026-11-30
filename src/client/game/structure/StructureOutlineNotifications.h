// StructureOutlineNotifications.h -- the three ObjectNotifications of the structure outline objects: ClientPathObjectNotification,
// ClientBattlefieldMarkerOutlineObjectNotification and ClientStructureFootprintObjectNotification.
//
#ifndef SWG_CLIENT_GAME_STRUCTURE_STRUCTUREOUTLINENOTIFICATIONS_H
#define SWG_CLIENT_GAME_STRUCTURE_STRUCTUREOUTLINENOTIFICATIONS_H

#include "ObjectNotification.h"

class ObjectList;
class Rectangle2d;

class StructureOutlineNotification : public ObjectNotification
{
public:
    virtual void addToWorld(Object &object) const;
    virtual void removeFromWorld(Object &object) const;
    virtual bool positionChanged(Object &object, bool dueToParentChange, const Vector &oldPosition) const;
    virtual bool positionAndRotationChanged(Object &object, bool dueToParentChange, const Vector &oldPosition) const;

protected:
    StructureOutlineNotification() {}
    virtual ~StructureOutlineNotification() {}

    virtual ObjectList &getObjectList() const = 0;
    virtual void resetBoundary(Object &object) const = 0;   // the private resetBoundary of the original
    static void terrainChangedImpl(const StructureOutlineNotification &notification, const Rectangle2d &extent, int &numberOfTerrainChanged, int &numberOfBoundaryResets);
};

class ClientPathObjectNotification : public StructureOutlineNotification
{
public:
    static void install();
    static ClientPathObjectNotification &getInstance();
    static void terrainChanged(const Rectangle2d &extent);
    static int getNumberOfTerrainChanged();
    static int getNumberOfBoundaryResets();
    static const ObjectList &getListedObjects();

    ClientPathObjectNotification() {}
    virtual ~ClientPathObjectNotification() {}

protected:
    virtual ObjectList &getObjectList() const;
    virtual void resetBoundary(Object &object) const;
};

class ClientBattlefieldMarkerOutlineObjectNotification : public StructureOutlineNotification
{
public:
    static void install();
    static ClientBattlefieldMarkerOutlineObjectNotification &getInstance();
    static void terrainChanged(const Rectangle2d &extent);
    static int getNumberOfTerrainChanged();
    static int getNumberOfBoundaryResets();
    static const ObjectList &getListedObjects();

    ClientBattlefieldMarkerOutlineObjectNotification() {}
    virtual ~ClientBattlefieldMarkerOutlineObjectNotification() {}

protected:
    virtual ObjectList &getObjectList() const;
    virtual void resetBoundary(Object &object) const;
};

class ClientStructureFootprintObjectNotification : public StructureOutlineNotification
{
public:
    static void install();
    static ClientStructureFootprintObjectNotification &getInstance();
    static void terrainChanged(const Rectangle2d &extent);
    static int getNumberOfTerrainChanged();
    static int getNumberOfBoundaryResets();
    static const ObjectList &getListedObjects();

    ClientStructureFootprintObjectNotification() {}
    virtual ~ClientStructureFootprintObjectNotification() {}

protected:
    virtual ObjectList &getObjectList() const;
    virtual void resetBoundary(Object &object) const;
};

#endif
