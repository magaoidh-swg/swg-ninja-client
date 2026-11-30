// ShipController.h -- the base of the controllers of a ShipObject: it owns the client side ShipDynamicsModel and forwards the ship messages (nebula hits, the
// ship hit effect) to their managers.
//
#ifndef SWG_CLIENT_GAME_SPACECONTROL_SHIPCONTROLLER_H
#define SWG_CLIENT_GAME_SPACECONTROL_SHIPCONTROLLER_H

#include "ClientController.h"
#include "ShipChassisSlotType.h"
#include "Transform.h"
#include "Vector.h"

class NetworkId;
class PlayerShipController;
class RemoteShipController;
class ShipDynamicsModel;
class ShipObject;
class ShipUpdateTransformMessage;

class ShipController : public ClientController
{
public:
    static void install();
    static void remove();    // exit chain "ShipController::remove"

    explicit ShipController(ShipObject *newOwner);
    virtual ~ShipController();

    ShipController *asShipController() { return this; }
    const ShipController *asShipController() const { return this; }
    // the controller of an object as a ShipController (NULL for any other controller); the dynamic_cast the binary replaces by the virtual pair
    static ShipController *fromController(Controller *controller) { return dynamic_cast<ShipController *>(controller); }
    static const ShipController *fromController(const Controller *controller) { return dynamic_cast<const ShipController *>(controller); }

    virtual void endBaselines();
    virtual float getTransformSendSpeed() const;
    float getCurrentSpeed() const { return getTransformSendSpeed(); }
    virtual void receiveTransform(const ShipUpdateTransformMessage &message) = 0;   // slot 13 (pure virtual)
    virtual PlayerShipController *asPlayerShipController();
    virtual const PlayerShipController *asPlayerShipController() const;

    void setShipDynamicsModelTransform(const Transform &transform);
    virtual void handleMessage(int message, float value, const MessageQueue::Data *data, uint32_t flags);
    void setLookAtTarget(const NetworkId &id);
    void setLookAtTargetSlot(ShipChassisSlotType::Type slot);
    void respondToCollision(const Vector &deltaToMove_p, const Vector &newReflection_p, const Vector &normalOfSurface_p);
    const Vector &getVelocity_p() const;
    const Transform &getServerPredictedTransform_o2w() const;

    ShipDynamicsModel *getShipDynamicsModel() { return m_shipDynamicsModel; }
    const ShipDynamicsModel *getShipDynamicsModel() const { return m_shipDynamicsModel; }

protected:
    ShipObject *getShipOwner();                  // owner->asClientObject->asShipObject
    const ShipObject *getShipOwner() const;

    ShipDynamicsModel *m_shipDynamicsModel;      // +0x14

private:
    ShipController(const ShipController &);
    ShipController &operator=(const ShipController &);
};

#endif
