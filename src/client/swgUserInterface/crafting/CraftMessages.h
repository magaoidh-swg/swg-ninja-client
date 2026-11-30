// CraftMessages.h -- the message identifiers (MessageDispatch::Transceiver<Payload, Tag>) the crafting pages listen to.
//
#ifndef SWG_CLIENT_SWGUSERINTERFACE_CRAFTING_CRAFTMESSAGES_H
#define SWG_CLIENT_SWGUSERINTERFACE_CRAFTING_CRAFTMESSAGES_H

#include "CuiCraftManager.h"
#include "DraftSchematicInfo.h"
#include "Transceiver.h"

#include <cstdint>
#include <vector>

class CreatureObject;
class ManufactureSchematicObject;

// Package (CuiCraftManager reconstructed): the tags are the real CuiCraftManager::Messages types and CraftDraftEntry is defined by CuiCraftMessages.h (included by
// CuiCraftManager.h).  The aliases keep every receiver of the crafting pages unchanged.
namespace CraftMessages
{
    typedef CuiCraftManager::Messages::StageChange StageChange;                          // payload: the new crafting stage (1 draft, 2 assembly, 3 / 4 summary ...)
    typedef CuiCraftManager::Messages::Assembling Assembling;
    typedef CuiCraftManager::Messages::DoneAssembling DoneAssembling;
    typedef CuiCraftManager::Messages::SessionEnded SessionEnded;
    typedef CuiCraftManager::Messages::SlotTransferStatusChanged SlotTransferStatusChanged;
    typedef CuiCraftManager::Messages::DraftSlotsReceived DraftSlotsReceived;
    typedef CuiCraftManager::Messages::DraftSchematicsReceived DraftSchematicsReceived;
    struct DraftSchematicsChanged { typedef CreatureObject Message; };      // DraftSchematicManager::Messages::Changed
    // ManufactureSchematicObject::Messages::ChangeSignal is an incomplete type outside ManufactureSchematicObject.cpp, so it cannot be used as a global receiver key from here;
    // the emitter (the integrator) forwards it to this tag.
    struct ManufactureSchematicChanged { typedef ManufactureSchematicObject Message; };

    typedef MessageDispatch::Transceiver<const int &, StageChange> StageChangeTransceiver;
    typedef MessageDispatch::Transceiver<const int &, Assembling> AssemblingTransceiver;
    typedef MessageDispatch::Transceiver<const int &, DoneAssembling> DoneAssemblingTransceiver;
    typedef MessageDispatch::Transceiver<const bool &, SessionEnded> SessionEndedTransceiver;
    typedef MessageDispatch::Transceiver<const bool &, SlotTransferStatusChanged> SlotTransferStatusChangedTransceiver;
    typedef MessageDispatch::Transceiver<const std::vector<DraftSlot> &, DraftSlotsReceived> DraftSlotsReceivedTransceiver;
    typedef MessageDispatch::Transceiver<const std::vector<CraftDraftEntry> &, DraftSchematicsReceived> DraftSchematicsReceivedTransceiver;
    typedef MessageDispatch::Transceiver<const CreatureObject &, DraftSchematicsChanged> DraftSchematicsChangedTransceiver;
    typedef MessageDispatch::Transceiver<const ManufactureSchematicObject &, ManufactureSchematicChanged> ManufactureSchematicChangedTransceiver;
}

#endif
