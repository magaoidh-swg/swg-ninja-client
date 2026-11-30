// RemoteShipController.h -- the controller of every ship that is not the player's: it predicts the server transform with the ship dynamics model and smooths the
// object onto it; it also runs the 2 second hyperspace fly-in / fly-out of the ship.
//
#ifndef SWG_CLIENT_GAME_SPACECONTROL_REMOTESHIPCONTROLLER_H
#define SWG_CLIENT_GAME_SPACECONTROL_REMOTESHIPCONTROLLER_H

#include "ShipController.h"
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class RemoteShipController : public ShipController
{
public:
    static void install();
    static void remove();

    explicit RemoteShipController(ShipObject *owner);
    virtual ~RemoteShipController();

    virtual void endBaselines();
    virtual void receiveTransform(const ShipUpdateTransformMessage &message);
    const Transform &getServerTransform_p() const { return m_serverTransform_p; }

    void enterByHyperspace();
    void leaveByHyperspace();

    bool isInHyperspace() const { return m_isInHyperspace; }
    float getTotalElapsedTimeInHyperspaceSeconds() const { return m_totalElapsedTimeInHyperspaceSeconds; }

    static const float cms_hyperspaceSpeed;                // 600
    static const float cms_maximumHyperspaceTimeSeconds;   // 2

protected:
    virtual float realAlter(float elapsedTime);
    virtual void handleNetUpdateTransform(const MessageQueueDataTransform &message);
    virtual void handleNetUpdateTransformWithParent(const MessageQueueDataTransformWithParent &message);

private:
    RemoteShipController(const RemoteShipController &);
    RemoteShipController &operator=(const RemoteShipController &);

    uint32_t m_serverToClientLastSyncStamp;   // +0x18
    Transform m_serverTransform_p;            // +0x1c
    bool m_isInHyperspace;                    // +0x4c
    bool m_killShipWhenFinishedHyperspace;    // +0x4d
    float m_totalElapsedTimeInHyperspaceSeconds;   // +0x50
    Transform m_transformAfterHyperspace;     // +0x54
};

SWG_ORIGINAL_LAYOUT(sizeof(RemoteShipController) == 0x84, "RemoteShipController is 0x84 bytes (operator new 0x84)");

#endif
