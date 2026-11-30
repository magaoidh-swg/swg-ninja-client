#include "CuiMissionManager.h"

#include "CuiMissionHost.h"
#include "CuiStringIdsMission.h"
#include "Emitter.h"
#include "Fatal.h"
#include "GameMessageEnvelope.h"
#include "Message.h"
#include "Receiver.h"
#include "Transceiver.h"
#include "X87Precision.h"

#include <algorithm>

namespace
{
    // the transceivers (global receiver infos) -
    namespace Transceivers
    {
        MessageDispatch::Transceiver<const CuiMissionManager::Messages::ReceiveList::Payload &, CuiMissionManager::Messages::ReceiveList> receiveList;                  // vtable, emit
        MessageDispatch::Transceiver<const CuiMissionManager::Messages::ReceiveDetails::Payload &, CuiMissionManager::Messages::ReceiveDetails> receiveDetails;         // emit
        MessageDispatch::Transceiver<const CuiMissionManager::Messages::ResponseAccept::Payload &, CuiMissionManager::Messages::ResponseAccept> responseAccept;         // emit
        MessageDispatch::Transceiver<const CuiMissionManager::Messages::ResponseAbort::Payload &, CuiMissionManager::Messages::ResponseAbort> responseAbort;            // emit
        MessageDispatch::Transceiver<const CuiMissionManager::Messages::ResponseRemove::Payload &, CuiMissionManager::Messages::ResponseRemove> responseRemove;         // emit
    }

    CuiMissionHost::BoxHandle s_boxWaitingList = nullptr;
    CuiMissionHost::BoxHandle s_boxWaitingDetails = nullptr;
    CuiMissionHost::BoxHandle s_boxWaitingAccept = nullptr;
    CuiMissionHost::BoxHandle s_boxWaitingRemove = nullptr;
    CuiMissionHost::BoxHandle s_boxConfirmAccept = nullptr;
    CuiMissionHost::BoxHandle s_boxConfirmRemove = nullptr;

    struct MissionId
    {
        NetworkId missionData;
        NetworkId terminal;
    };
    MissionId s_acceptMission;
    MissionId s_removeMission;

    uint8_t s_sequenceRequestDetails = 0;
    uint8_t s_sequenceWaitingRemove = 0;
    uint8_t s_sequenceWaitingAccept = 0;
    uint8_t s_sequenceRequestList = 0;

    CuiMissionManager::WaitingType s_waitingType = CuiMissionManager::W_none;
    float s_timeOut = 1.0f;
    const float s_maxTimeOut = 1.0f;

    ConstWatcher<ClientMissionObject> s_mission;
    int s_current = 0;                                           // 0 == the details are a mission object
    NetworkId s_missionTerminalId;
    CuiMissionManager::MissionVector s_missions[CuiMissionManager::L_count];

    bool s_installed = false;

    void closeBox(CuiMissionHost::BoxHandle box)
    {
        if (box)
            CuiMissionHost::get().closeBox(box);
    }

    void cancelRequestList()
    {
        closeBox(s_boxWaitingList);
        ++s_sequenceRequestList;
    }

    void cancelRequestDetails()
    {
        closeBox(s_boxWaitingDetails);
        ++s_sequenceRequestDetails;
    }

    void cancelWaitingAccept()
    {
        closeBox(s_boxWaitingAccept);
        ++s_sequenceWaitingAccept;
    }

    void cancelWaitingRemove()
    {
        closeBox(s_boxWaitingRemove);
        ++s_sequenceWaitingRemove;
    }

    void cancelConfirmAccept() { closeBox(s_boxConfirmAccept); }
    void cancelConfirmRemove() { closeBox(s_boxConfirmRemove); }

    // the Listener
    class Listener : public MessageDispatch::Receiver
    {
    public:
        Listener() : MessageDispatch::Receiver()
        {
            connectToMessage(GameMessageName);
        }
        virtual ~Listener() {}

        virtual void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
        {
            // the original tests only the BoxMessage dynamic_cast; the box pointer it reads is compared as it is,
            // a null one included
            CuiMissionHost::BoxMessage box;
            if (CuiMissionHost::get().decodeBoxMessage(message, box))
            {
                if (message.isType(CompletedName))
                {
                    if (box.kind == CuiMissionHost::BoxMessage::K_completed)
                        CuiMissionManager::onBoxCompleted(box.box, box.buttonType);
                }
                else if (message.isType(ClosedName))
                    CuiMissionManager::onBoxClosed(box.box);
            }

            if (message.isType(GameMessageName))
            {
                const GameMessageEnvelope *const envelope = dynamic_cast<const GameMessageEnvelope *>(&message);
                if (envelope)
                {
                    Archive::ReadIterator ri = envelope->getReadIterator();
                    const PopulateMissionBrowserMessage msg(ri);
                    CuiMissionManager::receiveList(msg);
                }
            }
        }

