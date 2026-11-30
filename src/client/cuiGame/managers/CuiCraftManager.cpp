#include "CuiCraftManager.h"

#include "ClientObject.h"
#include "Crc.h"
#include "CuiCraftManagerHost.h"
#include "CuiInventoryManager.h"
#include "CuiManagersHost.h"
#include "CuiMessageBox.h"
#include "CuiStringIdsCraft.h"
#include "CuiSystemMessageManager.h"
#include "Emitter.h"
#include "Fatal.h"
#include "GameObjectTypes.h"
#include "ManufactureSchematicObject.h"
#include "Message.h"
#include "NetworkIdManager.h"
#include "Receiver.h"
#include "TangibleObject.h"
#include "Transceiver.h"
#include "UnicodeUtils.h"

#include <cstdio>
#include <map>
#include "../../../shared/foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

namespace
{
    using MessageDispatch::Transceiver;
    typedef CuiCraftManagerHost::BoxHandle BoxHandle;

    bool s_installed = false;

    // the command crcs (Crc::normalizeAndCalculate of the command names)
    struct Commands
    {
        uint32_t requestCraftingSession;
        uint32_t cancelCraftingSession;
        uint32_t restartCraftingSession;
        uint32_t selectDraftSchematic;
        uint32_t nextCraftingStage;
        uint32_t createPrototype;
        uint32_t createManfSchematic;
        Commands()
        : requestCraftingSession(Crc::normalizeAndCalculate("requestCraftingSession")),
          cancelCraftingSession(Crc::normalizeAndCalculate("cancelCraftingSession")),
          restartCraftingSession(Crc::normalizeAndCalculate("restartCraftingSession")),
          selectDraftSchematic(Crc::normalizeAndCalculate("selectDraftSchematic")),
          nextCraftingStage(Crc::normalizeAndCalculate("nextCraftingStage")),
          createPrototype(Crc::normalizeAndCalculate("createPrototype")),
          createManfSchematic(Crc::normalizeAndCalculate("createManfSchematic"))
        {
        }
    };
    const Commands &commands()
    {
        static const Commands s_commands;
        return s_commands;
    }

    // the message ids of the controller messages (CM_*): the empty slot (0x108), the experiment (0x106), the customization data (0x15A); the responses are dispatched by the caller
    const int cm_experimentMessage = 0x106;
    const int cm_fillSchematicSlotMessage = 0x107;
    const int cm_emptySchematicSlotMessage = 0x108;
    const int cm_createPrototype = 0x10a;
    const int cm_createManfSchematic = 0x10b;
    const int cm_requestCraftingSession = 0x10f;
    const int cm_restartCraftingSession = 0x111;
    const int cm_setCustomizationData = 0x15a;

    // CraftingStage values
    const int cs_none = 0, cs_selectDraftSchematic = 1, cs_assembly = 2, cs_experiment = 3, cs_customize = 4, cs_finish = 5;
    // CraftingResult: -1 internal failure, 0 .. 8, 4 = success, 8 = critical failure
    const int cr_success = 4, cr_criticalFailure = 8;

    // ---------------------------------------------------------------------------------------------------------------------------------------- the error code map
    // map<int, const StringId *> of the 27 codes (the code is the absolute value of the negative assembly response)
    typedef std::map<int, const StringId *> ErrorMap;
    const ErrorMap &errorMap()
    {
        static ErrorMap s_map;
        if (s_map.empty())
        {
            s_map[1] = &CuiStringIdsCraft::err_no_owner();
            s_map[2] = &CuiStringIdsCraft::err_not_assembly_stage();
            s_map[3] = &CuiStringIdsCraft::err_not_customize_stage();
            s_map[4] = &CuiStringIdsCraft::err_no_draft_schematic();
            s_map[5] = &CuiStringIdsCraft::err_no_crafting_tool();
            s_map[6] = &CuiStringIdsCraft::err_no_manf_schematic();
            s_map[7] = &CuiStringIdsCraft::err_invalid_slot();
            s_map[8] = &CuiStringIdsCraft::err_invalid_slot_option();
            s_map[9] = &CuiStringIdsCraft::err_invalid_ingredient_size();
            s_map[10] = &CuiStringIdsCraft::err_slot_full();
            s_map[11] = &CuiStringIdsCraft::err_invalid_ingredient();
            s_map[12] = &CuiStringIdsCraft::err_ingredient_not_in_inventory();
            s_map[13] = &CuiStringIdsCraft::err_cant_remove_resource();
            s_map[14] = &CuiStringIdsCraft::err_wrong_resource();
            s_map[15] = &CuiStringIdsCraft::err_damaged_component();
            s_map[16] = &CuiStringIdsCraft::err_cant_transfer_component();
            s_map[17] = &CuiStringIdsCraft::err_wrong_component();
            s_map[18] = &CuiStringIdsCraft::err_no_inventory();
            s_map[19] = &CuiStringIdsCraft::err_bad_target_hopper();
            s_map[20] = &CuiStringIdsCraft::err_bad_target_container();
            s_map[21] = &CuiStringIdsCraft::err_empty_slot();
            s_map[22] = &CuiStringIdsCraft::err_cant_create_resource_crate();
            s_map[23] = &CuiStringIdsCraft::err_empty_slot_assembly();
            s_map[24] = &CuiStringIdsCraft::err_partial_slot_assembly();
            s_map[25] = &CuiStringIdsCraft::err_no_prototype();
            s_map[26] = &CuiStringIdsCraft::err_invalid_crafted_name();
            s_map[27] = &CuiStringIdsCraft::err_read_only_draft_schematic();
        }
        return s_map;
    }

    // ---------------------------------------------------------------------------------------------------------------------------------------------- statics
    namespace Transceivers
    {
        Transceiver<const CuiCraftManager::Messages::DraftSchematicsReceived::Payload &, CuiCraftManager::Messages::DraftSchematicsReceived> draftSchematics;
        Transceiver<const CuiCraftManager::Messages::DraftSlotsReceived::Payload &, CuiCraftManager::Messages::DraftSlotsReceived> draftSlots;
        Transceiver<const CuiCraftManager::Messages::StageChange::Payload &, CuiCraftManager::Messages::StageChange> stageChange;
        Transceiver<const CuiCraftManager::Messages::Assembling::Payload &, CuiCraftManager::Messages::Assembling> assembling;
        Transceiver<const CuiCraftManager::Messages::DoneAssembling::Payload &, CuiCraftManager::Messages::DoneAssembling> doneAssembling;
        Transceiver<const CuiCraftManager::Messages::Complete::Payload &, CuiCraftManager::Messages::Complete> complete;
        Transceiver<const CuiCraftManager::Messages::Customize::Payload &, CuiCraftManager::Messages::Customize> customize;
        Transceiver<const CuiCraftManager::Messages::Experiment::Payload &, CuiCraftManager::Messages::Experiment> experiment;
        Transceiver<const CuiCraftManager::Messages::SessionEnded::Payload &, CuiCraftManager::Messages::SessionEnded> sessionEnded;
        Transceiver<const CuiCraftManager::Messages::SlotTransferStatusChanged::Payload &, CuiCraftManager::Messages::SlotTransferStatusChanged> slotTransferStatusChanged;
    }

