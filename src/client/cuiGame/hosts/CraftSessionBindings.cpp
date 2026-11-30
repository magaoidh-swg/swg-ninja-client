// CraftSessionBindings.cpp -- see CraftSessionBindings.h.
#include "CraftSessionBindings.h"

#include "CraftMessages.h"
#include "ControllerWireBridge.h"
#include "CreatureBuildingExternals.h"
#include "CuiCraftManager.h"
#include "CuiCraftMessages.h"
#include "DraftSchematicManager.h"
#include "ManufactureSchematicObject.h"
#include "MessageQueueCraftFillSlot.h"
#include "Transceiver.h"

namespace
{
    bool s_installed = false;
    void (*s_previous)(ClientController &, int, const MessageQueue::Data *) = nullptr;
    ControllerWireBridge::PayloadEncoder s_previousEncoder = nullptr;
    // the bridge has one encoder slot that encoders chain by hand: once linked, the craft encoder stays in the chain (a pass-through after remove when
    // another encoder was linked on top of it) and is never linked twice
    bool s_encoderChained = false;

    // Original ControllerMessageFactory packers
    // The payload codecs have been differential-tested
    // against these machine-code functions; adapt the actual queue objects.
    std::shared_ptr<ControllerMessageData> encodeCraftMessage(const ControllerSendRequest &request)
    {
        if (!s_installed)
            return s_previousEncoder ? s_previousEncoder(request) : nullptr;
        switch (request.message)
        {
        case 0x107:
            if (const MessageQueueCraftFillSlot *const m = dynamic_cast<const MessageQueueCraftFillSlot *>(request.data))
            {
                std::shared_ptr<CraftFillSlotData> data(new CraftFillSlotData);
                data->ingredient = m->getIngredient().getValue();
                data->slot = static_cast<uint32_t>(m->getSlot());
                data->option = static_cast<uint32_t>(m->getOption());
                data->sequence = m->getSequence();
                return data;
            }
            return nullptr;
        case 0x108:
            if (const MessageQueueCraftEmptySlot *const m = dynamic_cast<const MessageQueueCraftEmptySlot *>(request.data))
            {
                std::shared_ptr<CraftEmptySlotData> data(new CraftEmptySlotData);
                data->slot = static_cast<uint32_t>(m->getSlot());
                data->container = m->getContainer().getValue();
                data->sequence = m->getSequence();
                return data;
            }
            return nullptr;
        case 0x106:
            if (const MessageQueueCraftExperiment *const m = dynamic_cast<const MessageQueueCraftExperiment *>(request.data))
            {
                std::shared_ptr<CraftExperimentData> data(new CraftExperimentData);
                data->sequence = m->getSequence();
                for (const auto &entry : m->getExperiments())
                {
                    CraftExperimentData::Attribute attribute;
                    attribute.attribute = static_cast<uint32_t>(entry.first);
                    attribute.points = static_cast<uint32_t>(entry.second);
                    data->attributes.push_back(attribute);
                }
                return data;
            }
            return nullptr;
        case 0x15a:
            if (const MessageQueueCraftCustomization *const m = dynamic_cast<const MessageQueueCraftCustomization *>(request.data))
            {
                std::shared_ptr<CraftCustomizationData> data(new CraftCustomizationData);
                data->name.assign(m->getName().begin(), m->getName().end());
                // The 2005 packer reads a byte at queue object +0x10 (appearance)
                // and a dword at +0x20 (item count), in that order.
                data->flag = static_cast<uint8_t>(m->getAppearance());
                data->appearanceIndex = static_cast<uint32_t>(m->getItemCount());
                for (const auto &entry : m->getCustomizations())
                {
                    CraftCustomizationData::Property property;
                    property.index = static_cast<uint32_t>(entry.first);
                    property.value = static_cast<uint32_t>(entry.second);
                    data->properties.push_back(property);
                }
                return data;
            }
            return nullptr;
        default:
            return s_previousEncoder ? s_previousEncoder(request) : nullptr;
        }
    }

    void controllerMessage(ClientController &controller, int message, const MessageQueue::Data *data)
    {
        if (CraftSessionBindings::handleControllerMessage(message, data))
            return;
        if (s_previous)
            s_previous(controller, message, data);
    }

    // ManufactureSchematicObject::Messages::ChangeSignal -> the pages' own tag
    struct ChangeForwarder
    {
        void onChange(const ManufactureSchematicObject &manufactureSchematic)
        {
            MessageDispatch::Transceiver<const ManufactureSchematicObject &, CraftMessages::ManufactureSchematicChanged> transceiver;
            transceiver.emitMessage(manufactureSchematic);
        }
    };
    ChangeForwarder s_changeForwarder;
    MessageDispatch::Callback s_callback;

    // DraftSchematicManager::Messages::Changed -> CraftMessages::DraftSchematicsChanged (the payload is the player creature)
    void draftSchematicsChanged(const void *playerCreature)
    {
        if (!playerCreature)
            return;
        MessageDispatch::Transceiver<const CreatureObject &, CraftMessages::DraftSchematicsChanged> transceiver;
        transceiver.emitMessage(*static_cast<const CreatureObject *>(playerCreature));
    }

