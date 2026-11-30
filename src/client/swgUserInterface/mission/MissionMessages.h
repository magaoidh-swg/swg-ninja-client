// MissionMessages.h -- the network messages of the mission terminal that CuiMissionManager sends and receives: PopulateMissionBrowserMessage (a game message) and the
// MessageQueue payloads MessageQueueMissionListRequest / DetailsRequest / GenericRequest (sent through the player controller) and MessageQueueMissionDetailsResponse /
// GenericResponse (received).
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_MISSION_MISSIONMESSAGES_H
#define SWG_CLIENT_SWGUSERINTERFACE_MISSION_MISSIONMESSAGES_H

#include "AutoByteStream.h"
#include "ControllerPayloads.h"
#include "GameNetworkMessage.h"
#include "MessageQueue.h"
#include "MessageQueueDataCreature.h"
#include "NetworkId.h"
#include "NetworkIdArchive.h"
#include "ObjControllerMessages.h"

#include <cstdint>
#include <memory>
#include <vector>

// controller message ids (GameControllerMessage.def of the 2005 client): CM_missionListRequest .. CM_missionAbort
namespace MissionControllerMessage
{
    const int ListRequest = 0xf5;         // MessageQueueMissionListRequest
    const int ListResponse = 0xf6;        // not used by the 2005 browser: the list arrives as PopulateMissionBrowserMessage plus the mission objects
    const int DetailsRequest = 0xf7;      // MessageQueueMissionDetailsRequest
    const int DetailsResponse = 0xf8;     // MessageQueueMissionDetailsResponse
    const int AcceptRequest = 0xf9;       // MessageQueueMissionGenericRequest
    const int AcceptResponse = 0xfa;      // MessageQueueMissionGenericResponse
    const int RemoveRequest = 0xfb;       // MessageQueueMissionGenericRequest (not sent by the 2005 manager)
    const int RemoveResponse = 0xfc;      // MessageQueueMissionGenericResponse
    const int Abort = 0x142;              // MessageQueueNetworkId (request and response)
}

// "PopulateMissionBrowserMessage": the NetworkIds of the mission objects the terminal put into the player's mission bag
class PopulateMissionBrowserMessage : public GameNetworkMessage
{
public:
    static constexpr const char *kMessageName = "PopulateMissionBrowserMessage";
    explicit PopulateMissionBrowserMessage(const std::vector<NetworkId> &missions);
    explicit PopulateMissionBrowserMessage(Archive::ReadIterator &source);
    const std::vector<NetworkId> &getMissions() const { return m_missions.get(); }

private:
    void init() { addVariable(m_missions); }
    Archive::AutoArray<NetworkId> m_missions;                                              // +0x38
};

class MessageQueueMissionListRequest : public MessageQueue::Data
{
public:
    enum Flags { F_mineOnly = 1 };
    MessageQueueMissionListRequest(const NetworkId &terminal, uint8_t flags, uint8_t sequenceId)
    : m_flags(flags), m_sequenceId(sequenceId), m_terminal(terminal) {}
    virtual ~MessageQueueMissionListRequest() {}
    uint8_t getFlags() const { return m_flags; }                                           // +4
    uint8_t getSequenceId() const { return m_sequenceId; }                                 // +5
    const NetworkId &getTerminalId() const { return m_terminal; }                          // +8

private:
    uint8_t m_flags;
    uint8_t m_sequenceId;
    NetworkId m_terminal;
};

class MessageQueueMissionDetailsRequest : public MessageQueue::Data
{
public:
    MessageQueueMissionDetailsRequest(const NetworkId &mission, const NetworkId &terminal, uint8_t sequenceId)
    : m_mission(mission), m_terminal(terminal), m_sequenceId(sequenceId) {}
    virtual ~MessageQueueMissionDetailsRequest() {}
    const NetworkId &getMissionId() const { return m_mission; }                            // +8
    const NetworkId &getTerminalId() const { return m_terminal; }                          // +0x10
    uint8_t getSequenceId() const { return m_sequenceId; }                                 // +0x18

private:
    NetworkId m_mission;
    NetworkId m_terminal;
    uint8_t m_sequenceId;
};

class MessageQueueMissionGenericRequest : public MessageQueue::Data
{
public:
    MessageQueueMissionGenericRequest(const NetworkId &mission, const NetworkId &terminal, uint8_t sequenceId)
    : m_mission(mission), m_terminal(terminal), m_sequenceId(sequenceId) {}
    virtual ~MessageQueueMissionGenericRequest() {}
    const NetworkId &getMissionId() const { return m_mission; }                            // *(+4)
    const NetworkId &getTerminalId() const { return m_terminal; }                          // *(+8)
    uint8_t getSequenceId() const { return m_sequenceId; }                                 // +0xc

private:
    NetworkId m_mission;
    NetworkId m_terminal;
    uint8_t m_sequenceId;
};

class MessageQueueMissionDetailsResponse : public MessageQueue::Data
{
public:
    explicit MessageQueueMissionDetailsResponse(const MissionDetailsResponseData &data) : m_data(data) {}
    virtual ~MessageQueueMissionDetailsResponse() {}
    uint8_t getSequenceId() const { return m_data.sequence; }
    const MissionDetailsResponseData &getData() const { return m_data; }

private:
    MissionDetailsResponseData m_data;
};

class MessageQueueMissionGenericResponse : public MessageQueue::Data
{
public:
    explicit MessageQueueMissionGenericResponse(const MissionGenericResponseData &data) : m_data(data) {}
    virtual ~MessageQueueMissionGenericResponse() {}
    uint8_t getSequenceId() const { return m_data.sequence; }
    bool getSuccess() const { return m_data.success != 0; }
    NetworkId getMissionId() const { return NetworkId(m_data.mission); }

private:
    MissionGenericResponseData m_data;
};

// The abort request / response payload of the original (MessageQueueNetworkId, constructor) is the reconstruction's MessageQueueDataId.
typedef MessageQueueDataId MessageQueueNetworkId;

namespace MissionWire
{
    // The ObjController message of one of the requests (ids 0xf5 / 0xf7 / 0xf9 / 0x142) the way the player controller conclude hands it to GameNetwork::send: the
    // flags are 0x23 (send + reliable + the client command bit, as the object menu request of the captures).  Null for any other id or a payload of the wrong class.
    std::unique_ptr<ObjControllerMessage> buildRequest(int64_t actorId, int message, const MessageQueue::Data *data);

    // The MessageQueue payload of a received controller message (ids 0xf8 / 0xfa / 0xfc / 0x142), null for any other id.  Ownership goes to the caller.
    MessageQueue::Data *makeResponseData(const ObjControllerMessage &message);
}

#endif