        static const char *const GameMessageName;
        static const char *const CompletedName;
        static const char *const ClosedName;
    };
    const char *const Listener::GameMessageName = "PopulateMissionBrowserMessage";
    const char *const Listener::CompletedName = "CuiMessageBox::Messages::COMPLETED";
    const char *const Listener::ClosedName = "CuiMessageBox::Messages::cLOSED";                     // the lower case c is in the executable, as CuiMessageBox::Messages::CLOSED

    Listener *s_listener = nullptr;
}

// ---- install / remove -------------------------------------------------------------------------------------------------------------------------------------------------
void CuiMissionManager::install()
{
    s_listener = new Listener;
    s_installed = true;
}

void CuiMissionManager::remove()
{
    delete s_listener;
    s_listener = nullptr;
    s_installed = false;
}

bool CuiMissionManager::isInstalled() { return s_installed; }
MessageDispatch::Receiver *CuiMissionManager::getListener() { return s_listener; }

// the COMPLETED branch: a box answered with the first (OK) button
void CuiMissionManager::onBoxCompleted(void *box, int buttonType)
{
    if (buttonType == 1)                                                                         // CuiMessageBox::GBT_Ok
    {
        if (box == s_boxConfirmAccept)
            acceptMission(s_acceptMission.missionData, true);
        else if (box == s_boxConfirmRemove)
            removeMission(s_removeMission.missionData, true);
    }
}

// the CLOSED branch: forget the box that closed
void CuiMissionManager::onBoxClosed(void *box)
{
    if (box == s_boxWaitingList)
        s_boxWaitingList = nullptr;
    else if (box == s_boxWaitingDetails)
        s_boxWaitingDetails = nullptr;
    else if (box == s_boxWaitingAccept)
        s_boxWaitingAccept = nullptr;
    else if (box == s_boxWaitingRemove)
        s_boxWaitingRemove = nullptr;
    else if (box == s_boxConfirmAccept)
        s_boxConfirmAccept = nullptr;
    else if (box == s_boxConfirmRemove)
        s_boxConfirmRemove = nullptr;
}

// ---- the responses ----------------------------------------------------------------------------------------------------------------------------------------------------
void CuiMissionManager::receiveList(const Messages::ReceiveList::Payload &payload)
{
    cancelRequestList();
    Transceivers::receiveList.emitMessage(payload);
}

void CuiMissionManager::receiveDetails(const Messages::ReceiveDetails::Payload &payload)
{
    if (payload.getSequenceId() == s_sequenceRequestDetails)
    {
        cancelRequestDetails();
        Transceivers::receiveDetails.emitMessage(payload);
        return;
    }
    Warning("discarding stale mission details response");
}

void CuiMissionManager::receiveResponseAccept(const Messages::ResponseAccept::Payload &payload)
{
    if (payload.getSequenceId() == s_sequenceWaitingAccept)
        cancelWaitingAccept();
    Transceivers::responseAccept.emitMessage(payload);
}

void CuiMissionManager::receiveResponseAbort(const Messages::ResponseAbort::Payload &payload)
{
    cancelWaitingRemove();
    Transceivers::responseAbort.emitMessage(payload);
}

void CuiMissionManager::receiveResponseRemove(const Messages::ResponseRemove::Payload &payload)
{
    cancelWaitingRemove();
    Transceivers::responseRemove.emitMessage(payload);
}

// the dispatch of a received controller message (the cases of listed in the header)
bool CuiMissionManager::handleControllerMessage(int message, const MessageQueue::Data *data)
{
    switch (message)
    {
    case MissionControllerMessage::DetailsResponse:
        if (const MessageQueueMissionDetailsResponse *const response = dynamic_cast<const MessageQueueMissionDetailsResponse *>(data))
            receiveDetails(*response);
        return true;
    case MissionControllerMessage::AcceptResponse:
        if (const MessageQueueMissionGenericResponse *const response = dynamic_cast<const MessageQueueMissionGenericResponse *>(data))
            receiveResponseAccept(*response);
        return true;
    case MissionControllerMessage::RemoveResponse:
        if (const MessageQueueMissionGenericResponse *const response = dynamic_cast<const MessageQueueMissionGenericResponse *>(data))
            receiveResponseRemove(*response);
        return true;
    case MissionControllerMessage::Abort:
        if (const MessageQueueNetworkId *const response = dynamic_cast<const MessageQueueNetworkId *>(data))
            receiveResponseAbort(*response);
        return true;
    default:
        return false;
    }
}

