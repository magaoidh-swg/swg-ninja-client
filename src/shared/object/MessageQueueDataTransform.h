// MessageQueueDataTransform.h -- the two controller message payloads that NetworkController dispatches (net update of an object's transform).
//
#ifndef SWG_SHARED_OBJECT_MESSAGEQUEUEDATATRANSFORM_H
#define SWG_SHARED_OBJECT_MESSAGEQUEUEDATATRANSFORM_H

#include "MessageQueue.h"
#include "NetworkId.h"
#include "Transform.h"

#include <cstdint>

class MessageQueueDataTransform : public MessageQueue::Data
{
public:
    MessageQueueDataTransform(uint32_t syncStamp, const Transform &transform, uint32_t sequenceNumber)
        : m_syncStamp(syncStamp), m_transform(transform), m_sequenceNumber(sequenceNumber)
    {
    }
    virtual ~MessageQueueDataTransform() {}

    uint32_t getSyncStamp() const { return m_syncStamp; }
    const Transform &getTransform() const { return m_transform; }
    uint32_t getSequenceNumber() const { return m_sequenceNumber; }

private:
    uint32_t m_syncStamp;
    Transform m_transform;
    uint32_t m_sequenceNumber;
};

class MessageQueueDataTransformWithParent : public MessageQueue::Data
{
public:
    MessageQueueDataTransformWithParent(uint32_t syncStamp, const NetworkId &parent, const Transform &transform, uint32_t sequenceNumber)
        : m_syncStamp(syncStamp), m_parent(parent), m_transform(transform), m_sequenceNumber(sequenceNumber)
    {
    }
    virtual ~MessageQueueDataTransformWithParent() {}

    uint32_t getSyncStamp() const { return m_syncStamp; }
    const NetworkId &getParent() const { return m_parent; }
    const Transform &getTransform() const { return m_transform; }
    uint32_t getSequenceNumber() const { return m_sequenceNumber; }

private:
    uint32_t m_syncStamp;
    NetworkId m_parent;
    Transform m_transform;
    uint32_t m_sequenceNumber;
};

#endif
