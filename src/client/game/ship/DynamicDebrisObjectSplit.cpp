// DynamicDebrisObjectSplit.cpp -- DynamicDebrisObject: an object (and its attached children) cut along planes into debris pieces, the fade of a piece and
// the appearance copy.
#include "DynamicDebrisObject.h"

#include "Appearance.h"
#include "AppearanceTemplate.h"
#include "ClientObject.h"
#include "CrcStrings.h"
#include "DynamicMeshAppearance.h"
#include "HardpointObject.h"
#include "ParticleEffectAppearance.h"
#include "Plane.h"
#include "RenderWorld.h"
#include "SwooshAppearance.h"
#include "X87Precision.h"

namespace
{
    inline double D(float v) { return static_cast<double>(v); }
    inline float F(double v) { return static_cast<float>(v); }

    // The original reads this flag and never writes it (no DebugFlags registration), so the copying branch it selects is not taken
    const bool cs_copyUnsplitChildren = false;

    const float cs_maximumJitter = 20.0f;      // 0x41a00000
    const float cs_jitterFraction = 0.01f;

    // a child that was not cut moves to the piece on its side; swooshes and creatures (the pilot) stay where they are
    bool movesWithPiece(Object &child)
    {
        if (SwooshAppearance::asSwooshAppearance(child.getAppearance()))
            return false;
        ClientObject *const clientObject = child.asClientObject();                       // Object slot 17
        return clientObject == 0 || clientObject->asCreatureObject() == 0;               // ClientObject slot 24
    }
}

// the alpha of every DynamicMeshAppearance in the tree
void DynamicDebrisObject::setAlpha(Object &object, float alpha)
{
    if (DynamicMeshAppearance *const dynamicMesh = dynamic_cast<DynamicMeshAppearance *>(object.getAppearance()))
        dynamicMesh->setAlpha(alpha);
    const int count = object.getNumberOfChildObjects();
    for (int i = 0; i < count; ++i)
        if (Object *const child = object.getChildObject(i))
            setAlpha(*child, alpha);
}

// a new appearance of the same template (not for skeletal appearances); a particle effect keeps the scale and the colour modifier
Appearance *DynamicDebrisObject::copyAppearance(const Appearance &appearance)
{
    if (const_cast<Appearance &>(appearance).asSkeletalAppearance2() != 0 || appearance.getAppearanceTemplate() == 0)   // Appearance slot 29
        return 0;
    Appearance *const copy = appearance.getAppearanceTemplate()->createAppearance();     // AppearanceTemplate slot 1
    if (!copy)
        return 0;
    const ParticleEffectAppearance *const source = ParticleEffectAppearance::asParticleEffectAppearance(&appearance);
    if (source)
    {
        if (ParticleEffectAppearance *const target = ParticleEffectAppearance::asParticleEffectAppearance(copy))
        {
            const float scale = source->getScale().x;                                   // Appearance slot 19 (fld [eax]; fst x3)
            target->setScale(Vector(scale, scale, scale));                              // Appearance slot 18 (x, y and z the x of the source's scale)
            target->setColorModifier(source->getColorModifier());
        }
    }
    return copy;
}