// ---- the requests -----------------------------------------------------------------------------------------------------------------------------------------------------
// the three steps every request that waits for an answer ends with: wait box with the runner, waiting kind, time out restarted, box connected to the listener
static CuiMissionHost::BoxHandle startWaiting(const StringId &text, CuiMissionManager::WaitingType type)
{
    CuiMissionHost &host = CuiMissionHost::get();
    const CuiMissionHost::BoxHandle box = host.createWaitBox(text.localize());
    s_waitingType = type;
    s_timeOut = 0.0f;
    if (s_listener)
        host.connectBox(box, *s_listener);
    return box;
}

void CuiMissionManager::requestList(bool mine)
{
    CuiMissionHost &host = CuiMissionHost::get();
    if (!host.hasPlayerController())                                                             // Game::getPlayer() == 0 or no controller: nothing happens at all
        return;
    cancelRequestList();
    const uint8_t flags = mine ? static_cast<uint8_t>(MessageQueueMissionListRequest::F_mineOnly) : static_cast<uint8_t>(0);
    ++s_sequenceRequestList;
    MessageQueueMissionListRequest *const message = new MessageQueueMissionListRequest(s_missionTerminalId, flags, s_sequenceRequestList);
    host.appendPlayerMessage(MissionControllerMessage::ListRequest, message, 0x83);
    s_boxWaitingList = startWaiting(CuiStringIdsMission::wait_list(), W_requestList);
    for (int i = 0; i < L_count; ++i)                                                            // the ten lists are emptied
        s_missions[i].clear();
}

void CuiMissionManager::requestDetails(const NetworkId &mission)
{
    CuiMissionHost &host = CuiMissionHost::get();
    if (!host.hasPlayerController())
        return;
    cancelRequestDetails();
    ++s_sequenceRequestDetails;
    MessageQueueMissionDetailsRequest *const message = new MessageQueueMissionDetailsRequest(mission, s_missionTerminalId, s_sequenceRequestDetails);
    host.appendPlayerMessage(MissionControllerMessage::DetailsRequest, message, 0x83);           // 0xf7
    s_boxWaitingDetails = startWaiting(CuiStringIdsMission::wait_details(), W_requestDetails);
}

void CuiMissionManager::acceptMission(const NetworkId &mission, bool confirmed)
{
    CuiMissionHost &host = CuiMissionHost::get();
    cancelConfirmAccept();
    if (!confirmed)
    {
        s_acceptMission.missionData = mission;
        s_acceptMission.terminal = s_missionTerminalId;
        s_boxConfirmAccept = host.createConfirmBox(CuiStringIdsMission::confirm_accept().localize());
        if (s_listener)
            host.connectBox(s_boxConfirmAccept, *s_listener);
        return;
    }
    if (!host.hasPlayerController())
        return;
    ++s_sequenceWaitingAccept;
    MessageQueueMissionGenericRequest *const message = new MessageQueueMissionGenericRequest(mission, s_missionTerminalId, s_sequenceWaitingAccept);
    host.appendPlayerMessage(MissionControllerMessage::AcceptRequest, message, 0x83);            // 0xf9
    s_boxWaitingAccept = startWaiting(CuiStringIdsMission::wait_accept(), W_acceptMission);
}

void CuiMissionManager::removeMission(const NetworkId &mission, bool confirmed)
{
    CuiMissionHost &host = CuiMissionHost::get();
    cancelConfirmRemove();
    if (!confirmed)
    {
        s_removeMission.missionData = mission;
        s_removeMission.terminal = s_missionTerminalId;
        s_boxConfirmRemove = host.createConfirmBox(CuiStringIdsMission::confirm_remove().localize());
        if (s_listener)
            host.connectBox(s_boxConfirmRemove, *s_listener);
        return;
    }
    if (!host.hasPlayerController())
        return;
    MessageQueueNetworkId *const message = new MessageQueueNetworkId(mission);
    host.appendPlayerMessage(MissionControllerMessage::Abort, message, 0x83);                    // 0x142
    s_boxWaitingRemove = startWaiting(CuiStringIdsMission::wait_remove(), W_removeMission);
}

