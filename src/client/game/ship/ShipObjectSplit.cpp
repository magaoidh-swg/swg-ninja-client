// ShipObjectSplit.cpp -- ShipObject: destruction of the ship and its components: splitting planes, final destruction, hiding after destruction.
//
#include "ShipObject.h"

#include "Appearance.h"
#include "AxialBox.h"
#include "ClientObject.h"
#include "Random.h"
#include "ShipChassis.h"
#include "ShipObjectAttachments.h"
#include "ShipObjectEffects.h"
#include "ShipObjectExternals.h"
#include "Sphere.h"
#include "WingDynamics.h"
#include "X87Precision.h"

namespace
{
    double r(double v) { X87::Rounder rounder; return rounder(v); }

    // Object::setActive (vtable +0x30) on the object and, recursively, on every attached object that is a child object
    // (Object::isChildObject); an object attached without the child flag is left alone
    void setObjectAndChildrenActive(Object &object, bool active)
    {
        object.setActive(active);
        const int count = object.getNumberOfChildObjects();
        for (int i = 0; i < count; ++i)
        {
            Object *const child = object.getChildObject(i);
            if (child && child->isChildObject())
                setObjectAndChildrenActive(*child, active);
        }
    }
}

// the planes that cut a destroyed object into pieces.  The client data file's breakpoints decide when it has them, else between half of and
// maxRandomPlanes random planes through points inside the appearance sphere; with none at all one plane through the middle of the extent is used.
void ShipObject::generateDebrisSplittingPlanes(const Object &object, int maxRandomPlanes, float severity, PlaneVector &planeVector)
{
    const Appearance *const appearance = object.getAppearance();
    if (appearance)
    {
        ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
        const ClientObject *const clientObject = const_cast<Object &>(object).asClientObject();
        const bool usedBreakpoints = clientObject && h.hasClientDataFile(*clientObject) && h.clientDataFileProcessBreakpoints(*clientObject, severity, planeVector);
        if (!usedBreakpoints)
        {
            const Sphere *const sphere = appearance->getSphere();
            const float radius = static_cast<float>(r(static_cast<double>(sphere ? sphere->getRadius() : 0.0f) * 0.5));
            const int minimum = maxRandomPlanes / 2;
            int count = Random::random() % ((maxRandomPlanes - minimum) + 1) + minimum;
            for (; 0 < count; --count)
            {
                // fild random; fmul radius; fmul 2^-31 (the float constant); fstp
                const float scale = static_cast<float>(r(r(static_cast<double>(Random::random()) * radius) * static_cast<double>(4.656613e-10f)));
                const Vector u = Vector::randomUnit();
                const Vector point(scale * u.x, scale * u.y, scale * u.z);
                const Vector n = Vector::randomUnit();
                // d = -((n.z * p.z + n.y * p.y) + n.x * p.x)
                const float d = static_cast<float>(-r(r(r(static_cast<double>(n.z) * point.z) + r(static_cast<double>(n.y) * point.y)) + r(static_cast<double>(n.x) * point.x)));
                planeVector.push_back(Plane(n, d));
            }
        }
    }
    if (planeVector.empty())
    {
        const AxialBox box = object.getTangibleExtent();
        const float d = static_cast<float>(r(r(static_cast<double>(box.getMax().z) - box.getMin().z) * 0.5 + 1.0));
        planeVector.push_back(Plane(Vector::unitZ, d));
    }
}

void ShipObject::splitShipComponent(Object &object, int maxRandomPlanes, float severity, DestructionDebrisList *debris) const
{
    PlaneVector planeVector;
    generateDebrisSplittingPlanes(object, maxRandomPlanes, severity, planeVector);
    splitShipComponent(object, planeVector, debris);
}

// cuts the object along the planes into DynamicDebrisObject pieces that fly away from the ship (velocity from the ship speed and the
// distance of the piece from the center of the ship, spin from random rates).  The DynamicMeshAppearance splitting is the render half.
void ShipObject::splitShipComponent(Object &object, const PlaneVector &planeVector, DestructionDebrisList *debris) const
{
    ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
    h.splitObjectIntoDebris(*this, object, planeVector, debris);
}

// ships with a destruction sequence (capital ships) play it and are destroyed when it ends, the others at once
void ShipObject::startShipDestructionSequence(float severity)
{
    ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
    const ClientObject *const self = this;
    if (h.hasClientDataFile(*self) && h.clientDataFileHasDestructionSequence(*self))
    {
        setCondition(C_destroying);
        if (h.startDestructionSequence(*this, severity))                                    // new ShipObjectDestruction(this, severity)
            return;
    }
    handleFinalShipDestruction(severity, static_cast<DestructionDebrisList *>(0));
}

