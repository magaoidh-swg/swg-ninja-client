// ShipController.cpp -- see ShipController.h.
#include "ShipController.h"

#include "ClientObject.h"
#include "DebugFlags.h"
#include "ExitChain.h"
#include "MessageQueueDataCreature.h"
#include "ShipControlMath.h"
#include "ShipDynamicsModel.h"
#include "ShipHitEffectsManagerClient.h"
#include "ShipObject.h"
#include "SpaceControlExternals.h"
#include "SpaceControlMessages.h"
#include "X87Precision.h"

#include <cmath>

namespace
{
    bool s_drawTurretTargetLines = false;

    double r(double v) { X87::Rounder rounder; return rounder(v); }
}

// ---------------------------------------------------------------------------------------------------------------------------------------------------------

// the InstallTimer only profiles
void ShipController::install()
{
    DebugFlags::registerFlag(s_drawTurretTargetLines, "ClientGame/ShipController", "drawTurretTargetLines");
    ExitChain::add(&ShipController::remove, "ShipController::remove");
}

void ShipController::remove()
{
    DebugFlags::unregisterFlag(s_drawTurretTargetLines);
}

ShipController::ShipController(ShipObject *newOwner)
    : ClientController(newOwner), m_shipDynamicsModel(new ShipDynamicsModel)
{
}

ShipController::~ShipController()
{
    delete m_shipDynamicsModel;
}

// the dynamics model starts at the owner's transform and stands still
void ShipController::endBaselines()
{
    if (getOwner())
    {
        m_shipDynamicsModel->setTransform(getOwner()->getTransform_o2p());
        m_shipDynamicsModel->makeStationary();
    }
    ClientController::endBaselines();
}

// the magnitude of the model velocity, ((y*y + x*x) + z*z) in the order of the x87 stack code; 0 without a model is NOT in the binary (the function
// dereferences the model after testing it and returns 0 through the NULL branch)
float ShipController::getTransformSendSpeed() const
{
    if (!m_shipDynamicsModel)
        return 0.0f;
    return ShipControlMath::velocityMagnitude(m_shipDynamicsModel->getVelocity());
}

PlayerShipController *ShipController::asPlayerShipController() { return 0; }
const PlayerShipController *ShipController::asPlayerShipController() const { return 0; }

void ShipController::setShipDynamicsModelTransform(const Transform &transform)
{
    if (m_shipDynamicsModel)
        m_shipDynamicsModel->setTransform(transform);
}

// lightning hit 0x3f8, environment hit 0x3f9 and the ship hit 0x432 are the ship messages; everything else is the ClientController's
void ShipController::handleMessage(int message, float value, const MessageQueue::Data *data, uint32_t flags)
{
    using namespace SpaceControllerMessage;
    SpaceControlExternals::Hooks &hooks = SpaceControlExternals::hooks();

    if (message == CM_lightningHitShip)
    {
        const MessageQueueGenericValueType<NebulaLightningHitData> *const hit = dynamic_cast<const MessageQueueGenericValueType<NebulaLightningHitData> *>(data);
        if (hit)
            hooks.nebulaHandleServerHit(*getOwner()->asClientObject(), hit->getValue().lightningId, hit->getValue().side, hit->getValue().damage);
    }
    else if (message == CM_environmentHitShip)
    {
        const MessageQueueGenericValueType<EnvironmentalHitData> *const hit = dynamic_cast<const MessageQueueGenericValueType<EnvironmentalHitData> *>(data);
        if (hit)
            hooks.nebulaHandleServerEnvironmentalDamage(*getOwner()->asClientObject(), hit->getValue().nebulaId, hit->getValue().side, hit->getValue().damage);
    }
    else if (message == CM_spaceShipHit)
    {
        const MessageQueueShipHit *const hit = dynamic_cast<const MessageQueueShipHit *>(data);
        if (hit)
            ShipHitEffectsManagerClient::handleShipHit(*getShipOwner(), *hit);
    }
    else
        ClientController::handleMessage(message, value, data, flags);
}

// CM_clientLookAtTarget (0x126) with the target id, sent reliably to the server
void ShipController::setLookAtTarget(const NetworkId &id)
{
    appendMessage(SpaceControllerMessage::CM_clientLookAtTarget, 0.0f, new MessageQueueDataId(id), SpaceControllerFlags::sendReliableToServer);
}

// CM_clientLookAtTargetComponent (0x3fa) with the slot, sent reliably to the server
void ShipController::setLookAtTargetSlot(ShipChassisSlotType::Type slot)
{
    appendMessage(SpaceControllerMessage::CM_clientLookAtTargetComponent, 0.0f, new MessageQueueGenericValueType<int>(static_cast<int>(slot)),
        SpaceControllerFlags::sendReliableToServer);
}

// move the model transform by the delta, turn the velocity into newReflection * |velocity| and snap the owner onto the model transform.  The speed is
// the magnitude in the order of the stack code ((y*y + z*z) + x*x), which differs from getTransformSendSpeed.
void ShipController::respondToCollision(const Vector &deltaToMove_p, const Vector &newReflection_p, const Vector & /*normalOfSurface_p*/)
{
    Transform transform = m_shipDynamicsModel->getTransform();
    transform.getMatrix()[0][3] = static_cast<float>(r(static_cast<double>(transform.getMatrix()[0][3]) + deltaToMove_p.x));
    transform.getMatrix()[1][3] = static_cast<float>(r(static_cast<double>(transform.getMatrix()[1][3]) + deltaToMove_p.y));
    transform.getMatrix()[2][3] = static_cast<float>(r(static_cast<double>(transform.getMatrix()[2][3]) + deltaToMove_p.z));
    m_shipDynamicsModel->setTransform(transform);

    const double speed = ShipControlMath::collisionSpeed(m_shipDynamicsModel->getVelocity());
    const Vector newVelocity(static_cast<float>(r(speed * newReflection_p.x)), static_cast<float>(r(speed * newReflection_p.y)), static_cast<float>(r(speed * newReflection_p.z)));
    m_shipDynamicsModel->setVelocity(newVelocity);

    getOwner()->setTransform_o2p(transform);   // owner, vtable +0x58 positionAndRotationChanged
}

const Vector &ShipController::getVelocity_p() const
{
    return m_shipDynamicsModel ? m_shipDynamicsModel->getVelocity() : Vector::zero;
}

const Transform &ShipController::getServerPredictedTransform_o2w() const
{
    return m_shipDynamicsModel ? m_shipDynamicsModel->getTransform() : Transform::identity;
}

ShipObject *ShipController::getShipOwner()
{
    Object *const object = getOwner();
    ClientObject *const clientObject = object ? object->asClientObject() : 0;
    return clientObject ? clientObject->asShipObject() : 0;
}

const ShipObject *ShipController::getShipOwner() const
{
    return const_cast<ShipController *>(this)->getShipOwner();
}