    int s_lastStage = 0;
    CuiCraftManager::SlotVector s_slotVector;
    CuiCraftManager::SchematicVector s_schematicVector;
    int s_finalState = CuiCraftManager::FS_none;
    bool s_isPractice = false;
    bool s_customizationSet = false;
    bool s_canManufacture = true;
    Unicode::String s_localizedAssemblyResult;
    std::pair<uint32_t, uint32_t> s_currentDraftSchematicCrc(0, 0);
    std::vector<int> s_slotTransferStatus;
    const std::string s_hopperOutput = "anythingCanMod1";
    const char *const s_craftDraftPage = "WS_CraftDraft";
    const std::string s_craftResultsTable = "craft_results";

    // the sequence counters
    struct Sequences
    {
        uint8_t requestAssemble;
        uint8_t requestStartCrafting;
        uint8_t requestCustomize;
        uint8_t requestRestartCrafting;
        uint8_t waitingTransfer;
        uint8_t requestComplete;
        uint8_t requestFinish;
        uint8_t requestExperiment;
    };
    Sequences s_seq = { 0, 0, 0, 0, 0, 0, 0, 0 };

    // the message boxes
    struct Boxes
    {
        BoxHandle requestAssemble;
        BoxHandle requestComplete;
        BoxHandle requestCustomize;
        BoxHandle confirmComplete;
        BoxHandle confirmDestroy;             // never created in this build
        BoxHandle confirmAssemble;
        BoxHandle confirmCancel;
        BoxHandle waitingTransfer;            // never created in this build
        BoxHandle requestStartCrafting;
        BoxHandle waitingDraftSlots;
        BoxHandle requestRestartCrafting;
        BoxHandle requestFinish;
        BoxHandle requestExperiment;
        BoxHandle waitingManfSchem;
        BoxHandle requestSendCustomizationData;
    };
    Boxes s_boxes = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };

    struct TransferPendingInfo
    {
        TransferPendingInfo() : item(), slot(0), option(0) {}
        TransferPendingInfo(const NetworkId &i, int s, int o) : item(i), slot(s), option(o) {}
        CachedNetworkId item;     // +0x18
        int slot;                 // +0x28
        int option;               // +0x2C
    };
    typedef std::map<uint8_t, TransferPendingInfo> TransferPendingMap;
    TransferPendingMap s_transferToSlotPending;
    TransferPendingMap s_removeFromSlotPending;

    // increment and skip zero
    void incrementSequenceImpl(uint8_t &value)
    {
        ++value;
        if (value == 0)
            value = 1;
    }

    // ------------------------------------------------------------------------------------------------------------------------------------------- the box listener
    class Listener : public MessageDispatch::Receiver
    {
    public:
        typedef std::pair<BoxHandle *, uint8_t *> BoxPtr;

        Listener() : MessageDispatch::Receiver(), m_boxPtrs()
        {
            m_boxPtrs.push_back(BoxPtr(&s_boxes.requestAssemble, &s_seq.requestAssemble));
            m_boxPtrs.push_back(BoxPtr(&s_boxes.requestComplete, &s_seq.requestComplete));
            m_boxPtrs.push_back(BoxPtr(&s_boxes.requestCustomize, &s_seq.requestCustomize));
            m_boxPtrs.push_back(BoxPtr(&s_boxes.requestFinish, &s_seq.requestFinish));
            m_boxPtrs.push_back(BoxPtr(&s_boxes.confirmDestroy, static_cast<uint8_t *>(nullptr)));
            m_boxPtrs.push_back(BoxPtr(&s_boxes.confirmAssemble, static_cast<uint8_t *>(nullptr)));
            m_boxPtrs.push_back(BoxPtr(&s_boxes.confirmComplete, static_cast<uint8_t *>(nullptr)));
            m_boxPtrs.push_back(BoxPtr(&s_boxes.waitingTransfer, &s_seq.waitingTransfer));
            m_boxPtrs.push_back(BoxPtr(&s_boxes.requestStartCrafting, &s_seq.requestStartCrafting));
            m_boxPtrs.push_back(BoxPtr(&s_boxes.requestRestartCrafting, &s_seq.requestRestartCrafting));
            m_boxPtrs.push_back(BoxPtr(&s_boxes.waitingDraftSlots, static_cast<uint8_t *>(nullptr)));
            m_boxPtrs.push_back(BoxPtr(&s_boxes.requestExperiment, &s_seq.requestExperiment));
            m_boxPtrs.push_back(BoxPtr(&s_boxes.waitingManfSchem, static_cast<uint8_t *>(nullptr)));
            m_boxPtrs.push_back(BoxPtr(&s_boxes.confirmCancel, static_cast<uint8_t *>(nullptr)));
            m_boxPtrs.push_back(BoxPtr(&s_boxes.requestSendCustomizationData, static_cast<uint8_t *>(nullptr)));
        }
        virtual ~Listener() {}

        // for every table entry whose variable IS `box`: close the box it holds and invalidate its sequence
        void cancelRequest(BoxHandle *const box)
        {
            for (std::vector<BoxPtr>::iterator it = m_boxPtrs.begin(); it != m_boxPtrs.end(); ++it)
            {
                if (it->first == box)
                {
                    if (*box)
                        CuiCraftManagerHost::get().closeBox(*box);
                    if (it->second)
                        incrementSequenceImpl(*it->second);
                }
            }
        }

        void completed(BoxHandle box, bool affirmative)
        {
            if (affirmative)
            {
                if (box == s_boxes.confirmAssemble)
                    CuiCraftManager::assemble(true);
                else if (box == s_boxes.confirmComplete)
                    CuiCraftManager::complete(true, s_isPractice);
                else if (box == s_boxes.confirmCancel)
                    CuiCraftManager::stopCrafting(true, true);
            }
            else
            {
                for (std::vector<BoxPtr>::iterator it = m_boxPtrs.begin(); it != m_boxPtrs.end(); ++it)
                    if (*it->first == box && it->second)
                        incrementSequenceImpl(*it->second);
            }
        }

        void closed(BoxHandle box)
        {
            for (std::vector<BoxPtr>::iterator it = m_boxPtrs.begin(); it != m_boxPtrs.end(); ++it)
                if (*it->first == box)
                    *it->first = nullptr;
        }

        virtual void receiveMessage(const MessageDispatch::Emitter &, const MessageDispatch::MessageBase &message)
        {
            const CuiMessageBox::BoxMessage *const abm = dynamic_cast<const CuiMessageBox::BoxMessage *>(&message);
            if (!abm)
                return;
            const CuiMessageBox *const box = abm->getMessageBox();
            if (message.isType(CuiMessageBox::Messages::COMPLETED))
            {
                const CuiMessageBox::CompletedMessage *const cmsg = dynamic_cast<const CuiMessageBox::CompletedMessage *>(&message);
                if (cmsg && cmsg->getMessageBox())
                    completed(const_cast<CuiMessageBox *>(box), cmsg->getMessageBox()->completedAffirmative());
            }
            else if (message.isType(CuiMessageBox::Messages::CLOSED))
                closed(const_cast<CuiMessageBox *>(box));
        }

        std::vector<BoxPtr> m_boxPtrs;     // +0xC
    };

    Listener *s_listener = nullptr;

    // the Ready notification: the callback object of the original is a MessageDispatch::Callback (+0x38 owner, member)
    struct ReadyReceiver
    {
        void onManfSchemReady(const ManufactureSchematicObject &manf) { CuiCraftManager::onManufactureSchematicReady(manf); }
    };
    ReadyReceiver s_readyReceiver;
    MessageDispatch::Callback s_callback;                  // the receiver list

    // ------------------------------------------------------------------------------------------------------------------------------------------------ helpers
    CuiCraftManagerHost &host() { return CuiCraftManagerHost::get(); }

    void cancelRequestVariable(BoxHandle &box)
    {
        if (s_listener)
            s_listener->cancelRequest(&box);
    }

    void info(const StringId &id) { host().createInfoBox(id.localize()); }

    // the wait boxes: createMessageBox + setRunner (+ connect)
    BoxHandle waitBox(const StringId &text, bool runner)
    {
        BoxHandle const box = host().createMessageBox(text.localize());
        if (box)
        {
            if (runner)
                host().setBoxRunner(box);
            host().connectBox(box);
        }
        return box;
    }

    BoxHandle yesNoBox(const StringId &text)
    {
        BoxHandle const box = host().createYesNoBox(text.localize());
        if (box)
            host().connectBox(box);
        return box;
    }

    Unicode::String sequenceParameter(uint8_t sequence)
    {
        char buffer[32];
        std::snprintf(buffer, sizeof(buffer), "%u", static_cast<unsigned>(sequence));
        return Unicode::narrowToWide(std::string(buffer));
    }

    void enqueueCommand(uint32_t command, const NetworkId &target, const Unicode::String &params)
    {
        CuiManagersHost::get().enqueueCommand(command, target, params);
    }

    void clearSessionContainers()
    {
        s_slotVector.clear();
        s_transferToSlotPending.clear();
        s_removeFromSlotPending.clear();
        s_slotTransferStatus.clear();
    }

    TangibleObject *findTangible(const NetworkId &id)
    {
        return dynamic_cast<TangibleObject *>(NetworkIdManager::getObjectById(id));
    }

    bool toolHasSynchronizedUi(const TangibleObject *tool) { return tool && tool->getClientSynchronizedUi() != nullptr; }
}

