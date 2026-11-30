// NetworkController.cpp -- see NetworkController.h.
#include "NetworkController.h"

#include "MessageQueueDataTransform.h"
#include "Object.h"

NetworkController::~NetworkController() {}

void NetworkController::conclude()
{
    Object *const owner = getOwner();
    if (owner)
    {
        const NetworkId id = owner->getNetworkId();
        if (id.isValid())
        {
            const int count = getNumberOfMessages();
            for (int i = 0; i < count; ++i)
            {
                int message = 0;
                float value = 0.0f;
                MessageQueue::Data *data = nullptr;
                uint32_t flags = 0;
                getMessage(i, &message, &value, &data, &flags);

                if (message != 0 && (flags & CMF_send) != 0)
                {
                    ControllerSendRequest request;
                    request.networkId = id;
                    request.message = message;
                    request.value = value;
                    request.flags = flags;
                    request.data = data;
                    sendControllerMessage(request);
                }
                if (data != nullptr && ((flags & 5u) != 0 || (flags & 0x100u) != 0))
                {
                    clearMessageAndData(i);
                    delete data;
                    data = nullptr;
                }
            }
        }
    }
    Controller::conclude();
}

void NetworkController::handleMessage(int message, float, const MessageQueue::Data *data, uint32_t)
{
    if (message == 0x71)
    {
        if (const MessageQueueDataTransform *const transform = dynamic_cast<const MessageQueueDataTransform *>(data))
            handleNetUpdateTransform(*transform);
    }
    else if (message == 0xf1)
    {
        if (const MessageQueueDataTransformWithParent *const transform = dynamic_cast<const MessageQueueDataTransformWithParent *>(data))
            handleNetUpdateTransformWithParent(*transform);
    }
}

void NetworkController::setAuthoritative(bool authoritative) { getOwner()->setAuthoritative(authoritative); }

bool NetworkController::getAuthoritative() const { return getOwner()->isAuthoritative(); }
