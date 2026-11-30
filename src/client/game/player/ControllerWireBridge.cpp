// ControllerWireBridge.cpp -- see ControllerWireBridge.h.
#include "ControllerWireBridge.h"

#include "ControllerPayloads.h"
#include "ControllerWirePayload.h"
#include "CreatureBuildingExternals.h"
#include "MessageQueueDataCreature.h"
#include "MessageQueueDataTransform.h"
#include "PlayerMessageData.h"
#include "Quaternion.h"

#include "ClientObjectExternals.h"

#include <cstdio>
#include <cstring>

namespace
{
    ControllerWireBridge::Sink s_sink = 0;
    ControllerWireBridge::PayloadEncoder s_payloadEncoder = 0;
    int s_dropped = 0;
    int s_unmapped = 0;

    // the inverse of toNetTransform, as the payload codec builds it: Quaternion::getTransform fills the rotation, then the position is the
    // translation column
    Transform fromNetTransform(const NetTransform &net)
    {
        const Quaternion q(net.rotation.w, net.rotation.x, net.rotation.y, net.rotation.z);
        Transform transform;
        q.getTransform(&transform);
        transform.setPosition_p(net.position.x, net.position.y, net.position.z);
        return transform;
    }

    // the wire form of a Transform: the quaternion (x, y, z, w) of Quaternion(Transform) and the position
    NetTransform toNetTransform(const Transform &transform)
    {
        const Quaternion q(transform);
        NetTransform out;
        out.rotation.x = q.x;
        out.rotation.y = q.y;
        out.rotation.z = q.z;
        out.rotation.w = q.w;
        out.position.x = transform.matrix[0][3];
        out.position.y = transform.matrix[1][3];
        out.position.z = transform.matrix[2][3];
        return out;
    }

    float speedFromBits(uint32_t bits)
    {
        float speed;
        std::memcpy(&speed, &bits, sizeof(speed));
        return speed;
    }

    uint32_t bitsOf(float value)
    {
        uint32_t bits;
        std::memcpy(&bits, &value, sizeof(bits));
        return bits;
    }

    void hookSend(const ControllerSendRequest &request, bool)
    {
        std::unique_ptr<ObjControllerMessage> message = ControllerWireBridge::build(request);
        if (!message)
        {
            ++s_dropped;
            return;
        }
        if (s_sink)
            s_sink(*message, (request.flags & 2u) != 0);
    }
}

namespace ControllerWireBridge
{
    PayloadEncoder setAdditionalPayloadEncoder(PayloadEncoder encoder)
    {
        PayloadEncoder previous = s_payloadEncoder;
        s_payloadEncoder = encoder;
        return previous;
    }

    PayloadEncoder getAdditionalPayloadEncoder() { return s_payloadEncoder; }

    std::unique_ptr<ObjControllerMessage> build(const ControllerSendRequest &request)
    {
        std::shared_ptr<ControllerMessageData> payload;
        switch (request.message)
        {
        case ControllerMessageId::DataTransform:
        {
            const MessageQueueDataTransform *const data = dynamic_cast<const MessageQueueDataTransform *>(request.data);
            if (!data)
                return std::unique_ptr<ObjControllerMessage>();
            // the constructor(syncStamp, transform, sequenceNumber): the first is the movement counter, the third the speed (a float stored as its bits)
            payload.reset(new DataTransformData(data->getSyncStamp(), toNetTransform(data->getTransform()), speedFromBits(data->getSequenceNumber())));
            break;
        }
        case ControllerMessageId::DataTransformWithParent:
        {
            const MessageQueueDataTransformWithParent *const data = dynamic_cast<const MessageQueueDataTransformWithParent *>(request.data);
            if (!data)
                return std::unique_ptr<ObjControllerMessage>();
            payload.reset(new DataTransformWithParentData(data->getSyncStamp(), data->getParent().getValue(), toNetTransform(data->getTransform()),
                                                          speedFromBits(data->getSequenceNumber())));
            break;
        }
        case ControllerMessageId::CommandQueueEnqueue:
        {
            const MessageQueueCommandQueueEnqueue *const data = dynamic_cast<const MessageQueueCommandQueueEnqueue *>(request.data);
            if (!data)
                return std::unique_ptr<ObjControllerMessage>();
            const std::u16string params(data->getParams().begin(), data->getParams().end());
            payload.reset(new CommandQueueEnqueueData(data->getSequenceId(), data->getCommandHash(), data->getTargetId().getValue(), params));
            break;
        }
        case ControllerMessageId::CommandQueueRemove:
        {
            const MessageQueueCommandQueueRemove *const data = dynamic_cast<const MessageQueueCommandQueueRemove *>(request.data);
            if (!data)
                return std::unique_ptr<ObjControllerMessage>();
            CommandQueueRemoveData *const remove = new CommandQueueRemoveData;
            remove->sequenceId = data->getSequenceId();
            payload.reset(remove);
            break;
        }
        case ControllerMessageId::TeleportAck:
        {
            const MessageQueueDataIntResponse *const data = dynamic_cast<const MessageQueueDataIntResponse *>(request.data);
            if (!data)
                return std::unique_ptr<ObjControllerMessage>();
            payload.reset(new TeleportAckData(static_cast<uint32_t>(data->getValue())));
            break;
        }
        case ControllerMessageId::TargetUpdate:
        {
            const MessageQueueDataId *const data = dynamic_cast<const MessageQueueDataId *>(request.data);
            if (!data)
                return std::unique_ptr<ObjControllerMessage>();
            payload.reset(new TargetUpdateData(data->getId().getValue()));
            break;
        }
        default:
        {
            // a message whose queue data is the wire value itself (MessageQueueWirePayload: the payload classes without a MessageQueue class in this build, e.g. the
            // ResourceEmptyHopper request 0xED of the harvester screens): the value is packed as it is
            const MessageQueueWirePayload *const wire = dynamic_cast<const MessageQueueWirePayload *>(request.data);
            if (wire && wire->getMessageId() == request.message && wire->getPayload())
                payload = std::const_pointer_cast<ControllerMessageData>(wire->getPayload());
            else if (s_payloadEncoder)
                payload = s_payloadEncoder(request);
            if (!payload)
                return std::unique_ptr<ObjControllerMessage>();
            break;
        }
        }
        return std::unique_ptr<ObjControllerMessage>(new ObjControllerMessage(request.flags, request.networkId.getValue(), payload, bitsOf(request.value)));
    }