CachedNetworkId CuiCraftManager::Ids::craftingTool;
CachedNetworkId CuiCraftManager::Ids::craftingToolPending;
CachedNetworkId CuiCraftManager::Ids::manufactureSchematic;
CachedNetworkId CuiCraftManager::Ids::schematicPrototype;

// ======================================================================================================================================================== install

void CuiCraftManager::install()
{
    commands();
    errorMap();
    s_callback.connect(s_readyReceiver, &ReadyReceiver::onManfSchemReady, static_cast<ManufactureSchematicObject::Messages::Ready *>(nullptr));
    // the second callback of the original (connected) only copies the string of a message into a file static; it has no observable effect
    s_listener = new Listener;
    s_installed = true;
}

void CuiCraftManager::remove()
{
    s_callback.disconnect(s_readyReceiver, &ReadyReceiver::onManfSchemReady, static_cast<ManufactureSchematicObject::Messages::Ready *>(nullptr));
    delete s_listener;
    s_listener = nullptr;
    s_installed = false;
}

bool CuiCraftManager::isInstalled() { return s_installed; }

MessageDispatch::Receiver &CuiCraftManager::getReceiver()
{
    if (!s_listener)
        s_listener = new Listener;
    return *s_listener;
}

void CuiCraftManager::onMessageBoxCompleted(void *box, bool affirmative)
{
    if (s_listener)
        s_listener->completed(box, affirmative);
}

void CuiCraftManager::onMessageBoxClosed(void *box)
{
    if (s_listener)
        s_listener->closed(box);
}

void CuiCraftManager::cancelRequest(void *const *boxVariable)
{
    if (s_listener)
        s_listener->cancelRequest(const_cast<BoxHandle *>(boxVariable));
}

void CuiCraftManager::incrementSequence(uint8_t &value) { incrementSequenceImpl(value); }

void CuiCraftManager::onManufactureSchematicReady(const ManufactureSchematicObject &manf)
{
    if (manf.getNetworkId() == static_cast<const NetworkId &>(Ids::manufactureSchematic))
    {
        cancelRequestVariable(s_boxes.waitingManfSchem);
        Transceivers::draftSlots.emitMessage(s_slotVector);
    }
}

// ================================================================================================================================================ server responses

// the dispatcher calls it for the controller message 0x1C2 with the byte at +4 of the message
void CuiCraftManager::receiveSessionEnded(bool normalExit)
{
    if (normalExit)
        return;

    s_finalState = FS_none;
    Ids::craftingToolPending = NetworkId::cms_invalid;
    Ids::craftingTool = NetworkId::cms_invalid;
    s_schematicVector.clear();
    s_currentDraftSchematicCrc = std::make_pair(0u, 0u);
    s_slotVector.clear();
    s_transferToSlotPending.clear();
    s_removeFromSlotPending.clear();
    s_slotTransferStatus.clear();

    CuiSystemMessageManager::sendFakeSystemMessage(CuiStringIdsCraft::session_ended().localize(), false);
    const bool ended = true;
    Transceivers::sessionEnded.emitMessage(ended);
    s_customizationSet = false;
}

