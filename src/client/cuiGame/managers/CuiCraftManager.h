// CuiCraftManager.h -- the client side of a crafting session: the stage machine between the crafting windows and the server (draft schematic list, draft slots, ingredient transfers,
// assembly, experimentation, customization, prototype / manufacture schematic creation, restart / cancel), the stale-response guards and the session state the windows read.
//
#ifndef SWG_CLIENT_CUIGAME_MANAGERS_CUICRAFTMANAGER_H
#define SWG_CLIENT_CUIGAME_MANAGERS_CUICRAFTMANAGER_H

#include "Object.h"   // CachedNetworkId holds a Watcher<Object>: the type must be complete wherever the header is used
#include "CachedNetworkId.h"
#include "CraftingData.h"
#include "CuiCraftMessages.h"
#include "DraftSchematicInfo.h"
#include "NetworkId.h"
#include "StringId.h"
#include "Unicode.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

class ClientObject;
class ManufactureSchematicObject;
namespace MessageDispatch { class Receiver; }

class CuiCraftManager
{
public:
    typedef std::vector<DraftSlot> SlotVector;
    typedef DraftSlot Slot;
    typedef std::vector<CraftDraftEntry> SchematicVector;
    typedef CraftDraftEntry SchematicData;
    typedef std::vector<std::pair<int, int> > IntPairVector;
    typedef std::vector<int> IntVector;

    // The message identifiers (MessageDispatch::Transceiver<const Payload &, Tag> keyed by the tag type; the windows connect with Callback::connect(object, fn, (Tag *)0)).
    // RTTI names of the receivers: CuiCraftManager::Messages::StageChange (type descriptor) .. SlotTransferStatusChanged.
    struct Messages
    {
        struct DraftSchematicsReceived { typedef std::vector<CraftDraftEntry> Payload; };
        struct DraftSlotsReceived { typedef std::vector<DraftSlot> Payload; };
        struct StageChange { typedef int Payload; };
        struct Assembling { typedef int Payload; };
        struct DoneAssembling { typedef int Payload; };
        struct Complete { typedef bool Payload; };
        struct Customize { typedef int Payload; };
        struct Experiment { typedef int Payload; };
        struct SessionEnded { typedef bool Payload; };
        struct SlotTransferStatusChanged { typedef bool Payload; };
    };

    enum FinalState { FS_none, FS_proto, FS_schem };

    // The session ids (CachedNetworkId statics of the original).
    struct Ids
    {
        static CachedNetworkId craftingTool;
        static CachedNetworkId craftingToolPending;
        static CachedNetworkId manufactureSchematic;
        static CachedNetworkId schematicPrototype;
    };

    static void install();
    static void remove();
    static bool isInstalled();
    static MessageDispatch::Receiver &getReceiver();                        // the message box Listener

    // ---- requests ------------------------------------------------------------------------------------------------------------------------------------------------
    static void startCrafting(const NetworkId &toolId);
    static void stopCrafting(bool confirmed, bool emitEndedMessage = false);
    static void restartCraftingBROKEN(bool confirmed);
    static void requestDraftSlots(int draftIndex);
    static void transferToSlot(const NetworkId &id, int slot, int option);
    static void removeFromSlot(int slot, const NetworkId &targetContainer);
    static void assemble(bool confirmed);
    static void complete(bool confirmed, bool practice);
    static void customize();
    static void experiment(const IntPairVector &v);

    // ---- server responses ----------------------------------------------------------------------------------------------------------------------------------------
    static void receiveDraftSchematics(const CraftDraftSchematicsMessage &schematics);
    static void receiveDraftSlots(const CraftDraftSlotsMessage &slots);
    static void receiveNextCraftingStageResult(const CraftGenericIntResponse &resp);
    static void receiveExperimentResult(const CraftGenericIntResponse &resp);
    static void receiveGenericResponse(const CraftGenericIntResponse &resp);
    static void receiveSessionEnded(bool normalExit);                                    // controller message 0x1C2: one byte, the normal exit flag

    // the message box listener, exposed for the box implementation and the tests
    static void onMessageBoxCompleted(void *box, bool affirmative);
    static void onMessageBoxClosed(void *box);
    static void cancelRequest(void *const *boxVariable);                   // closes the box variable's box and invalidates its sequence
    // the Ready notification of a manufacture schematic
    static void onManufactureSchematicReady(const ManufactureSchematicObject &manf);

    // ---- queries -------------------------------------------------------------------------------------------------------------------------------------------------
    static ClientObject *getCraftingTool();
    static ClientObject *getCraftingStation();
    static ClientObject *getCraftingStationHopperInput();
    static ManufactureSchematicObject *getManufactureSchematic();
    static ClientObject *getSchematicPrototype();
    static const std::pair<uint32_t, uint32_t> &getCurrentDraftSchematicCrc();
    static const SlotVector &getSlots();
    static const SchematicVector &getSchematics();
    static ClientObject *findHopperOutputContent(ClientObject &tool);
    static FinalState getFinalState();
    static void setFinalState(FinalState fs);
    static int findCurrentStage();
    static int findCraftingLevel();
    static bool isCrafting();                                               // findCurrentStage() != 0 (inline)
    static int findPlayerCurrentExperimentPoints(bool randomizeSinglePlayer = false);
    static bool findManufactureSchematicAttributeValues(int index, StringId &id, float &min, float &max, float &cur, float &resourceMax);
    static bool isReadyToAssemble();
    static bool canManufacture();
    static bool canExperiment();
    static const std::string &getHopperOutputSlotName();
    static void reportAssemblyResult(Crafting::CraftingResult craftingResult);
    static void reportExperimentationResult(Crafting::CraftingResult craftingResult);
    static const Unicode::String &getLocalizedAssemblyResult();
    static int getSlotTransferStatus(int slot);
    static bool canStartCrafting(const NetworkId &station);

    // ---- tables of the original, exposed for the differential test ----------------------------------------------------------------------------------------------
    static const StringId *findErrorStringId(int code);                     // the map (null when absent)
    static size_t getErrorCodeCount();
    static uint32_t getCommandCrc(int which);                               // 0 requestCraftingSession 1 cancelCraftingSession 2 restartCraftingSession 3 selectDraftSchematic
                                                                            // 4 nextCraftingStage 5 createPrototype 6 createManfSchematic
    static uint8_t getSequence(int which);                                  // 0 requestAssemble 1 requestStartCrafting 2 requestCustomize 3 requestRestartCrafting 4 waitingTransfer
                                                                            // 5 requestComplete 6 requestFinish 7 requestExperiment
    static void incrementSequence(uint8_t &value);
    static void resetStateForTest();                                        // clears every static (the original's file statics start zeroed)
    static int getLastStageForTest();
    static bool getCustomizationSentForTest();
    static bool getPracticeForTest();
    static size_t getPendingTransferCountForTest(bool fill);                // map sizes
    static size_t getSlotTransferStatusCountForTest();
    static int getMaxPendingSlotForTest();                                  // the largest slot of the pending transfers (-1 when there are none): a response for a slot beyond the status vector reads memory in the original
    static void *getBoxForTest(int index);                                  // the 15 box pointers in the order of (requestAssemble, requestComplete, requestCustomize, confirmComplete
                                                                            // confirmDestroy, confirmAssemble, confirmCancel, waitingTransfer, requestStartCrafting, waitingDraftSlots,
                                                                            // requestRestartCrafting, requestFinish, requestExperiment, waitingManfSchem, requestSendCustomizationData)
};

inline bool CuiCraftManager::isCrafting() { return findCurrentStage() != 0; }

#endif
