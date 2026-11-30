// Footprint.h -- the footprint of a creature / mob: its position in the space of a cell, its radius and the floor contact points it
// stands on.
#ifndef SWG_SHARED_COLLISION_FLOOR_FOOTPRINT_H
#define SWG_SHARED_COLLISION_FLOOR_FOOTPRINT_H

#include "BaseClass.h"
#include "FloorContactShape.h"
#include "FloorLocator.h"
#include "MultiList.h"
#include "Vector.h"
#include "Watcher.h"
#include "../../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class CellProperty;
class Floor;
class Object;
class Transform;

// what Footprint needs from the CollisionProperty it belongs to (parent + 4 is its owner object; the flags are bytes at +0x7a / +0x7b /
// 0x7d of the property; isServerSide is, setIdle, storePosition)
class FootprintParent
{
public:
    virtual ~FootprintParent() {}
    virtual Object &getOwner() = 0;                // CollisionProperty::getOwner
    virtual bool isServerSide() const = 0;
    virtual bool isPlayer() const = 0;             // byte +0x7a
    virtual bool isPlayerControlled() const = 0;   // byte +0x7d
    virtual bool isMount() const = 0;              // byte +0x7b
    virtual void setIdle(bool idle) = 0;
    virtual void storePosition() = 0;
};

// services of other libraries: TerrainObject (getConstInstance, getLogicalHeight)
namespace FootprintExternals
{
    struct Hooks
    {
        Hooks() : hasTerrain(nullptr), getLogicalHeight(nullptr), getLogicalHeightSimple(nullptr) {}
        bool (*hasTerrain)();   // TerrainObject::getConstInstance() != 0; default: no terrain
        // height of the terrain below a world position with the swim depth applied (logical), the real terrain height and the normal
        bool (*getLogicalHeight)(const Vector &position_w, float swimHeight, float &logicalHeight, float &terrainHeight, Vector &normal);
        // the same without the normal
        bool (*getLogicalHeightSimple)(const Vector &position, float swimHeight, float &logicalHeight, float &terrainHeight);
    };
    Hooks &hooks();
    void resetHooks();
}

class Footprint : public BaseClass
{
public:
    Footprint(const Vector &position, float radius, FootprintParent *parent, float swimHeight);
    virtual ~Footprint();

    void detach();                                      // the floor list disconnects
    void reattachContacts();
    void forceReattachContacts();
    void snapContacts();
    void sweepContacts();
    void addContact(const FloorLocator &loc);
    bool syncToContacts();
    bool isOnSolidFloor() const;
    bool isObjectInSync() const;
    void setSwimHeight(float swimHeight);
    bool teleport(const FloorLocator &loc);
    bool isAttached() const;
    void updatePreResolve(float time);                  // the time is not used
    bool testClear() const;
    void shoveAway(float time);                         // the time is not used
    void updatePostResolve(float time);                 // the time is not used
    const FloorLocator *getAnyContact() const;
    const FloorLocator *getSolidContact() const;
    bool snapToCellFloor();
    bool isAttachedTo(const Floor *floor) const;
    bool updateHeights();
    void snapToGround();
    bool isFloating() const { return m_floating; }
    bool snapToObject();
    bool snapObjectToTerrain();
    bool snapObjectToGround();
    void updateOffsets();
    bool attachTo(const Floor *floor, bool fromObject);
    bool isInCell() const;
    int elevatorMove(int nFloors, Transform &outTransform);

    // ---- the part of the footprint that needs the collision world (src/shared/collision/world/FootprintWorld.cpp: the spatial database, the
    //      terrain and the clock live above this library)
    void addToWorld();
    void checkFloating();                               // the floating state machine behind isFloating
    void stopFloatingAndUpdateHeights();                // stopFloating, then updateHeights
    void cellChanged();
    Vector getGroundNormal_w() const;                   // the ground normal rotated from the footprint's cell to the world cell
    const Vector &getAddToWorldPosition() const { return m_addToWorldPos; }   // +0x64 (where the object was when it was added; the floating state returns it there)

    const Vector &getPosition_p() const;
    Vector getPosition_p(const CellProperty *relativeCell) const;
    const Vector &getPosition_w() const { return m_position_w; }
    void setPosition_p(const Vector &position_p);
    void setPosition_w(const Vector &position_w);
    void setPosition(CellProperty *cell, const Vector &position);
    CellProperty *getCell();
    const CellProperty *getCell() const;

    Vector getObjectPosition_p() const;
    Vector getObjectPosition_p(const CellProperty *relativeCell) const;
    void setObjectPosition_p(const Vector &position_p);
    CellProperty *getObjectCell() const;

    Object *getOwner() const;                           // the owner of the collision property
    float getRadius() const;
    void setRadius(float newRadius) { m_radius = newRadius; updateContactRadii(); }
    void updateContactRadii();

    MultiListHandle &getFloorList() { return m_floorList; }
    const MultiListHandle &getFloorList() const { return m_floorList; }

    bool getTerrainHeight(float &outHeight) const { outHeight = m_terrainHeight; return m_hasTerrainHeight; }
    bool getFloorHeight(float &outHeight) const { outHeight = m_floorHeight; return m_hasFloorHeight; }
    bool getGroundHeight(float &outHeight) const { outHeight = m_groundHeight; return m_hasGroundHeight; }
    const Vector &getGroundNormal_p() const { return m_groundNormal; }
    float getSwimHeight() const { return m_swimHeight; }
    void stopFloating() { m_floating = false; }
    void setFloatingTime(int seconds) { m_floatingTime = seconds; }

private:
    Footprint(const Footprint &);
    Footprint &operator=(const Footprint &);

    FootprintParent *m_parent;
    Watcher<Object> m_cellObject;
    Vector m_position_p;
    Vector m_position_w;
    float m_radius;
    MultiListHandle m_floorList;
    float m_swimHeight;
    bool m_hasTerrainHeight;
    bool m_hasFloorHeight;
    bool m_hasGroundHeight;
    float m_terrainHeight;
    float m_floorHeight;
    float m_groundHeight;
    Vector m_groundNormal;
    int m_addToWorldTime;
    Vector m_addToWorldPos;
    bool m_floating;
    int m_floatingTime;
};

SWG_ORIGINAL_LAYOUT(sizeof(Footprint) == 0x78, "Footprint layout recovered");

#endif