void CuiCraftManager::receiveDraftSchematics(const CraftDraftSchematicsMessage &schematics)
{
    if (schematics.tool != static_cast<const NetworkId &>(Ids::craftingToolPending))
    {
        if (Ids::craftingToolPending.isValid())
        {
            Warning("receiveDraftSchematics got tool %s but expected tool %s\n", schematics.tool.getValueString().c_str(), Ids::craftingToolPending.getValueString().c_str());
            Warning("discarding stale MessageQueueDraftSchematics response");
            return;
        }
        TangibleObject *const tool = findTangible(schematics.tool);
        if (tool && !tool->getClientSynchronizedUi())
            host().toolStartCrafting(*tool);       // we have not started crafting with this tool, so start now
    }

    cancelRequestVariable(s_boxes.requestStartCrafting);

    if (schematics.schematics.empty())
    {
        stopCrafting(true, false);
        info(CuiStringIdsCraft::err_no_draft_schematics());
        return;
    }

    Ids::craftingTool = schematics.tool;
    Ids::craftingToolPending = NetworkId::cms_invalid;
    Ids::manufactureSchematic = NetworkId::cms_invalid;
    Ids::schematicPrototype = NetworkId::cms_invalid;
    s_finalState = FS_none;
    s_customizationSet = false;

    s_schematicVector = schematics.schematics;

    CuiManagersHost::get().activatePage(s_craftDraftPage);

    Transceivers::draftSchematics.emitMessage(s_schematicVector);
}

void CuiCraftManager::receiveDraftSlots(const CraftDraftSlotsMessage &slots)
{
    if (slots.tool != static_cast<const NetworkId &>(Ids::craftingTool))
    {
        Warning("discarding stale requestDraftSlots response");
        return;
    }

    cancelRequestVariable(s_boxes.waitingDraftSlots);
    s_slotVector = slots.slots;
    Ids::manufactureSchematic = slots.manufactureSchematic;
    Ids::schematicPrototype = slots.prototype;
    s_slotTransferStatus.assign(s_slotVector.size(), 0);      // clear() then resize(size, 0)
    s_canManufacture = slots.canManufacture;

    bool wait = true;
    if (Ids::manufactureSchematic.getObject())
    {
        const ManufactureSchematicObject *const schematic = dynamic_cast<const ManufactureSchematicObject *>(Ids::manufactureSchematic.getObject());
        if (schematic && schematic->isReadyToCraft())
        {
            Transceivers::draftSlots.emitMessage(s_slotVector);
            wait = false;
        }
    }
    if (wait)
    {
        s_boxes.waitingManfSchem = host().createMessageBox(CuiStringIdsCraft::wait_manf_schem().localize());
        if (s_boxes.waitingManfSchem)
        {
            host().setBoxRunner(s_boxes.waitingManfSchem);
            host().connectBox(s_boxes.waitingManfSchem);
        }
    }
}

void CuiCraftManager::receiveNextCraftingStageResult(const CraftGenericIntResponse &resp)
{
    const int stage = findCurrentStage();
    const int result = resp.response;

    if (s_lastStage == cs_assembly)
    {
        if (resp.sequenceId != s_seq.requestAssemble)
        {
            Warning("discarding stale assemble response");
            return;
        }
        cancelRequestVariable(s_boxes.requestAssemble);

        if (findCraftingLevel() < 2)
        {
            if (stage != cs_customize)
                Warning("expected stage customize %d, got %d", cs_customize, stage);
        }
        else
        {
            if (stage != cs_experiment)
                Warning("expected stage experiment %d, got %d", cs_experiment, stage);
        }

        if (result < 0 || !Ids::schematicPrototype.getObject())
        {
            const ErrorMap::const_iterator error = errorMap().find(-result);
            if (error == errorMap().end())
                info(CuiStringIdsCraft::err_assembly());
            else
                info(*error->second);
        }
        else
        {
            reportAssemblyResult(static_cast<Crafting::CraftingResult>(result));
            if (result == cr_criticalFailure)
                Transceivers::doneAssembling.emitMessage(0);
            else
                Transceivers::stageChange.emitMessage(stage);
        }
    }
    else if (s_lastStage == cs_experiment)
    {
        if (resp.sequenceId != s_seq.requestCustomize)
        {
            Warning("discarding stale customize response");
            return;
        }
        cancelRequestVariable(s_boxes.requestCustomize);
        if (stage != cs_customize)
        {
            Warning("expected stage customize %d, got %d", cs_customize, stage);
            return;
        }
        if (result != cr_success)
        {
            info(CuiStringIdsCraft::err_customize());
            return;
        }
        const int customizeStage = cs_customize;
        Transceivers::customize.emitMessage(customizeStage);
    }
    else if (s_lastStage == cs_customize)
    {
        if (resp.sequenceId != s_seq.requestFinish)
        {
            Warning("discarding stale finish response");
            return;
        }
        cancelRequestVariable(s_boxes.requestFinish);
        if (stage != cs_finish)
        {
            Warning("expected stage finish %d, got %d", cs_finish, stage);
            return;
        }
        if (result != cr_success)
        {
            info(CuiStringIdsCraft::err_finish());
            return;
        }
        complete(true, s_isPractice);
    }
}

void CuiCraftManager::receiveExperimentResult(const CraftGenericIntResponse &resp)
{
    if (s_seq.requestExperiment != resp.sequenceId)
    {
        Warning("discarding stale experiment response");
        const int zero = 0;
        Transceivers::experiment.emitMessage(zero);        // make sure the windows update
        return;
    }

    cancelRequestVariable(s_boxes.requestExperiment);

    const int result = resp.response;
    if (result < -1 || result > 8)
    {
        Warning("discarding invalid experiment result [%d]", result);
        return;
    }

    if (result == -1)
        info(CuiStringIdsCraft::err_experiment());

    reportExperimentationResult(static_cast<Crafting::CraftingResult>(result));

    const int zero = 0;
    Transceivers::experiment.emitMessage(zero);
}