// ---- the per type lists -----------------------------------------------------------------------------------------------------------------------------------------------
void CuiMissionManager::addCurrentMission(MissionList list, const ClientMissionObject *mission)
{
    s_missions[list].push_back(ConstWatcher<ClientMissionObject>(mission));
}

void CuiMissionManager::removeCurrentMission(MissionList list, const ClientMissionObject *mission)
{
    MissionVector &missions = s_missions[list];
    for (MissionVector::iterator i = missions.begin(); i != missions.end(); ++i)                 // std::find on the watcher
    {
        if (i->getPointer() == mission)
        {
            missions.erase(i);
            return;
        }
    }
}

const CuiMissionManager::MissionVector &CuiMissionManager::getCurrentMissions(MissionList list) { return s_missions[list]; }

// ---- ids, details, update -------------------------------------------------------------------------------------------------------------------------------------------
void CuiMissionManager::setTerminalId(const NetworkId &terminal) { s_missionTerminalId = terminal; }
const NetworkId &CuiMissionManager::getTerminalId() { return s_missionTerminalId; }

void CuiMissionManager::setDetails(const ClientMissionObject *mission)
{
    s_mission = mission;
    s_current = 0;
}

bool CuiMissionManager::getDetailsType() { return s_current == 0; }
const ClientMissionObject *CuiMissionManager::getMission() { return s_mission.getPointer(); }

void CuiMissionManager::update(float deltaTimeSeconds)
{
    if (s_timeOut < s_maxTimeOut)
    {
        // the sum is stored as a float but compared as the x87 register holds it (at the precision control)
        const X87::Rounder r;
        const double sum = r(static_cast<double>(s_timeOut) + static_cast<double>(deltaTimeSeconds));
        s_timeOut = static_cast<float>(sum);
        if (sum >= static_cast<double>(s_maxTimeOut))
        {
            switch (s_waitingType)
            {
            case W_requestList:
                cancelRequestList();
                break;
            case W_requestDetails:
                cancelRequestDetails();
                break;
            case W_acceptMission:
                cancelWaitingAccept();
                break;
            case W_removeMission:
                cancelWaitingRemove();
                break;
            default:
                break;
            }
        }
    }
}

// ---- test support -----------------------------------------------------------------------------------------------------------------------------------------------------
uint8_t CuiMissionManager::getSequenceRequestList() { return s_sequenceRequestList; }
uint8_t CuiMissionManager::getSequenceRequestDetails() { return s_sequenceRequestDetails; }
uint8_t CuiMissionManager::getSequenceWaitingAccept() { return s_sequenceWaitingAccept; }
uint8_t CuiMissionManager::getSequenceWaitingRemove() { return s_sequenceWaitingRemove; }

void *CuiMissionManager::getBox(int index)
{
    switch (index)
    {
    case 0: return s_boxWaitingList;
    case 1: return s_boxWaitingDetails;
    case 2: return s_boxWaitingAccept;
    case 3: return s_boxWaitingRemove;
    case 4: return s_boxConfirmAccept;
    case 5: return s_boxConfirmRemove;
    default: return nullptr;
    }
}

CuiMissionManager::WaitingType CuiMissionManager::getWaitingType() { return s_waitingType; }
float CuiMissionManager::getTimeOut() { return s_timeOut; }
const NetworkId &CuiMissionManager::getAcceptMissionId() { return s_acceptMission.missionData; }
const NetworkId &CuiMissionManager::getRemoveMissionId() { return s_removeMission.missionData; }

void CuiMissionManager::resetForTest()
{
    s_boxWaitingList = s_boxWaitingDetails = s_boxWaitingAccept = s_boxWaitingRemove = s_boxConfirmAccept = s_boxConfirmRemove = nullptr;
    s_acceptMission = MissionId();
    s_removeMission = MissionId();
    s_sequenceRequestDetails = s_sequenceWaitingRemove = s_sequenceWaitingAccept = s_sequenceRequestList = 0;
    s_waitingType = W_none;
    s_timeOut = 1.0f;
    s_mission = nullptr;
    s_current = 0;
    s_missionTerminalId = NetworkId();
    for (int i = 0; i < L_count; ++i)
        s_missions[i].clear();
}
