// MessageQueueCraftFillSlot.h -- the controller message payload "put this ingredient into schematic slot N" (CM_fillSchematicSlotMessage 0x107).
//
#ifndef SWG_CLIENT_GAME_MANUFACTURE_MESSAGEQUEUECRAFTFILLSLOT_H
#define SWG_CLIENT_GAME_MANUFACTURE_MESSAGEQUEUECRAFTFILLSLOT_H

#include "MessageQueue.h"
#include "NetworkId.h"

#include <cstdint>

class MessageQueueCraftFillSlot : public MessageQueue::Data
{
public:
    MessageQueueCraftFillSlot(const NetworkId &ingredient, int slot, int option, uint8_t sequence)
        : m_ingredient(ingredient), m_slot(slot), m_option(option), m_sequence(sequence) {}
    virtual ~MessageQueueCraftFillSlot() {}

    const NetworkId &getIngredient() const { return m_ingredient; }   // +8
    int getSlot() const { return m_slot; }                            // +0x10
    int getOption() const { return m_option; }                        // +0x14
    uint8_t getSequence() const { return m_sequence; }                // +0x18

private:
    MessageQueueCraftFillSlot(const MessageQueueCraftFillSlot &);
    MessageQueueCraftFillSlot &operator=(const MessageQueueCraftFillSlot &);

    NetworkId m_ingredient;
    int m_slot;
    int m_option;
    uint8_t m_sequence;
};

#endif
