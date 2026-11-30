// ContactPoint.h -- a point on a collision surface (the result record of the CollisionMesh intersection queries) and the
// LineIntersectResult built around it.
#ifndef SWG_SHARED_COLLISION_CONTACTPOINT_H
#define SWG_SHARED_COLLISION_CONTACTPOINT_H

#include "Vector.h"
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class CollisionSurface;
class Iff;

class ContactPoint
{
public:
    ContactPoint() : m_surface(nullptr), m_position(0.0f, 0.0f, 0.0f), m_offset(0.0f), m_hitId(-1) {}
    ContactPoint(const CollisionSurface *surface, const Vector &point, int id, float offset)
        : m_surface(surface), m_position(point), m_offset(offset), m_hitId(id) {}

    const Vector &getPosition_l() const { return m_position; }
    void setPosition_l(const Vector &position) { m_position = position; }
    float getOffset() const { return m_offset; }
    void setOffset(float offset) { m_offset = offset; }
    Vector getOffsetPosition_l() const { return Vector(m_position.x, static_cast<float>(static_cast<double>(m_offset) + m_position.y), m_position.z); }
    int getId() const { return m_hitId; }
    void setId(int id) { m_hitId = id; }
    const CollisionSurface *getSurface() const { return m_surface; }
    void setSurface(const CollisionSurface *surface) { m_surface = surface; }
    bool isAttached() const { return m_hitId != -1 && m_surface != nullptr; }

    void read_0000(Iff &iff);          // position (3 floats), offset, id; the surface stays null
    void write(Iff &iff) const;        // UNIMPLEMENTED: the Iff is read-only

private:
    const CollisionSurface *m_surface;
    Vector m_position;
    float m_offset;
    int m_hitId;
};

SWG_ORIGINAL_LAYOUT(sizeof(ContactPoint) == 0x18, "ContactPoint is 0x18 bytes on the 32-bit client");

struct LineIntersectResult
{
    LineIntersectResult() : m_hit(false), m_param(0.0f), m_contact() {}     // flag 0, param 0, default ContactPoint (inlined where used)
    bool m_hit;
    float m_param;
    ContactPoint m_contact;
};

#endif