    // the slot payload of the wire (name, optional flag, options, hardpoint / resource string) into the slot record the draft page and CuiCraftManager keep
    DraftSlot convertSlot(const DraftSlotEntry &entry)
    {
        DraftSlot slot;
        slot.name = StringId(entry.name.table, entry.name.text);
        slot.optional = entry.flag != 0;
        slot.hardpoint = entry.resource;
        for (const DraftSlotEntry::Option &option : entry.options)
        {
            DraftSlotOption converted;
            converted.name = StringId(option.name.table, option.name.text);
            converted.ingredient = option.text;
            converted.type = static_cast<Crafting::IngredientType>(option.type);
            converted.amountNeeded = static_cast<int>(option.value);
            slot.options.push_back(converted);
        }
        return slot;
    }
}

CraftDraftSchematicsMessage CraftSessionBindings::convert(const DraftSchematicsData &wire)
{
    CraftDraftSchematicsMessage message;
    message.tool = NetworkId(wire.tool);                                         // +0x10 of MessageQueueDraftSchematics
    for (const DraftSchematicsData::Schematic &schematic : wire.schematics)
        message.schematics.push_back(CraftDraftEntry(schematic.serverCrc, schematic.sharedCrc, schematic.category));
    return message;
}

CraftDraftSlotsMessage CraftSessionBindings::convert(const DraftSlotsData &wire)
{
    CraftDraftSlotsMessage message;
    message.tool = NetworkId(wire.tool);                                         // +0x10
    message.manufactureSchematic = NetworkId(wire.manufactureSchematic);        // +0x18
    message.prototype = NetworkId(wire.prototype);                               // +0x20
    message.canManufacture = wire.canManufacture != 0;                           // +0x2c
    for (const DraftSlotEntry &entry : wire.slots)
        message.slots.push_back(convertSlot(entry));
    return message;
}

CraftGenericIntResponse CraftSessionBindings::convert(const GenericIntResponseData &wire)
{
    return CraftGenericIntResponse(static_cast<int>(wire.request), static_cast<int>(wire.value), wire.sequence);   // +4 request id, +8 response, +0xc sequence id
}

bool CraftSessionBindings::handleControllerMessage(int message, const MessageQueue::Data *data)
{
    switch (message)
    {
    case 0x102:
        if (const DraftSchematicsData *const wire = MessageQueueWirePayload::payloadOf<DraftSchematicsData>(data))
            CuiCraftManager::receiveDraftSchematics(convert(*wire));
        return true;
    case 0x103:
        if (const DraftSlotsData *const wire = MessageQueueWirePayload::payloadOf<DraftSlotsData>(data))
            CuiCraftManager::receiveDraftSlots(convert(*wire));
        return true;
    case 0x10c:
        if (const GenericIntResponseData *const wire = MessageQueueWirePayload::payloadOf<GenericIntResponseData>(data))
            CuiCraftManager::receiveGenericResponse(convert(*wire));
        return true;
    case 0x113:
        if (const GenericIntResponseData *const wire = MessageQueueWirePayload::payloadOf<GenericIntResponseData>(data))
            CuiCraftManager::receiveExperimentResult(convert(*wire));
        return true;
    case 0x1be:
        if (const GenericIntResponseData *const wire = MessageQueueWirePayload::payloadOf<GenericIntResponseData>(data))
            CuiCraftManager::receiveNextCraftingStageResult(convert(*wire));
        return true;
    case 0x1c2:
        if (const GenericByteValueData *const wire = MessageQueueWirePayload::payloadOf<GenericByteValueData>(data))
            CuiCraftManager::receiveSessionEnded(wire->value != 0);
        return true;
    default:
        return false;
    }
}

void CraftSessionBindings::install()
{
    if (s_installed)
        return;
    if (!s_encoderChained)
    {
        s_previousEncoder = ControllerWireBridge::setAdditionalPayloadEncoder(&encodeCraftMessage);
        s_encoderChained = true;
    }
    CreatureBuildingExternals::Hooks &hooks = CreatureBuildingExternals::hooks();
    if (hooks.clientControllerMessage != &controllerMessage)
    {
        s_previous = hooks.clientControllerMessage;
        hooks.clientControllerMessage = &controllerMessage;
    }
    s_callback.connect(s_changeForwarder, &ChangeForwarder::onChange, static_cast<ManufactureSchematicObject::Messages::ChangeSignal *>(nullptr));
    DraftSchematicManager::setChangedHook(&draftSchematicsChanged);
    s_installed = true;
}

void CraftSessionBindings::remove()
{
    if (!s_installed)
        return;
    if (ControllerWireBridge::getAdditionalPayloadEncoder() == &encodeCraftMessage)
    {
        ControllerWireBridge::setAdditionalPayloadEncoder(s_previousEncoder);
        s_previousEncoder = nullptr;
        s_encoderChained = false;
    }
    CreatureBuildingExternals::Hooks &hooks = CreatureBuildingExternals::hooks();
    if (hooks.clientControllerMessage == &controllerMessage)
        hooks.clientControllerMessage = s_previous;
    s_previous = nullptr;
    s_callback.disconnect(s_changeForwarder, &ChangeForwarder::onChange, static_cast<ManufactureSchematicObject::Messages::ChangeSignal *>(nullptr));
    DraftSchematicManager::setChangedHook(nullptr);
    s_installed = false;
}

bool CraftSessionBindings::isInstalled() { return s_installed; }
