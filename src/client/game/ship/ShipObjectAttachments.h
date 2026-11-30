// ShipObjectAttachments.h -- the child objects (gun turrets, thrusters, boosters, shields ...) that are attached to the hardpoints of a ship for every
// installed component, and the average muzzle position / range of the ship's guns.
//
#ifndef SWG_CLIENT_GAME_SHIP_SHIPOBJECTATTACHMENTS_H
#define SWG_CLIENT_GAME_SHIP_SHIPOBJECTATTACHMENTS_H

#include "CrcStrings.h"
#include "Transform.h"
#include "Vector.h"
#include "Watcher.h"

#include <map>
#include <string>
#include <vector>

class Object;
class ShipObject;

class ShipObjectAttachments
{
public:
    explicit ShipObjectAttachments(ShipObject &ship);
    ~ShipObjectAttachments();

    typedef Watcher<Object> ObjectWatcher;
    typedef std::vector<ObjectWatcher> WatcherVector;
    typedef std::vector<Transform> TransformList;
    typedef std::map<int, WatcherVector> WatcherVectorMap;

    const WatcherVector *getComponentAttachments(int chassisSlot) const;
    void updateComponentStatesForSlot(int chassisSlot);
    Object *getFirstAttachedObjectForWeapon(int weaponIndex, Transform &hardpointTransform_o2p);
    const Object *getFirstAttachedObjectForWeapon(int weaponIndex, Transform &hardpointTransform_o2p) const;
    bool getFirstComponentPosition_w(int chassisSlot, Vector &componentPosition_w) const;
    bool getFirstComponentPosition_o(int chassisSlot, Vector &componentPosition_o) const;
    void updateComponentAttachment(int chassisSlot);
    void removeComponentAttachments(int chassisSlot);
    bool findAttachmentHardpoints_o(int chassisSlot, const std::string &hardpointPrefix, const Transform &parentTransform_w, TransformList &transformList) const;
    void handleComponentDestruction(int chassisSlot, float severity);
    const Vector &getAverageProjectileMuzzlePosition_p() const;
    float getAverageProjectileRange() const;
    void recalculateAverageProjectileData() const;
    void setAverageProjectileDataDirty() { m_averageProjectileDataDirty = true; }

    // static helpers of the cpp, exposed for the differential tests
    static void findObjectsWithHardpoint(const CrcString &hardpointName, Object &object, std::vector<Object *> &out);
    static void findHardpoints_o(const Object &object, const std::string &hardpointPrefix, const Transform &parentTransform_w, TransformList &transformList);

private:
    ShipObjectAttachments(const ShipObjectAttachments &);
    ShipObjectAttachments &operator=(const ShipObjectAttachments &);

    ShipObject *m_ship;                                   // +0x00
    WatcherVectorMap *m_componentAttachments;             // +0x04
    WatcherVectorMap *m_componentDestroyedParticles;      // +0x08
    mutable Vector m_averageProjectileMuzzlePosition_p;   // +0x0c
    mutable float m_averageProjectileRange;               // +0x18
    mutable bool m_averageProjectileDataDirty;            // +0x1c
};

#endif
