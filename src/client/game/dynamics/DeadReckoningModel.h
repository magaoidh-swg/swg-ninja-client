// DeadReckoningModel.h -- cubic path between two (position, velocity) samples used to smooth remote object movement (clientGame).
//
#ifndef SWG_CLIENT_GAME_DYNAMICS_DEADRECKONINGMODEL_H
#define SWG_CLIENT_GAME_DYNAMICS_DEADRECKONINGMODEL_H

#include "Transform.h"
#include "Vector.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class DeadReckoningModel
{
public:
    DeadReckoningModel();
    virtual ~DeadReckoningModel();

    void set(const Transform &startTransform_w, const Vector &startVelocity_w, const Transform &endTransform_w, const Vector &endVelocity_w);
    virtual void computeTransform(float t, Transform &transform_w) const;   // slot 1 (does nothing)
    float computeLength() const;
    void computeVelocity(float t, Vector &velocity_w) const;

    const Transform &getStartTransform() const { return m_startTransform; }
    const Transform &getEndTransform() const { return m_endTransform; }
    const Vector &getStartVelocity() const { return m_startVelocity; }
    const Vector &getEndVelocity() const { return m_endVelocity; }

protected:
    Vector computePosition(const Vector *vList, float t) const;

    Transform m_startTransform;   // +4
    Vector m_startVelocity;       // +0x34
    Transform m_endTransform;     // +0x40
    Vector m_endVelocity;         // +0x70

private:
    DeadReckoningModel(const DeadReckoningModel &);
    DeadReckoningModel &operator=(const DeadReckoningModel &);
};

SWG_ORIGINAL_LAYOUT(sizeof(DeadReckoningModel) == 0x7c, "DeadReckoningModel is 0x7c bytes");

#endif