void ShipObject::handleFinalShipDestruction(float severity, DestructionDebrisList *debrisList)
{
    static const PlaneVector emptyPlanes;
    handleFinalShipDestruction(severity, emptyPlanes, debrisList);
}

void ShipObject::handleFinalShipDestruction(float severity, const PlaneVector &planeVector, DestructionDebrisList *debrisList)
{
    getShipObjectEffects().removeAllTargetingEffects();

    // every component survives with the probability of its health fraction
    for (int slot = 0; slot < cms_numChassisSlots; ++slot)
    {
        if (!isSlotInstalled(slot))
            continue;
        const int maximum = static_cast<int>(r(static_cast<double>(getComponentArmorHitpointsMaximum(slot)) + static_cast<double>(getComponentHitpointsMaximum(slot))));
        const int current = static_cast<int>(r(static_cast<double>(getComponentArmorHitpointsCurrent(slot)) + static_cast<double>(getComponentHitpointsCurrent(slot))));
        const float healthFraction = (0 < maximum) ? static_cast<float>(r(static_cast<double>(current) / static_cast<double>(maximum))) : 1.0f;
        // fild random (exact); fmul 2^-30 (the float constant); compared in the register
        const double roll = r(static_cast<double>(Random::random()) * static_cast<double>(9.313226e-10f));
        if (static_cast<double>(healthFraction) < roll)
            handleComponentDestruction(slot, severity, true);
    }

    const bool wingsOpen = hasWings() && hasCondition(C_wingsOpened);
    bool splitOne = false;
    for (int i = 0; i < getNumberOfChildObjects(); ++i)
    {
        Object *const child = getChildObject(i);
        ClientObject *const client = child ? child->asClientObject() : 0;
        TangibleObject *const wing = client ? client->asTangibleObject() : 0;
        if (!wing || dynamic_cast<WingDynamics *>(wing->getDynamics()) == 0)
            continue;
        if (!wingsOpen || splitOne)
        {
            // fild random; fmul 2^-31 (float constant); fstp to a float
            const float roll = static_cast<float>(r(static_cast<double>(Random::random()) * static_cast<double>(4.656613e-10f)));
            if (wing->getDamageLevel() <= roll)
                continue;   // an intact wing stays attached
        }
        splitShipComponent(*wing, 3, severity, debrisList);
        wing->detachFromObject(Object::DF_none);
        delete wing;   // vtable slot 0 (deleting destructor)
        splitOne = true;
    }

    if (planeVector.empty())
        splitShipComponent(*this, 4, severity, debrisList);
    else
        splitShipComponent(*this, planeVector, debrisList);

    hideShipPostDestruction();

    ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
    ClientObject *const self = this;
    if (h.hasClientDataFile(*self))
        h.clientDataFilePlayDestructionEffect(*self);
}

// the destroyed ship is hidden until it moved away from where it died or the timer ran out
void ShipObject::hideShipPostDestruction()
{
    m_timerPostDestruction.setExpireTime(20.0f);
    m_timerPostDestruction.setElapsedTime(0.0f);
    setObjectAndChildrenActive(*this, false);

    Vector position = getTransform_o2w().getPosition_p();
    Controller *const controller = getController();
    ShipObjectExternals::Hooks &h = ShipObjectExternals::hooks();
    Transform serverTransform;
    if (controller && h.controllerIsRemoteShipController(*controller) && h.controllerGetServerTransform_p(*controller, serverTransform))
        position = serverTransform.getPosition_p();
    m_lastPositionAtDestruction_w = position;
}

// one component blows up; with removeComponentCrc the slot is erased from the crc map (the other path only drops the attachments)
void ShipObject::handleComponentDestruction(int chassisSlot, float severity, bool removeComponentCrc)
{
    if (!isSlotInstalled(chassisSlot))
        return;
    getShipObjectAttachments().handleComponentDestruction(chassisSlot, severity);
    if (!removeComponentCrc)
        getShipObjectAttachments().removeComponentAttachments(chassisSlot);
    else
        m_componentCrc.erase(chassisSlot);   // the erase fires componentCrcOnErase (attachments + ComponentsChanged) like the original's inline erase
}