// cuts the object's appearance (DynamicMeshAppearance::splitAppearance) and then its children, each with the plane taken into its own space.
// A cut child's pieces become children of the object's pieces; a child that is not cut moves to the piece on its side of the plane.  False when the
// object has an appearance that could not be cut.
bool DynamicDebrisObject::splitObject(Object &object, const Plane &plane, DynamicDebrisObject *&front, DynamicDebrisObject *&back, float minimumTrailRadius)
{
    const X87::Rounder r;
    if (Appearance *const appearance = object.getAppearance())                           // +0x28
    {
        // the cut is roughened by 1 % of the box's half diagonal, at most 20
        const AxialBox box = object.getTangibleExtent();
        const float dx = F(r(D(box.getMax().x) - box.getMin().x));
        const float dy = F(r(D(box.getMax().y) - box.getMin().y));
        const float dz = F(r(D(box.getMax().z) - box.getMin().z));
        const float inverse = F(r(1.0 / 2.0));
        const float hx = F(r(D(inverse) * dx)), hy = F(r(D(inverse) * dy)), hz = F(r(D(inverse) * dz));
        // (z*z + y*y) + x*x, fsqrt, fmul 0.01; fcomp 20; test ah, 5; jnp: below 20 keeps it (an unordered value gives 20)
        const float fraction = F(r(r(std::sqrt(r(r(r(D(hz) * hz) + r(D(hy) * hy)) + r(D(hx) * hx)))) * cs_jitterFraction));
        const float amount = (fraction < cs_maximumJitter) ? fraction : cs_maximumJitter;
        const Vector jitter(amount, amount, amount);

        Object *frontObject = 0;
        Object *backObject = 0;
        DynamicMeshAppearance *frontAppearance = 0;
        DynamicMeshAppearance *backAppearance = 0;
        if (!DynamicMeshAppearance::splitAppearance(*appearance, plane, jitter, frontObject, backObject, frontAppearance, backAppearance, minimumTrailRadius))
            return false;
        if (frontAppearance)
        {
            front = new DynamicDebrisObject();
            front->setAppearance(frontAppearance);
            DynamicMeshAppearance::attachTrailingDamage(*front, -plane.getNormal(), minimumTrailRadius);
        }
        if (backAppearance)
        {
            back = new DynamicDebrisObject();
            back->setAppearance(backAppearance);
            DynamicMeshAppearance::attachTrailingDamage(*back, plane.getNormal(), minimumTrailRadius);
        }
        if (frontObject)
        {
            front = new DynamicDebrisObject();
            front->addChildObject_o(frontObject);
        }
        if (backObject)
        {
            back = new DynamicDebrisObject();
            back->addChildObject_o(backObject);
        }
    }

    for (int i = 0; i < object.getNumberOfChildObjects(); ++i)                           // read again every step
    {
        Object *const child = object.getChildObject(i);
        Appearance *const childAppearance = child->getAppearance();
        if (!childAppearance || child->getKill())
            continue;

        // the plane in the child's space: a point of the plane (-d * normal) and the normal through the inverse of the child's object-to-parent transform
        const Transform &o2p = child->getTransform_o2p();                                // +0x50
        const float negativeD = -plane.getD();
        const Vector &n = plane.getNormal();
        const Vector pointOnPlane(F(r(D(negativeD) * n.x)), F(r(D(negativeD) * n.y)), F(r(D(negativeD) * n.z)));
        const Vector point_c = o2p.rotateTranslate_p2l(pointOnPlane);
        // component k = (m2k * n.z + m1k * n.y) + m0k * n.x; d = -((p.z * n.z + p.y * n.y) + p.x * n.x)
        const Transform::matrix_t &m = o2p.getMatrix();
        const Vector normal_c(F(r(r(r(D(m[2][0]) * n.z) + r(D(m[1][0]) * n.y)) + r(D(m[0][0]) * n.x))),
                              F(r(r(r(D(m[2][1]) * n.z) + r(D(m[1][1]) * n.y)) + r(D(m[0][1]) * n.x))),
                              F(r(r(r(D(m[2][2]) * n.z) + r(D(m[1][2]) * n.y)) + r(D(m[0][2]) * n.x))));
        const float d_c = F(-r(r(r(D(point_c.z) * normal_c.z) + r(D(point_c.y) * normal_c.y)) + r(D(point_c.x) * normal_c.x)));
        const Plane childPlane(normal_c, d_c);

        DynamicDebrisObject *childFront = 0;
        DynamicDebrisObject *childBack = 0;
        if (splitObject(*child, childPlane, childFront, childBack, minimumTrailRadius))
        {
            if (childFront)
            {
                if (!front)
                    front = childFront;
                else
                {
                    front->addChildObject_o(childFront);
                    childFront->setTransform_o2p(o2p);                                   // the 12 floats of +0x50, positionAndRotationChanged (slot 22)
                    RenderWorld::addObjectNotifications(*childFront);
                }
            }
            if (childBack)
            {
                if (!back)
                    back = childBack;
                else
                {
                    back->addChildObject_o(childBack);
                    childBack->setTransform_o2p(o2p);
                    RenderWorld::addObjectNotifications(*childBack);
                }
            }
            continue;
        }

        // not cut: the side of the child's position (((m13 * n.y + m03 * n.x) + m23 * n.z) + d; fcomp 0; test ah, 0x41; jne: only above 0 is
        // in front, an unordered value goes behind)
        const double side = r(r(r(r(D(m[1][3]) * n.y) + r(D(m[0][3]) * n.x)) + r(D(m[2][3]) * n.z)) + plane.getD());
        DynamicDebrisObject *const piece = (side > 0.0) ? front : back;
        if (!piece)
            continue;
        if (!cs_copyUnsplitChildren)
        {
            ParticleEffectAppearance *const particle = ParticleEffectAppearance::asParticleEffectAppearance(childAppearance);
            if (!movesWithPiece(*child))
                continue;
            if (particle)
                particle->setRestartOnRemoveFromWorld(false);
            const Transform saved = child->getTransform_o2p();
            child->detachFromObjectKeepCell();
            piece->addChildObject_o(child);
            child->setTransform_o2p(saved);
            if (particle)
                particle->setRestartOnRemoveFromWorld(true);
            if (child->asClientObject() == 0)
                if (HardpointObject *const hardpoint = dynamic_cast<HardpointObject *>(child))   // RTTI Object -> HardpointObject
                    hardpoint->setHardpointName(PersistentCrcString::getEmpty());        // the piece has no hardpoints
            --i;                                                                         // the child left this object's list
        }
        else if (Appearance *const copy = copyAppearance(*childAppearance))
        {
            Object *const replica = new Object();                                        // operator new 0xa0
            replica->setAppearance(copy);
            replica->setTransform_o2p(o2p);
            RenderWorld::addObjectNotifications(*replica);
            piece->addChildObject_o(replica);
        }
    }
    return true;
}

