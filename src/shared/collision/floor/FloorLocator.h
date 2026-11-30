// FloorLocator.h -- a position on a floor mesh: a ContactPoint (surface, local position, offset above the floor, triangle id) plus the
// floor it belongs to, a radius, the time of a hit and the edge / hit triangle / hit edge ids and contact normal of the last walk.
#ifndef SWG_SHARED_COLLISION_FLOOR_FLOORLOCATOR_H
#define SWG_SHARED_COLLISION_FLOOR_FLOORLOCATOR_H

#include "ContactPoint.h"
#include "FloorEnums.h"
#include "Vector.h"
#include "../../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class CellProperty;
class CollisionSurface;
class Floor;
class FloorMesh;
class FloorTri;
class Iff;

class FloorLocator : public ContactPoint
{
public:
    FloorLocator();
    FloorLocator(const Floor *floor, const Vector &localPoint, int triId, float offset, float radius);
    FloorLocator(const CollisionSurface *mesh, const Vector &point, int triId, float offset, float radius);
    FloorLocator(const Floor *floor, const Vector &localPoint);
    FloorLocator(const CollisionSurface *mesh, const Vector &point);
    FloorLocator(const Vector &point, float radius);
    FloorLocator(const FloorLocator &copy);
    FloorLocator &operator=(const FloorLocator &copy);
    ~FloorLocator() {}

    FloorLocator &operator=(const ContactPoint &contact);

    static const FloorLocator &getInvalid();

    Vector getPosition_p() const;
    Vector getPosition_p(const CellProperty *relativeCell) const;
    void setPosition_p(const Vector &newPos);
    Vector getPosition_w() const;

    bool isValid() const { return m_valid; }
    void setValid(bool valid) { m_valid = valid; }

    const Floor *getFloor() const { return m_floor; }
    void setFloor(const Floor *newFloor);
    const FloorMesh *getFloorMesh() const;
    void setFloorMesh(const FloorMesh *newFloorMesh);
    const FloorTri &getFloorTri() const;

    const CellProperty *getCell() const;

    float getRadius() const { return m_radius; }
    void setRadius(float newRadius) { m_radius = newRadius; }
    float getTime() const { return m_time; }
    void setTime(float newTime) { m_time = newTime; }
    int getTriId() const { return getId(); }
    void setTriId(int triId) { setId(triId); }
    int getEdgeId() const { return m_edgeId; }
    void setEdgeId(int edgeId) { m_edgeId = edgeId; }
    int getHitTriId() const { return m_hitTriId; }
    void setHitTriId(int hitTriId) { m_hitTriId = hitTriId; }
    int getHitEdgeId() const { return m_hitEdgeId; }
    void setHitEdgeId(int hitEdgeId) { m_hitEdgeId = hitEdgeId; }
    const Vector &getContactNormal() const { return m_contactNormal; }
    void setContactNormal(const Vector &normal) { m_contactNormal = normal; }

    Vector getSurfaceNormal_l() const;
    Vector getSurfaceNormal_p() const;
    Vector getSurfaceNormal_w() const;

    bool isFallthrough() const;
    bool isAttachedTo(const Floor *pFloor) const { return m_floor == pFloor; }

    void read_0000(Iff &iff);
    void write(Iff &iff) const;                                                                             // UNIMPLEMENTED: read-only Iff
    void detach();
    void reattach();
    void snapToFloor();

private:
    bool m_valid;
    const Floor *m_floor;
    float m_radius;
    float m_time;
    int m_edgeId;
    int m_hitTriId;
    int m_hitEdgeId;
    Vector m_contactNormal;
};

SWG_ORIGINAL_LAYOUT(sizeof(FloorLocator) == 0x40, "FloorLocator layout recovered");

#endif
