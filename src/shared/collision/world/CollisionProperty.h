// CollisionProperty.h -- the property that gives an Object a place in the collision world: its collision extents, its floor (buildings) or footprint (creatures),
// its flags and the position it had last frame.
//
#ifndef SWG_SHARED_COLLISION_WORLD_COLLISIONPROPERTY_H
#define SWG_SHARED_COLLISION_WORLD_COLLISIONPROPERTY_H

#include "Capsule.h"
#include "CollisionFlagSet.h"
#include "Footprint.h"
#include "Property.h"
#include "Sphere.h"
#include "Transform.h"
#include "Vector.h"
#include "Watcher.h"

class BaseExtent;
class CellProperty;
class Floor;
class SharedObjectTemplate;
class SpatialSubdivisionHandle;

class CollisionProperty : public Property, public FootprintParent
{
public:
    // SpatialDatabase::Query values that initFromTemplate stores at +0x100 (SpatialDatabase.h defines the full enum)
    enum StorageType
    {
        ST_None = 0,
        ST_Static = 1,
        ST_Dynamic = 2
    };

    static PropertyId getClassPropertyId();
    static CollisionProperty *getActiveHead();
    static CollisionProperty *getIdleHead();

    explicit CollisionProperty(Object &owner);
    CollisionProperty(Object &owner, SharedObjectTemplate const *objectTemplate);
    virtual ~CollisionProperty();

    void initFromTemplate(SharedObjectTemplate const *objectTemplate);
    void initFloor();

    // ---- the collision world ------------------------------------------------------------------------------------------------------
    void addToCollisionWorld();
    void removeFromCollisionWorld();
    bool isInCollisionWorld() const;
    void setDisableCollisionWorldAddRemove(bool disable);
    bool getDisableCollisionWorldAddRemove() const;
    SpatialSubdivisionHandle *getSpatialSubdivisionHandle();
    void setSpatialSubdivisionHandle(SpatialSubdivisionHandle *newHandle);
    int getSpatialDatabaseStorageType() const { return m_spatialDatabaseStorageType; }   // +0x100

    // ---- transforms and cells --------------------------------------------------------------------------------------------------
    Transform const &getTransform_o2p() const;
    Transform getTransform_o2c() const;
    CellProperty *getCell();
    CellProperty const *getCell() const;
    Vector getLastPos_p() const;
    Vector getLastPos_w() const;
    Transform const &getLastTransform_p() const;
    Transform const &getLastTransform_w() const;
    CellProperty *getLastCell();
    CellProperty const *getLastCell() const;
    void setLastPos(CellProperty *cell, Transform const &transform_p);

    Floor *getFloor() { return m_floor; }
    Floor const *getFloor() const { return m_floor; }
    Footprint *getFootprint() { return m_footprint; }
    Footprint const *getFootprint() const { return m_footprint; }

    // ---- extents -------------------------------------------------------------------------------------------------------------------
    bool getExtentsDirty() const { return m_extentsDirty; }
    void setExtentsDirty(bool dirty) const { m_extentsDirty = dirty; }
    BaseExtent const *getExtent_l() const;
    BaseExtent const *getExtent_p() const;
    Sphere const &getBoundingSphere_l() const;
    Sphere const &getBoundingSphere_w() const;
    Capsule getQueryCapsule_w() const;
    float getCollisionRadius() const;
    float getCollisionHeight() const;                                             // 1.0 for mounts; the template's step height otherwise
    void attachSourceExtent(BaseExtent *newSourceExtent) const;
    void updateExtents() const;
    void cellChanged();
    float getScale() const { return m_scale; }
    bool getDistance(Vector const &point_w, float maxDistance, float &outDistance) const;

    // ---- flags ------------------------------------------------------------------------------------------------------------------------
    void setMobile(bool mobile) { m_mobile = mobile; }
    void setFlora(bool flora) { m_flora = flora; }
    void setPlayer(bool player) { m_player = player; }
    void setMount(bool mount);
    void setShip(bool ship);
    void setPlayerControlled(bool playerControlled) { m_playerControlled = playerControlled; }
    void setCollidable(bool collidable) { m_collidable = collidable; }
    void setServerSide(bool serverSide);
    void setInCombat(bool inCombat) { m_inCombat = inCombat; }
    bool isMobile() const { return m_mobile; }
    bool isFlora() const { return m_flora; }
    bool isShip() const { return m_ship; }
    bool isCollidable() const { return m_collidable; }
    bool isInCombat() const { return m_inCombat; }
    CollisionFlagSet const &getCollisionFlags() const { return m_collisionFlags; }