void CuiCraftManager::receiveGenericResponse(const CraftGenericIntResponse &resp)
{
    switch (resp.requestId)
    {
    case cm_fillSchematicSlotMessage:    // 0x107
    {
        const uint8_t sequence = resp.sequenceId;
        const TransferPendingMap::iterator it = s_transferToSlotPending.find(sequence);
        if (it == s_transferToSlotPending.end())
        {
            Warning("discarding stale transfer response [%d]", static_cast<int>(sequence));
            return;
        }
        const TransferPendingInfo tpi = it->second;          // a copy that lives through the erase
        const int status = (tpi.slot >= 0 && tpi.slot < static_cast<int>(s_slotTransferStatus.size())) ? s_slotTransferStatus[static_cast<size_t>(tpi.slot)] : 0;
        if (status != 1)
        {
            Warning("CuiCraftManager::receiveGenericResponse CM_fillSchematicSlotMessage received for slot [%d] with slot transfer status [%d]", tpi.slot, status);
            return;
        }
        if (resp.response != 0)
        {
            const ErrorMap::const_iterator error = errorMap().find(resp.response);
            if (error == errorMap().end())
                info(CuiStringIdsCraft::err_transfer());
            else
                info(*error->second);
        }
        s_slotTransferStatus[static_cast<size_t>(tpi.slot)] = 0;
        s_transferToSlotPending.erase(it);
        const bool changed = true;
        Transceivers::slotTransferStatusChanged.emitMessage(changed);
        return;
    }
    case cm_emptySchematicSlotMessage:   // 0x108
    {
        const uint8_t sequence = resp.sequenceId;
        const TransferPendingMap::iterator it = s_removeFromSlotPending.find(sequence);
        if (it == s_removeFromSlotPending.end())
        {
            Warning("discarding stale remove response [%d]", static_cast<int>(sequence));
            return;
        }
        const TransferPendingInfo tpi = it->second;
        const int status = (tpi.slot >= 0 && tpi.slot < static_cast<int>(s_slotTransferStatus.size())) ? s_slotTransferStatus[static_cast<size_t>(tpi.slot)] : 0;
        if (status != -1)
        {
            Warning("CuiCraftManager::receiveGenericResponse CM_fillSchematicSlotMessage received for slot [%d] with slot transfer status [%d]", tpi.slot, status);
            return;
        }
        if (resp.response != 0)
        {
            const ErrorMap::const_iterator error = errorMap().find(resp.response);
            if (error == errorMap().end())
                info(CuiStringIdsCraft::err_transfer());
            else
                info(*error->second);
        }
        s_slotTransferStatus[static_cast<size_t>(tpi.slot)] = 0;
        s_removeFromSlotPending.erase(it);
        const bool changed = true;
        Transceivers::slotTransferStatusChanged.emitMessage(changed);
        return;
    }
    case cm_createPrototype:             // 0x10a
    case cm_createManfSchematic:         // 0x10b
    {
        if (resp.sequenceId != s_seq.requestComplete)
        {
            Warning("discarding stale complete response");
            return;
        }
        cancelRequestVariable(s_boxes.requestComplete);
        if (resp.response == 0)
        {
            info(CuiStringIdsCraft::err_complete());
            return;
        }
        if (resp.requestId == cm_createPrototype)
            CuiSystemMessageManager::sendFakeSystemMessage(CuiStringIdsCraft::completed_prototype().localize(), false);
        else
            CuiSystemMessageManager::sendFakeSystemMessage(CuiStringIdsCraft::completed_manf_schem().localize(), false);
        const bool wasPrototype = resp.requestId == cm_createPrototype;
        Transceivers::complete.emitMessage(wasPrototype);
        return;
    }
    case cm_requestCraftingSession:      // 0x10f
    {
        if (!Ids::craftingToolPending.isValid())
        {
            // sequence id set: the request was made on a crafting station and failed (see PlayerObject::requestCraftingSession): examine the look-at target instead of an error
            if (resp.response == 0 && resp.sequenceId != 0)
                host().examineLookAtTarget();
        }
        else
        {
            cancelRequestVariable(s_boxes.requestStartCrafting);
            if (resp.response == 0)
                info(CuiStringIdsCraft::err_start());
        }
        return;
    }
    case cm_restartCraftingSession:      // 0x111
    {
        if (resp.sequenceId != s_seq.requestRestartCrafting)
        {
            Warning("discarding stale CM_restartCraftingSession response");
            return;
        }
        cancelRequestVariable(s_boxes.requestRestartCrafting);
        clearSessionContainers();
        Ids::schematicPrototype = NetworkId::cms_invalid;
        if (resp.response == 0)
        {
            info(CuiStringIdsCraft::err_restart());
            return;
        }
        const int stage = findCurrentStage();
        if (stage == cs_selectDraftSchematic)
        {
            const int s = cs_selectDraftSchematic;
            Transceivers::stageChange.emitMessage(s);
        }
        else
        {
            Warning("bad stage in restart: %d", stage);
            const int s = cs_selectDraftSchematic;
            Transceivers::stageChange.emitMessage(s);
        }
        Transceivers::draftSchematics.emitMessage(s_schematicVector);
        return;
    }
    case cm_setCustomizationData:        // 0x15a
    {
        cancelRequestVariable(s_boxes.requestSendCustomizationData);
        if (resp.response != 0)
        {
            const ErrorMap::const_iterator error = errorMap().find(resp.response);
            if (error == errorMap().end())
                info(CuiStringIdsCraft::err_customize());
            else
                info(*error->second);
            return;
        }
        s_customizationSet = true;
        complete(true, s_isPractice);
        return;
    }
    default:
        return;
    }
}

// ===================================================================================================================================================== requests

void CuiCraftManager::requestDraftSlots(int draftIndex)
{
    if (!host().hasController())
        return;
    if (draftIndex < 0 || draftIndex >= static_cast<int>(s_schematicVector.size()))
        return;

    s_currentDraftSchematicCrc = std::make_pair(s_schematicVector[static_cast<size_t>(draftIndex)].serverCrc, s_schematicVector[static_cast<size_t>(draftIndex)].sharedCrc);

    cancelRequestVariable(s_boxes.waitingDraftSlots);

    if (host().isSinglePlayer())
    {
        host().simulatorRequestDraftSlots();
        return;
    }

    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%d", draftIndex);
    enqueueCommand(commands().selectDraftSchematic, NetworkId::cms_invalid, Unicode::narrowToWide(std::string(buffer)));

    s_boxes.waitingDraftSlots = waitBox(CuiStringIdsCraft::wait_draft_slots(), true);
}

void CuiCraftManager::transferToSlot(const NetworkId &id, int slot, int option)
{
    if (slot >= 0 && slot < static_cast<int>(s_slotTransferStatus.size()) && s_slotTransferStatus[static_cast<size_t>(slot)] != 0)
    {
        Warning("CuiCraftManager::transferToSlot cannot be called on slot [%d] with transferstatus [%d]", slot, s_slotTransferStatus[static_cast<size_t>(slot)]);
        return;
    }
    if (slot < 0 || slot >= static_cast<int>(s_slotTransferStatus.size()))
    {
        Warning("CuiCraftManager::transferToSlot bad slot [%d]", slot);    // the original indexes the status vector unchecked
        return;
    }

    ManufactureSchematicObject *const manf = getManufactureSchematic();
    if (!manf)
    {
        Warning("Attempt to transferToSlot on null manf schem");
        return;
    }

    incrementSequenceImpl(s_seq.waitingTransfer);
    manf->transferToSlot(id, slot, option, s_seq.waitingTransfer);

    s_transferToSlotPending[s_seq.waitingTransfer] = TransferPendingInfo(id, slot, option);
    s_slotTransferStatus[static_cast<size_t>(slot)] = 1;
    const bool changed = true;
    Transceivers::slotTransferStatusChanged.emitMessage(changed);
}

