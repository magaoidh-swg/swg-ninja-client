// NetworkController.h -- the sharedObject part of the controllers that talk to the network: sends the queued messages that are marked SEND when the
// object concludes and routes received transform updates.
//
#ifndef SWG_SHARED_OBJECT_NETWORKCONTROLLER_H
#define SWG_SHARED_OBJECT_NETWORKCONTROLLER_H

#include "Controller.h"
#include "NetworkId.h"

#include <cstdint>

class MessageQueueDataTransform;
class MessageQueueDataTransformWithParent;

// the arguments of the ObjControllerMessage constructor as NetworkController::conclude passes them
struct ControllerSendRequest
{
    NetworkId networkId;         // the owner's id
    int message;
    float value;
    uint32_t flags;
    MessageQueue::Data *data;    // owned by the controller queue until conclude deletes it
};

class NetworkController : public Controller
{
public:
    enum ControllerMessageFlags { CMF_send = 1, CMF_reliable = 2 };   // bit 0 is the SEND flag the conclude loop tests

    explicit NetworkController(Object *newOwner) : Controller(newOwner) {}
    virtual ~NetworkController();

    virtual void conclude();
    virtual void sendControllerMessage(const ControllerSendRequest &request) = 0;   // slot 6 (+0x18)
    virtual void setAuthoritative(bool authoritative);
    bool getAuthoritative() const;

    virtual void handleMessage(int message, float value, const MessageQueue::Data *data, uint32_t flags);   // ret 0x10: the flags are not used

protected:
    virtual void handleNetUpdateTransform(const MessageQueueDataTransform &message) = 0;                   // slot 9 (+0x24)
    virtual void handleNetUpdateTransformWithParent(const MessageQueueDataTransformWithParent &message) = 0;   // slot 10 (+0x28)

private:
    NetworkController();
    NetworkController(const NetworkController &);
    NetworkController &operator=(const NetworkController &);
};

#endif
