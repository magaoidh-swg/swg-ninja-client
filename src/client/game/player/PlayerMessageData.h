// PlayerMessageData.h -- the controller message payloads the PlayerCreatureController creates itself (client to server).
//
#ifndef SWG_CLIENT_GAME_PLAYER_PLAYERMESSAGEDATA_H
#define SWG_CLIENT_GAME_PLAYER_PLAYERMESSAGEDATA_H

#include "MessageQueue.h"
#include "NetworkId.h"
#include "Unicode.h"

#include <cstdint>

class MessageQueueDataIntResponse : public MessageQueue::Data
{
public:
    explicit MessageQueueDataIntResponse(int value) : m_value(value) {}
    virtual ~MessageQueueDataIntResponse() {}
    int getValue() const { return m_value; }

private:
    int m_value;   // +4
};

class MessageQueueCommandQueueEnqueue : public MessageQueue::Data
{
public:
    MessageQueueCommandQueueEnqueue(uint32_t sequenceId, uint32_t commandHash, const NetworkId &targetId, const Unicode::String &params)
        : m_sequenceId(sequenceId), m_commandHash(commandHash), m_targetId(targetId), m_params(params)
    {
    }
    virtual ~MessageQueueCommandQueueEnqueue() {}
    uint32_t getSequenceId() const { return m_sequenceId; }
    uint32_t getCommandHash() const { return m_commandHash; }
    const NetworkId &getTargetId() const { return m_targetId; }
    const Unicode::String &getParams() const { return m_params; }

private:
    uint32_t m_sequenceId;       // +4
    uint32_t m_commandHash;      // +8
    NetworkId m_targetId;        // +0x10
    Unicode::String m_params;    // +0x18
};

class MessageQueueCommandQueueRemove : public MessageQueue::Data
{
public:
    explicit MessageQueueCommandQueueRemove(uint32_t sequenceId) : m_sequenceId(sequenceId), m_timer(0.0f), m_flags(0), m_state(0) {}
    // the server's answer (wire unpack): the command with that sequence id left the queue; PlayerCreatureController::handleMessage case 0x117 reads
    // the four values through the getters: sequence id / timer (float) / flags (= status) / state (= status detail)
    MessageQueueCommandQueueRemove(uint32_t sequenceId, float timer, uint32_t flags, uint32_t state) : m_sequenceId(sequenceId), m_timer(timer), m_flags(flags), m_state(state) {}
    virtual ~MessageQueueCommandQueueRemove() {}
    uint32_t getSequenceId() const { return m_sequenceId; }
    float getTimer() const { return m_timer; }
    uint32_t getFlags() const { return m_flags; }
    uint32_t getState() const { return m_state; }

private:
    uint32_t m_sequenceId;       // +4
    float m_timer;               // +8
    uint32_t m_flags;            // +0xc
    uint32_t m_state;            // +0x10
};

// the two floats the message 3 (pointer / joystick axes) carries: realAlter adds +4 to the strafe input and +8 to the forward input
class MessageQueueDataInputAxes : public MessageQueue::Data
{
public:
    MessageQueueDataInputAxes(float strafe, float forward) : m_strafe(strafe), m_forward(forward) {}
    virtual ~MessageQueueDataInputAxes() {}
    float getStrafe() const { return m_strafe; }
    float getForward() const { return m_forward; }

private:
    float m_strafe;    // +4
    float m_forward;   // +8
};

#endif