void CuiCraftManager::removeFromSlot(int slot, const NetworkId &targetContainer)
{
    if (!host().hasController())
        return;

    if (slot < 0 || slot >= static_cast<int>(s_slotTransferStatus.size()))
    {
        Warning("CuiCraftManager::removeFromSlot bad slot [%d]", slot);      // the original indexes the status vector unchecked
        return;
    }
    if (s_slotTransferStatus[static_cast<size_t>(slot)] != 0)
    {
        Warning("CuiCraftManager::transferToSlot cannot be called on slot [%d] with transferstatus [%d]", slot, s_slotTransferStatus[static_cast<size_t>(slot)]);
        return;
    }

    incrementSequenceImpl(s_seq.waitingTransfer);
    host().appendControllerMessage(cm_emptySchematicSlotMessage, new MessageQueueCraftEmptySlot(slot, targetContainer, s_seq.waitingTransfer));

    s_removeFromSlotPending[s_seq.waitingTransfer] = TransferPendingInfo(targetContainer, slot, 0);
    s_slotTransferStatus[static_cast<size_t>(slot)] = -1;
    const bool changed = true;
    Transceivers::slotTransferStatusChanged.emitMessage(changed);
}

void CuiCraftManager::assemble(bool confirmed)
{
    if (!isReadyToAssemble())
    {
        info(CuiStringIdsCraft::err_assembly_slots());
        return;
    }

    if (!confirmed && host().getConfirmCrafting())
    {
        s_boxes.confirmAssemble = yesNoBox(CuiStringIdsCraft::confirm_assemble());
        return;
    }

    if (!host().hasController())
        return;

    cancelRequestVariable(s_boxes.requestAssemble);

    s_lastStage = findCurrentStage();

    enqueueCommand(commands().nextCraftingStage, NetworkId::cms_invalid, sequenceParameter(s_seq.requestAssemble));

    s_boxes.requestAssemble = waitBox(CuiStringIdsCraft::wait_assemble(), true);

    const int zero = 0;
    Transceivers::assembling.emitMessage(zero);
}

void CuiCraftManager::complete(bool confirmed, bool practice)
{
    s_isPractice = practice;

    ManufactureSchematicObject *const manf = getManufactureSchematic();
    if (!manf)
    {
        Warning("no schematic");
        return;
    }

    if (!confirmed && host().getConfirmCrafting())
    {
        s_boxes.confirmComplete = yesNoBox(CuiStringIdsCraft::confirm_complete());
        return;
    }

    if (!host().hasController())
        return;

    cancelRequestVariable(s_boxes.requestAssemble);

    uint32_t command;
    if (s_finalState == FS_proto)
        command = commands().createPrototype;
    else if (s_finalState == FS_schem)
        command = commands().createManfSchematic;
    else
    {
        Warning("bad type");
        return;
    }

    const int stage = findCurrentStage();
    if (stage == cs_customize)
    {
        if (!s_customizationSet)
        {
            // send the customization data to the server (MessageQueueCraftCustomization, id 0x15A)
            MessageQueueCraftCustomization *const msg = new MessageQueueCraftCustomization;
            msg->setName(manf->getObjectName());
            const int custCount = manf->getCustomizationCount();
            for (int i = 0; i < custCount; ++i)
            {
                int value = 0;
                if (manf->getCustomizationValue(i, value))
                    msg->addCustomization(i, value);
            }
            if (manf->getCustomizationAppearance() >= 0)
                msg->setAppearance(manf->getCustomizationAppearance());
            msg->setItemCount(manf->getCount());
            host().appendControllerMessage(cm_setCustomizationData, msg);

            s_boxes.requestSendCustomizationData = waitBox(CuiStringIdsCraft::wait_send_customization_data(), false);
            return;
        }
    }
    else if (stage == cs_finish)
    {
        Unicode::String params = sequenceParameter(s_seq.requestComplete);
        if (s_finalState == FS_proto)
        {
            params.push_back(static_cast<Unicode::unicode_char_t>(' '));
            params.push_back(static_cast<Unicode::unicode_char_t>(practice ? '0' : '1'));
        }
        enqueueCommand(command, NetworkId::cms_invalid, params);

        if (s_finalState == FS_proto)
            s_boxes.requestComplete = waitBox(CuiStringIdsCraft::wait_complete_prototype(), true);
        else
            s_boxes.requestComplete = waitBox(CuiStringIdsCraft::wait_complete_manf_schem(), true);
        return;
    }

    if (host().hasController())
    {
        if (findCurrentStage() != cs_customize)
        {
            Warning("Can't finish from here.");
            return;
        }
        s_lastStage = cs_customize;
        cancelRequestVariable(s_boxes.requestFinish);
        enqueueCommand(commands().nextCraftingStage, NetworkId::cms_invalid, sequenceParameter(s_seq.requestFinish));
        s_boxes.requestFinish = waitBox(CuiStringIdsCraft::wait_finish(), true);
    }
}

void CuiCraftManager::customize()
{
    const int stage = findCurrentStage();
    if (stage == cs_customize)
    {
        const int zero = 0;
        Transceivers::customize.emitMessage(zero);
        return;
    }
    if (stage != cs_experiment)
    {
        Warning("bad stage");
        return;
    }

    s_lastStage = cs_experiment;

    if (!host().hasController())
        return;

    cancelRequestVariable(s_boxes.requestCustomize);
    enqueueCommand(commands().nextCraftingStage, NetworkId::cms_invalid, sequenceParameter(s_seq.requestCustomize));
    s_boxes.requestCustomize = waitBox(CuiStringIdsCraft::wait_customize(), true);
}

void CuiCraftManager::experiment(const IntPairVector &v)
{
    if (!host().hasController())
        return;

    cancelRequestVariable(s_boxes.requestExperiment);

    if (findCurrentStage() != cs_experiment)
    {
        Warning("bad stage");
        return;
    }

    MessageQueueCraftExperiment *const msg = new MessageQueueCraftExperiment(s_seq.requestExperiment);
    for (IntPairVector::const_iterator it = v.begin(); it != v.end(); ++it)
        if (it->second > 0)
            msg->addExperiment(it->first, it->second);

    host().appendControllerMessage(cm_experimentMessage, msg);

    s_boxes.requestExperiment = waitBox(CuiStringIdsCraft::wait_experiment(), true);
}

