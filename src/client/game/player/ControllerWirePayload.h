// ControllerWirePayload.h -- MessageQueue::Data for the controller messages whose payload class has no dedicated queue class in this reconstruction.
//
//
// This reconstruction already has one value class per wire payload (ControllerPayloads.h / ObjControllerMessages.h, layout verified against the captures), so
// the queue data of those messages is a thin MessageQueue::Data that holds the unpacked wire payload; a case reads it with as<Payload>() instead of the
// dynamic_cast to the MessageQueue class.  The members are the very same values (same field order and widths); only the C++ class that carries them differs.
// The payloads that have their own queue class (DataTransform, DataTransformWithParent, CommandQueueEnqueue / Remove, TeleportAck, TargetUpdate, Posture,
// Animation: ControllerWireBridge::makeQueueData) do not use this wrapper.
#ifndef SWG_CLIENT_GAME_PLAYER_CONTROLLERWIREPAYLOAD_H
#define SWG_CLIENT_GAME_PLAYER_CONTROLLERWIREPAYLOAD_H

#include "MessageQueue.h"
#include "ObjControllerMessages.h"

#include <memory>

class MessageQueueWirePayload : public MessageQueue::Data
{
public:
    MessageQueueWirePayload(int messageId, const std::shared_ptr<const ControllerMessageData> &payload) : m_messageId(messageId), m_payload(payload) {}
    virtual ~MessageQueueWirePayload() {}

    int getMessageId() const { return m_messageId; }
    const std::shared_ptr<const ControllerMessageData> &getPayload() const { return m_payload; }

    // the payload when it is a T (the dynamic_cast of the case), else NULL
    template <class T>
    const T *as() const
    {
        return dynamic_cast<const T *>(m_payload.get());
    }

    // data may be NULL or any other queue data class: the case's dynamic_cast
    template <class T>
    static const T *payloadOf(const MessageQueue::Data *data)
    {
        const MessageQueueWirePayload *const wire = dynamic_cast<const MessageQueueWirePayload *>(data);
        return wire ? wire->as<T>() : static_cast<const T *>(0);
    }

private:
    int m_messageId;
    std::shared_ptr<const ControllerMessageData> m_payload;
};

#endif
