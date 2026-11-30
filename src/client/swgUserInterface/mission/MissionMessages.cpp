// MissionMessages.cpp -- see MissionMessages.h.
#include "MissionMessages.h"

PopulateMissionBrowserMessage::PopulateMissionBrowserMessage(const std::vector<NetworkId> &missions)
: GameNetworkMessage(kMessageName)
{
    m_missions.set(missions);
    init();
}

PopulateMissionBrowserMessage::PopulateMissionBrowserMessage(Archive::ReadIterator &source)
: GameNetworkMessage(kMessageName)
{
    init();
    unpack(source);
}

namespace MissionWire
{
    namespace
    {
        const uint32_t cs_clientCommandFlags = 0x23;
    }

    std::unique_ptr<ObjControllerMessage> buildRequest(int64_t actorId, int message, const MessageQueue::Data *data)
    {
        std::shared_ptr<ControllerMessageData> payload;
        switch (message)
        {
        case MissionControllerMessage::ListRequest:
        {
            const MessageQueueMissionListRequest *const request = dynamic_cast<const MessageQueueMissionListRequest *>(data);
            if (!request)
                return std::unique_ptr<ObjControllerMessage>();
            MissionListRequestData *const wire = new MissionListRequestData;
            wire->byte0 = request->getFlags();
            wire->byte1 = request->getSequenceId();
            wire->terminal = request->getTerminalId().getValue();
            payload.reset(wire);
            break;
        }
        case MissionControllerMessage::DetailsRequest:
        {
            const MessageQueueMissionDetailsRequest *const request = dynamic_cast<const MessageQueueMissionDetailsRequest *>(data);
            if (!request)
                return std::unique_ptr<ObjControllerMessage>();
            MissionDetailsRequestData *const wire = new MissionDetailsRequestData;
            wire->mission = request->getMissionId().getValue();
            wire->terminal = request->getTerminalId().getValue();
            wire->sequence = request->getSequenceId();
            payload.reset(wire);
            break;
        }
        case MissionControllerMessage::AcceptRequest:
        {
            const MessageQueueMissionGenericRequest *const request = dynamic_cast<const MessageQueueMissionGenericRequest *>(data);
            if (!request)
                return std::unique_ptr<ObjControllerMessage>();
            MissionGenericRequestData *const wire = new MissionGenericRequestData(MissionControllerMessage::AcceptRequest);
            wire->mission = request->getMissionId().getValue();
            wire->terminal = request->getTerminalId().getValue();
            wire->sequence = request->getSequenceId();
            payload.reset(wire);
            break;
        }
        case MissionControllerMessage::Abort:
        {
            const MessageQueueNetworkId *const request = dynamic_cast<const MessageQueueNetworkId *>(data);
            if (!request)
                return std::unique_ptr<ObjControllerMessage>();
            NetworkIdData *const wire = new NetworkIdData(MissionControllerMessage::Abort);
            wire->networkId = request->getId().getValue();
            payload.reset(wire);
            break;
        }
        default:
            return std::unique_ptr<ObjControllerMessage>();
        }
        return std::unique_ptr<ObjControllerMessage>(new ObjControllerMessage(cs_clientCommandFlags, actorId, payload, 0));
    }

    MessageQueue::Data *makeResponseData(const ObjControllerMessage &message)
    {
        switch (message.getMessageId())
        {
        case MissionControllerMessage::DetailsResponse:
            if (const MissionDetailsResponseData *const wire = message.dataAs<MissionDetailsResponseData>())
                return new MessageQueueMissionDetailsResponse(*wire);
            return nullptr;
        case MissionControllerMessage::AcceptResponse:
        case MissionControllerMessage::RemoveResponse:
            if (const MissionGenericResponseData *const wire = message.dataAs<MissionGenericResponseData>())
                return new MessageQueueMissionGenericResponse(*wire);
            return nullptr;
        case MissionControllerMessage::Abort:
            if (const NetworkIdData *const wire = message.dataAs<NetworkIdData>())
                return new MessageQueueNetworkId(NetworkId(wire->networkId));
            return nullptr;
        default:
            return nullptr;
        }
    }
}