void CuiCraftManager::startCrafting(const NetworkId &toolId)
{
    // already crafting
    if (Ids::craftingTool.isValid())
    {
        const TangibleObject *const oldTool = findTangible(Ids::craftingTool.getNetworkId());
        if (toolHasSynchronizedUi(oldTool))
        {
            info(CuiStringIdsCraft::err_already_crafting());
            return;
        }
    }

    TangibleObject *const tool = findTangible(toolId);
    if (!tool)
    {
        Warning("CuiCraftManager::startCrafting no crafting tool");
        return;
    }

    if (findHopperOutputContent(*tool))
    {
        info(CuiStringIdsCraft::err_hopper_output_nonempty());
        return;
    }

    if (!host().hasController())
        return;

    cancelRequestVariable(s_boxes.requestStartCrafting);

    s_finalState = FS_none;
    Ids::craftingToolPending = toolId;
    Ids::craftingTool = NetworkId::cms_invalid;
    s_schematicVector.clear();
    s_currentDraftSchematicCrc = std::make_pair(0u, 0u);
    s_slotVector.clear();
    s_transferToSlotPending.clear();
    s_removeFromSlotPending.clear();
    s_slotTransferStatus.clear();
    s_customizationSet = false;

    if (host().isSinglePlayer())
    {
        host().simulatorStartCrafting();
        return;
    }

    host().toolStartCrafting(*tool);
    enqueueCommand(commands().requestCraftingSession, toolId, Unicode::String());
    s_boxes.requestStartCrafting = waitBox(CuiStringIdsCraft::wait_start_crafting(), true);
    CuiInventoryManager::closeAllInstancesOfItem(*tool, getHopperOutputSlotName());
}

void CuiCraftManager::stopCrafting(bool confirmed, bool emitEndedMessage)
{
    if (findCurrentStage() == 0 && !Ids::craftingTool.isValid())
        return;

    if (!confirmed)
    {
        s_boxes.confirmCancel = yesNoBox(CuiStringIdsCraft::confirm_cancel());
        return;
    }

    TangibleObject *const tool = findTangible(Ids::craftingToolPending.getNetworkId());

    s_currentDraftSchematicCrc = std::make_pair(0u, 0u);
    s_finalState = FS_none;
    Ids::craftingToolPending = NetworkId::cms_invalid;
    Ids::craftingTool = NetworkId::cms_invalid;
    s_schematicVector.clear();
    s_slotVector.clear();
    s_customizationSet = false;
    s_transferToSlotPending.clear();
    s_removeFromSlotPending.clear();
    s_slotTransferStatus.clear();

    if (!host().isSinglePlayer())
    {
        if (tool)
            host().toolStopCrafting(*tool);
        if (!host().hasController())
            return;
        enqueueCommand(commands().cancelCraftingSession, NetworkId::cms_invalid, Unicode::String());
    }
    else
        host().simulatorStopCrafting();

    if (emitEndedMessage)
    {
        const bool ended = true;
        Transceivers::sessionEnded.emitMessage(ended);
    }
}

void CuiCraftManager::restartCraftingBROKEN(bool confirmed)
{
    if ((confirmed || !host().getConfirmCrafting()) && !host().isSinglePlayer())
    {
        cancelRequestVariable(s_boxes.requestRestartCrafting);
        if (host().hasController())
        {
            enqueueCommand(commands().restartCraftingSession, NetworkId::cms_invalid, sequenceParameter(s_seq.requestRestartCrafting));
            s_boxes.requestRestartCrafting = waitBox(CuiStringIdsCraft::wait_restart_crafting(), true);
        }
    }
}

// ===================================================================================================================================================== queries

ClientObject *CuiCraftManager::getCraftingTool()
{
    Object *const o = Ids::craftingTool.getObject();
    return o ? o->asClientObject() : nullptr;
}

ClientObject *CuiCraftManager::getCraftingStation()
{
    return host().getCraftingStation();
}

ClientObject *CuiCraftManager::getCraftingStationHopperInput()
{
    ClientObject *const station = getCraftingStation();
    return station ? host().getStationHopperInput(*station) : nullptr;
}

// ContainerInterface::getObjectInSlot of the hopper output slot name
ClientObject *CuiCraftManager::findHopperOutputContent(ClientObject &tool)
{
    return host().findHopperOutputContent(tool);
}

ManufactureSchematicObject *CuiCraftManager::getManufactureSchematic()
{
    if (host().isSinglePlayer())
        host().simulatorUpdateManufactureSchematic(Ids::manufactureSchematic);
    return dynamic_cast<ManufactureSchematicObject *>(Ids::manufactureSchematic.getObject());
}

ClientObject *CuiCraftManager::getSchematicPrototype()
{
    if (host().isSinglePlayer())
        host().simulatorUpdatePrototype(Ids::schematicPrototype);
    Object *const o = Ids::schematicPrototype.getObject();
    return o ? o->asClientObject() : nullptr;
}

const CuiCraftManager::SlotVector &CuiCraftManager::getSlots() { return s_slotVector; }
const CuiCraftManager::SchematicVector &CuiCraftManager::getSchematics() { return s_schematicVector; }
CuiCraftManager::FinalState CuiCraftManager::getFinalState() { return static_cast<FinalState>(s_finalState); }
void CuiCraftManager::setFinalState(FinalState fs) { s_finalState = fs; }

int CuiCraftManager::findCurrentStage() { return host().getPlayerCraftingStage(); }

int CuiCraftManager::findCraftingLevel() { return host().getPlayerCraftingLevel(); }

int CuiCraftManager::findPlayerCurrentExperimentPoints(bool randomizeSinglePlayer)
{
    if (host().isSinglePlayer())
        return host().simulatorExperimentPoints(randomizeSinglePlayer);
    return host().getPlayerExperimentPoints();
}

bool CuiCraftManager::findManufactureSchematicAttributeValues(int index, StringId &id, float &min, float &max, float &cur, float &resourceMax)
{
    const ManufactureSchematicObject *const manf = getManufactureSchematic();
    if (!manf)
        return false;
    return manf->getExperimentAttribData(index, id, min, max, resourceMax, cur);
}

bool CuiCraftManager::isReadyToAssemble()
{
    if (findCurrentStage() != cs_assembly)
        return false;

    const ManufactureSchematicObject *const manf = getManufactureSchematic();
    if (!manf)
        return false;

    for (SlotVector::const_iterator it = s_slotVector.begin(); it != s_slotVector.end(); ++it)
    {
        const Slot &slot = *it;
        if (slot.optional)
            continue;

        Crafting::IngredientSlot ingredient;
        if (!manf->getIngredient(slot.name, ingredient) || ingredient.ingredients.empty())
            return false;

        if (ingredient.draftSlotOption < 0 || ingredient.draftSlotOption >= static_cast<int>(slot.options.size()))
            return false;                                                                   // the original indexes the option vector unchecked
        const DraftSlotOption &option = slot.options[static_cast<size_t>(ingredient.draftSlotOption)];
        const int type = static_cast<int>(option.type);
        if (type == 2 || type == 5 || type == 6 || type == 7)       // template, templateGeneric, schematic, schematicGeneric
        {
            if (option.amountNeeded != static_cast<int>(ingredient.ingredients.size()))
                return false;
        }
        else if (type == 3 || type == 4)                              // resourceType, resourceClass
        {
            int count = 0;
            for (Crafting::Ingredients::const_iterator i = ingredient.ingredients.begin(); i != ingredient.ingredients.end(); ++i)
                count += (*i)->count;
            if (option.amountNeeded != count)
                return false;
        }
    }
    return true;
}

