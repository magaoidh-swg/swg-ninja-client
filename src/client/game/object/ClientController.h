// ClientController.h -- the controller of every ClientObject that talks to the server: applies the queued controller messages when the object alters
// and handles the transform updates the server sends (DataTransform 0x71 / DataTransformWithParent 0xf1).  Base of CreatureController (and so of
// RemoteCreatureController / PlayerCreatureController), ShipController ...
//
#ifndef SWG_CLIENT_GAME_OBJECT_CLIENTCONTROLLER_H
#define SWG_CLIENT_GAME_OBJECT_CLIENTCONTROLLER_H

#include "NetworkController.h"
#include "Transform.h"

class ClientObject;

class ClientController : public NetworkController
{
    friend class PlayerCreatureController;   // PlayerCreatureController::handleNetUpdateTransform calls ClientController's version on another controller

public:
    // controller message flag bits seen in realAlter / sendControllerMessage
    enum MessageFlags
    {
        MF_authoritativeOnly = 0x08,       // dispatched while the owner is authoritative
        MF_nonAuthoritativeOrCached = 0x10, // dispatched while the owner is not authoritative, or is a client cached object
        MF_sendMask = 0xe0                 // the message goes to the server
    };

    explicit ClientController(Object *newOwner);
    virtual ~ClientController();

    virtual void sendControllerMessage(const ControllerSendRequest &request);
    virtual void handleMessage(int message, float value, const MessageQueue::Data *data, uint32_t flags);
    virtual void endBaselines();
    virtual float getTransformSendSpeed() const;

    bool isOwnerSettingBaselines() const;
    bool isEndBaselinesReceived() const { return m_endBaselinesReceived; }
    int getSequenceNumber() const { return m_sequenceNumber; }

    // the transform of the owner's current state; sent as DataTransformWithParent when the owner is attached to a parent object
    void sendNetUpdateTransform(const Transform &transform, bool reliable);
    void sendNetUpdateTransform(const Transform &transform, const NetworkId &parentId, bool reliable);

protected:
    virtual float realAlter(float time);
    virtual void handleNetUpdateTransform(const MessageQueueDataTransform &message);
    virtual void handleNetUpdateTransformWithParent(const MessageQueueDataTransformWithParent &message);

    int nextSequenceNumber() { return ++m_sequenceNumber; }

private:
    ClientController(const ClientController &);
    ClientController &operator=(const ClientController &);

    void sendTransformMessage(int messageId, const Transform &transform, const NetworkId *parentId, bool reliable);

    bool m_endBaselinesReceived;   // +0xc
    int m_sequenceNumber;          // +0x10
};

#endif