    // ---- idle handling ---------------------------------------------------------------------------------------------------------
    bool isIdle() const { return m_idle; }
    void updateIdle();
    void attachList(CollisionProperty *&head);
    void detachList();
    CollisionProperty *getPrev() { return m_prev; }
    CollisionProperty *getNext() { return m_next; }

    // ---- interaction virtuals --------------------------------------------------------------------------------------------------
    virtual bool canCollideWith(CollisionProperty const *otherCollision) const;
    virtual bool blocksInteraction(unsigned interactionMask) const;
    virtual bool blocksMovement(unsigned materialMask) const;
    virtual void objectWarped();
    virtual void hit(CollisionProperty *staticCollider);
    virtual void hitBy(CollisionProperty *dynamicCollider);

    int elevatorMove(int nFloors, Transform &outTransform);

    // ---- FootprintParent (the callbacks the floor library's Footprint uses) ------------------------------------------------------
    virtual Object &getOwner();
    const Object &getOwner() const { return Property::getOwner(); }
    virtual bool isServerSide() const;
    virtual bool isPlayer() const { return m_player; }                            // +0x7a
    virtual bool isPlayerControlled() const { return m_playerControlled; }        // +0x7d
    virtual bool isMount() const { return m_mount; }                              // +0x7b
    virtual void setIdle(bool idle);
    virtual void storePosition();

    // test support
    static const unsigned kSignature = 0x12345678u;
    unsigned getSignature() const { return m_signature; }
    int getIdleCounter() const { return m_idleCounter; }
    void setIdleCounter(int counter) { m_idleCounter = counter; }
    float getStepHeight() const { return m_stepHeight; }
    float getDefaultRadius() const { return m_defaultRadius; }
    float getOffsetX() const { return m_offsetX; }
    float getOffsetZ() const { return m_offsetZ; }
    float getCollisionLength() const { return m_collisionLength; }
    float getCollisionCenterZ() const { return m_collisionCenterZ; }

private:
    CollisionProperty();
    CollisionProperty(CollisionProperty const &);
    CollisionProperty &operator=(CollisionProperty const &);

    void construct(SharedObjectTemplate const *objectTemplate, bool templateGiven);

    unsigned m_signature;                       // +0xc
    Transform m_lastTransform_w;                // +0x10
    Transform m_lastTransform_p;                // +0x40
    Watcher<Object> m_lastCellObject;           // +0x70
    bool m_mobile;                              // +0x78
    bool m_flora;                               // +0x79
    bool m_player;                              // +0x7a
    bool m_mount;                               // +0x7b
    bool m_ship;                                // +0x7c
    bool m_playerControlled;                    // +0x7d
    bool m_collidable;                          // +0x7e
    bool m_serverSide;                          // +0x7f
    bool m_inCombat;                            // +0x80
    bool m_inCollisionWorld;                    // +0x81
    CollisionFlagSet m_collisionFlags;          // +0x84
    float m_stepHeight;                         // +0x9c
    float m_defaultRadius;                      // +0xa0
    float m_offsetX;                            // +0xa4
    float m_offsetZ;                            // +0xa8
    mutable bool m_extentsDirty;                // +0xac
    mutable BaseExtent *m_extent_l;             // +0xb0
    mutable BaseExtent *m_extent_p;             // +0xb4
    mutable Sphere m_sphere_l;                  // +0xb8
    mutable Sphere m_sphere_w;                  // +0xc8
    mutable float m_scale;                      // +0xd8
    SpatialSubdivisionHandle *m_spatialSubdivisionHandle;   // +0xdc
    Floor *m_floor;                             // +0xe0
    Footprint *m_footprint;                     // +0xe4
    float m_collisionLength;                    // +0xe8
    float m_collisionCenterZ;                   // +0xec
    int m_idleCounter;                          // +0xf0
    CollisionProperty *m_next;                  // +0xf4
    CollisionProperty *m_prev;                  // +0xf8
    bool m_idle;                                // +0xfc
    bool m_disableCollisionWorldAddRemove;      // +0xfd
    int m_spatialDatabaseStorageType;           // +0x100
};

#endif
