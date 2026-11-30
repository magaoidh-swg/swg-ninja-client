// MessageQueueDataCreature.h -- the two controller message payloads the creature controllers create / read themselves.
//
#ifndef SWG_CLIENT_GAME_OBJECT_MESSAGEQUEUEDATACREATURE_H
#define SWG_CLIENT_GAME_OBJECT_MESSAGEQUEUEDATACREATURE_H

#include "MessageQueue.h"
#include "NetworkId.h"
#include "Vector.h"

#include <cstdint>
#include <string>

class MessageQueueDataId : public MessageQueue::Data
{
public:
    explicit MessageQueueDataId(const NetworkId &id) : m_id(id) {}
    virtual ~MessageQueueDataId() {}
    const NetworkId &getId() const { return m_id; }

private:
    NetworkId m_id;
};

class MessageQueueDataPosture : public MessageQueue::Data
{
public:
    MessageQueueDataPosture(uint8_t posture, bool isClientImmediate) : m_posture(posture), m_isClientImmediate(isClientImmediate) {}
    virtual ~MessageQueueDataPosture() {}
    uint8_t getPosture() const { return m_posture; }
    bool getIsClientImmediate() const { return m_isClientImmediate; }

private:
    uint8_t m_posture;          // +4
    bool m_isClientImmediate;   // +5
};

// the Animation (0xf2) payload: the animation action name the server asks the creature to play (CreatureController::handleMessage 0xf2 reads the string at +4 and hands it
// to TransformAnimationResolver::playAction)
class MessageQueueDataAnimation : public MessageQueue::Data
{
public:
    explicit MessageQueueDataAnimation(const std::string &action) : m_action(action) {}
    virtual ~MessageQueueDataAnimation() {}
    const std::string &getAction() const { return m_action; }

private:
    std::string m_action;
};

// the payloads of the other messages CreatureController::handleMessage reads.  Members keep the original order (the class layouts are those of the
// MessageQueue classes: +4 the first member).
//   MessageQueueSitOnObject (0x13b, wire unpack): +8 NetworkId (the cell the position is in; invalid in the world), +0x10 three floats (the
//                           position of the chair the server seated the creature on); the controller passes both
//   MessageQueueGenericValueType<int> (0x166 music flourish, +4 the flourish id) -> PlayerMusicManager::queueFlourish(creature, id)
//   AddBuff (0x229): +4 the modifier id (crc), +8 the duration (a float) -> CuiModifierManager::addModifier; RemoveBuff (0x22a): +4 the modifier id
//                    CuiModifierManager::removeModifier
class MessageQueueDataSitOnObject : public MessageQueue::Data
{
public:
    MessageQueueDataSitOnObject(const NetworkId &cell, const Vector &position) : m_cell(cell), m_position(position) {}
    virtual ~MessageQueueDataSitOnObject() {}
    const NetworkId &getCell() const { return m_cell; }
    const Vector &getPosition() const { return m_position; }

private:
    NetworkId m_cell;      // +8
    Vector m_position;     // +0x10
};

class MessageQueueDataInt : public MessageQueue::Data
{
public:
    explicit MessageQueueDataInt(int value) : m_value(value) {}
    virtual ~MessageQueueDataInt() {}
    int getValue() const { return m_value; }

private:
    int m_value;   // +4
};

class MessageQueueDataAddBuff : public MessageQueue::Data
{
public:
    MessageQueueDataAddBuff(uint32_t modifierId, float duration) : m_modifierId(modifierId), m_duration(duration) {}
    virtual ~MessageQueueDataAddBuff() {}
    uint32_t getModifierId() const { return m_modifierId; }
    float getDuration() const { return m_duration; }

private:
    uint32_t m_modifierId;   // +4
    float m_duration;        // +8
};

class MessageQueueDataRemoveBuff : public MessageQueue::Data
{
public:
    explicit MessageQueueDataRemoveBuff(uint32_t modifierId) : m_modifierId(modifierId) {}
    virtual ~MessageQueueDataRemoveBuff() {}
    uint32_t getModifierId() const { return m_modifierId; }

private:
    uint32_t m_modifierId;   // +4
};

#endif