// the first plane cuts the object; every further plane cuts every piece made so far (a cut piece is deleted and its slot cleared, the new
// pieces go to the end of the list).  False without planes.
bool DynamicDebrisObject::splitObjectByPlanes(Object &object, const std::vector<Plane> &planes, std::vector<DynamicDebrisObject *> &debris,
                                              float minimumTrailRadius)
{
    if (planes.empty())
        return false;
    std::vector<Plane>::const_iterator plane = planes.begin();
    {
        DynamicDebrisObject *front = 0;
        DynamicDebrisObject *back = 0;
        if (splitObject(object, *plane, front, back, minimumTrailRadius))
        {
            if (front)
                debris.push_back(front);
            if (back)
                debris.push_back(back);
        }
    }
    for (++plane; plane != planes.end(); ++plane)
    {
        std::vector<DynamicDebrisObject *> pieces;
        for (std::vector<DynamicDebrisObject *>::iterator it = debris.begin(); it != debris.end(); ++it)
        {
            DynamicDebrisObject *const piece = *it;
            if (!piece)
                continue;
            DynamicDebrisObject *front = 0;
            DynamicDebrisObject *back = 0;
            if (splitObject(*piece, *plane, front, back, minimumTrailRadius))
            {
                if (front)
                    pieces.push_back(front);
                if (back)
                    pieces.push_back(back);
                delete piece;                                                            // vtable slot 0 with 1
                *it = 0;
            }
        }
        debris.insert(debris.end(), pieces.begin(), pieces.end());
    }
    return true;
}