bool CuiCraftManager::canManufacture() { return s_canManufacture; }

bool CuiCraftManager::canExperiment()
{
    bool hasAttributes = false;
    const ManufactureSchematicObject *const manf = getManufactureSchematic();
    if (manf)
        hasAttributes = manf->getExperimentAttribCount() != 0;
    return findCurrentStage() == cs_experiment && hasAttributes;
}

const std::string &CuiCraftManager::getHopperOutputSlotName() { return s_hopperOutput; }

void CuiCraftManager::reportAssemblyResult(Crafting::CraftingResult craftingResult)
{
    std::string resultName;
    Crafting::getCraftingResultName(craftingResult, resultName);
    resultName += "_ass";
    const StringId sid(s_craftResultsTable, resultName);
    s_localizedAssemblyResult = sid.localize();

    if (static_cast<int>(craftingResult) == cr_criticalFailure)
    {
        host().createInfoBox(s_localizedAssemblyResult);
        const int zero = 0;
        Transceivers::doneAssembling.emitMessage(zero);
    }
}

void CuiCraftManager::reportExperimentationResult(Crafting::CraftingResult craftingResult)
{
    std::string resultName;
    Crafting::getCraftingResultName(craftingResult, resultName);
    resultName += "_exp";
    const StringId sid(s_craftResultsTable, resultName);
    host().createInfoBox(sid.localize());
}

const std::pair<uint32_t, uint32_t> &CuiCraftManager::getCurrentDraftSchematicCrc() { return s_currentDraftSchematicCrc; }
const Unicode::String &CuiCraftManager::getLocalizedAssemblyResult() { return s_localizedAssemblyResult; }

int CuiCraftManager::getSlotTransferStatus(int slot)
{
    if (slot >= 0 && slot < static_cast<int>(s_slotTransferStatus.size()))
        return s_slotTransferStatus[static_cast<size_t>(slot)];
    return 0;
}

bool CuiCraftManager::canStartCrafting(const NetworkId &station)
{
    if (Ids::craftingTool.isValid())
    {
        const TangibleObject *const oldTool = findTangible(Ids::craftingTool.getNetworkId());
        if (toolHasSynchronizedUi(oldTool))
            return false;
    }

    TangibleObject *const tool = findTangible(station);
    if (!tool)
        return false;
    if (tool->getGameObjectType() != GameObjectTypes::GOT_tool_crafting)
        return false;
    if (findHopperOutputContent(*tool))
        return false;
    return host().hasController();
}

// ========================================================================================================================================== test / differential support

const StringId *CuiCraftManager::findErrorStringId(int code)
{
    const ErrorMap::const_iterator it = errorMap().find(code);
    return it == errorMap().end() ? nullptr : it->second;
}

size_t CuiCraftManager::getErrorCodeCount() { return errorMap().size(); }

uint32_t CuiCraftManager::getCommandCrc(int which)
{
    const Commands &c = commands();
    switch (which)
    {
    case 0: return c.requestCraftingSession;
    case 1: return c.cancelCraftingSession;
    case 2: return c.restartCraftingSession;
    case 3: return c.selectDraftSchematic;
    case 4: return c.nextCraftingStage;
    case 5: return c.createPrototype;
    case 6: return c.createManfSchematic;
    default: return 0;
    }
}

uint8_t CuiCraftManager::getSequence(int which)
{
    switch (which)
    {
    case 0: return s_seq.requestAssemble;
    case 1: return s_seq.requestStartCrafting;
    case 2: return s_seq.requestCustomize;
    case 3: return s_seq.requestRestartCrafting;
    case 4: return s_seq.waitingTransfer;
    case 5: return s_seq.requestComplete;
    case 6: return s_seq.requestFinish;
    case 7: return s_seq.requestExperiment;
    default: return 0;
    }
}

void CuiCraftManager::resetStateForTest()
{
    s_lastStage = 0;
    s_slotVector.clear();
    s_schematicVector.clear();
    s_finalState = FS_none;
    s_isPractice = false;
    s_customizationSet = false;
    s_canManufacture = true;
    s_localizedAssemblyResult.clear();
    s_currentDraftSchematicCrc = std::make_pair(0u, 0u);
    s_slotTransferStatus.clear();
    s_transferToSlotPending.clear();
    s_removeFromSlotPending.clear();
    Sequences zero = { 0, 0, 0, 0, 0, 0, 0, 0 };
    s_seq = zero;
    Boxes none = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    s_boxes = none;
    Ids::craftingTool = NetworkId::cms_invalid;
    Ids::craftingToolPending = NetworkId::cms_invalid;
    Ids::manufactureSchematic = NetworkId::cms_invalid;
    Ids::schematicPrototype = NetworkId::cms_invalid;
}

int CuiCraftManager::getLastStageForTest() { return s_lastStage; }
bool CuiCraftManager::getCustomizationSentForTest() { return s_customizationSet; }
bool CuiCraftManager::getPracticeForTest() { return s_isPractice; }
size_t CuiCraftManager::getPendingTransferCountForTest(bool fill) { return fill ? s_transferToSlotPending.size() : s_removeFromSlotPending.size(); }
size_t CuiCraftManager::getSlotTransferStatusCountForTest() { return s_slotTransferStatus.size(); }
int CuiCraftManager::getMaxPendingSlotForTest()
{
    int m = -1;
    for (TransferPendingMap::const_iterator it = s_transferToSlotPending.begin(); it != s_transferToSlotPending.end(); ++it)
        m = it->second.slot > m ? it->second.slot : m;
    for (TransferPendingMap::const_iterator it = s_removeFromSlotPending.begin(); it != s_removeFromSlotPending.end(); ++it)
        m = it->second.slot > m ? it->second.slot : m;
    return m;
}
void *CuiCraftManager::getBoxForTest(int index)
{
    SWG_PORTABLE_LAYOUT(sizeof(Boxes) == 15 * sizeof(BoxHandle), "the box variables are 15 consecutive pointers");
    return index >= 0 && index < 15 ? reinterpret_cast<BoxHandle *>(&s_boxes)[index] : nullptr;
}
