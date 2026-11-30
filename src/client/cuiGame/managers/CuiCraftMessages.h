// CuiCraftMessages.h -- the controller message payloads CuiCraftManager sends to the server, in their in-memory (MessageQueue::Data) form, and the three messages it receives.
//
#ifndef SWG_CLIENT_CUIGAME_MANAGERS_CUICRAFTMESSAGES_H
#define SWG_CLIENT_CUIGAME_MANAGERS_CUICRAFTMESSAGES_H

#include "DraftSchematicInfo.h"
#include "MessageQueue.h"
#include "NetworkId.h"
#include "Unicode.h"

#include <cstdint>
#include <map>
#include <utility>
#include <vector>

// One entry of the draft schematic list CuiCraftManager keeps (12 byte elements): the pair of crcs of the schematic and the category bit mask it is listed under.
struct CraftDraftEntry
{
    uint32_t serverCrc;      // +0
    uint32_t sharedCrc;      // +4
    uint32_t categories;     // +8  Crafting::CraftingType bit mask
    CraftDraftEntry() : serverCrc(0), sharedCrc(0), categories(0) {}
    CraftDraftEntry(uint32_t s, uint32_t sh, uint32_t c) : serverCrc(s), sharedCrc(sh), categories(c) {}
};

// ---- received -----------------------------------------------------------------------------------------------------------------------------------------------------
struct CraftDraftSchematicsMessage          // MessageQueueDraftSchematics
{
    NetworkId tool;                                  // +0x10
    std::vector<CraftDraftEntry> schematics;         // +4
};

struct CraftDraftSlotsMessage               // MessageQueueDraftSlots
{
    CraftDraftSlotsMessage() : canManufacture(true) {}
    NetworkId tool;                                  // +0x10
    NetworkId manufactureSchematic;                  // +0x18
    NetworkId prototype;                             // +0x20
    std::vector<DraftSlot> slots;                    // +4
    bool canManufacture;                             // +0x2C
};

struct CraftGenericIntResponse              // MessageQueueGenericIntResponse
{
    CraftGenericIntResponse() : requestId(0), response(0), sequenceId(0) {}
    CraftGenericIntResponse(int request, int value, uint8_t sequence) : requestId(request), response(value), sequenceId(sequence) {}
    int requestId;                                   // +4
    int response;                                    // +8
    uint8_t sequenceId;                              // +0xC
};

// ---- sent ---------------------------------------------------------------------------------------------------------------------------------------------------------
class MessageQueueCraftEmptySlot : public MessageQueue::Data      // id 0x108
{
public:
    MessageQueueCraftEmptySlot(int slot, const NetworkId &container, uint8_t sequence) : m_slot(slot), m_container(container), m_sequence(sequence) {}
    virtual ~MessageQueueCraftEmptySlot() {}
    int getSlot() const { return m_slot; }
    const NetworkId &getContainer() const { return m_container; }
    uint8_t getSequence() const { return m_sequence; }

private:
    int m_slot;
    NetworkId m_container;
    uint8_t m_sequence;
};

class MessageQueueCraftExperiment : public MessageQueue::Data    // id 0x106
{
public:
    typedef std::vector<std::pair<int, int> > ExperimentVector;
    explicit MessageQueueCraftExperiment(uint8_t sequence) : m_experiments(), m_totalPoints(0), m_sequence(sequence) {}
    virtual ~MessageQueueCraftExperiment() {}
    const ExperimentVector &getExperiments() const { return m_experiments; }
    int getTotalPoints() const { return m_totalPoints; }
    uint8_t getSequence() const { return m_sequence; }
    void addExperiment(int attribute, int points)     // the appends of (points > 0 only; the total grows by the points)
    {
        m_experiments.push_back(std::make_pair(attribute, points));
        m_totalPoints += points;
    }

private:
    ExperimentVector m_experiments;   // +4
    int m_totalPoints;                // +0x10
    uint8_t m_sequence;               // +0x14
};

class MessageQueueCraftCustomization : public MessageQueue::Data   // id 0x15A
{
public:
    // the original's +0x14 is an insertion-ordered vector of (index, value) pairs (12 bytes up to +0x20; the packer walks it in order and keeps
    // repeated indexes), not a map
    typedef std::vector<std::pair<int, int> > CustomizationMap;
    MessageQueueCraftCustomization() : m_name(), m_appearance(-1), m_customizations(), m_itemCount(1) {}
    virtual ~MessageQueueCraftCustomization() {}
    const Unicode::String &getName() const { return m_name; }
    void setName(const Unicode::String &name) { m_name = name; }
    int getAppearance() const { return m_appearance; }
    void setAppearance(int appearance) { m_appearance = appearance; }
    const CustomizationMap &getCustomizations() const { return m_customizations; }
    void addCustomization(int index, int value) { m_customizations.push_back(std::make_pair(index, value)); }
    int getItemCount() const { return m_itemCount; }
    void setItemCount(int count) { m_itemCount = count; }

private:
    Unicode::String m_name;               // +4
    int m_appearance;                     // +0x10
    CustomizationMap m_customizations;    // +0x14
    int m_itemCount;                      // +0x20
};

#endif