    void install(Sink sink)
    {
        s_sink = sink;
        s_dropped = 0;
        if (sink)
            CreatureBuildingExternals::hooks().sendControllerMessage = &hookSend;
    }

    int getDroppedCount() { return s_dropped; }

    MessageQueue::Data *makeQueueData(const ObjControllerMessage &message)
    {
        const ControllerMessageData *const payload = message.getData();
        if (!payload)
            return 0;
        if (const DataTransformData *const d = dynamic_cast<const DataTransformData *>(payload))
            return new MessageQueueDataTransform(d->counter, fromNetTransform(d->transform), bitsOf(d->speed));
        if (const DataTransformWithParentData *const d = dynamic_cast<const DataTransformWithParentData *>(payload))
            return new MessageQueueDataTransformWithParent(d->counter, NetworkId(d->cellId), fromNetTransform(d->transform), bitsOf(d->speed));
        if (const CommandQueueEnqueueData *const d = dynamic_cast<const CommandQueueEnqueueData *>(payload))
            return new MessageQueueCommandQueueEnqueue(d->sequence, d->commandHash, NetworkId(d->target), Unicode::String(d->params.begin(), d->params.end()));
        if (const CommandQueueRemoveData *const d = dynamic_cast<const CommandQueueRemoveData *>(payload))
            return new MessageQueueCommandQueueRemove(d->sequenceId, d->timer, d->flags, d->state);
        if (const TeleportAckData *const d = dynamic_cast<const TeleportAckData *>(payload))
            return new MessageQueueDataIntResponse(static_cast<int>(d->sequence));
        if (const TargetUpdateData *const d = dynamic_cast<const TargetUpdateData *>(payload))
            return new MessageQueueDataId(NetworkId(d->target));
        // Posture (0x131, MessageQueueDataPosture: CreatureController::handleMessage reads the posture byte) and Animation (0xf2, the action name)
        if (const PostureData *const d = dynamic_cast<const PostureData *>(payload))
            return new MessageQueueDataPosture(d->posture, d->isClientImmediate);
        if (message.getMessageId() == ControllerMessageId::Animation)
            if (const AnimationData *const d = dynamic_cast<const AnimationData *>(payload))
                return new MessageQueueDataAnimation(d->animation);
        // the creature messages of CreatureController::handleMessage (queue classes of MessageQueueDataCreature.h)
        if (const SitOnObjectData *const d = dynamic_cast<const SitOnObjectData *>(payload))
            return new MessageQueueDataSitOnObject(NetworkId(d->chair), Vector(d->x, d->y, d->z));
        if (message.getMessageId() == 0x166)
            if (const GenericIntData *const d = dynamic_cast<const GenericIntData *>(payload))
                return new MessageQueueDataInt(d->value);
        if (const AddBuffData *const d = dynamic_cast<const AddBuffData *>(payload))
        {
            float duration;
            std::memcpy(&duration, &d->value, sizeof(duration));
            return new MessageQueueDataAddBuff(d->buffCrc, duration);
        }
        if (const RemoveBuffData *const d = dynamic_cast<const RemoveBuffData *>(payload))
            return new MessageQueueDataRemoveBuff(d->buffCrc);
        // every other payload this build can unpack goes to the controller as the wire value (the dispatcher cases of PlayerCreatureController::handleMessage
        // and the rest of the controllers read it with MessageQueueWirePayload::as)
        if (payload->isKnown())
            return new MessageQueueWirePayload(message.getMessageId(), message.getSharedData());
        ++s_unmapped;
        char text[160];
        std::snprintf(text, sizeof(text), "ControllerWireBridge::makeQueueData: the payload of controller message 0x%x (%s) is not a payload this build can unpack",
                      static_cast<unsigned>(message.getMessageId()), payload->getName());
        ClientObjectExternals::unimplemented(text);
        return 0;
    }
    int getUnmappedPayloadCount() { return s_unmapped; }
}
