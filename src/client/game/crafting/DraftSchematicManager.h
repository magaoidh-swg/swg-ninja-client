// DraftSchematicManager.h -- caches one DraftSchematicInfo per draft schematic the player knows, sorted by localized name, and batches the
// slot / resource-weight requests sent to the server.
//
#ifndef SWG_CLIENT_GAME_CRAFTING_DRAFTSCHEMATICMANAGER_H
#define SWG_CLIENT_GAME_CRAFTING_DRAFTSCHEMATICMANAGER_H

#include "DraftSchematicInfo.h"

class ClientObject;

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

class DraftSchematicManager
{
public:
    typedef DraftSchematicInfo Info;
    typedef std::vector<const Info *> InfoVector;
    // CreatureObject::getDraftSchematics returns the PlayerObject's draft schematic VECTOR (PlayerObject +0x2d8 AutoDeltaVector value)
    // walk it with an 8-byte stride in vector order and is a linear scan.
    // map<pair<uint32,uint32>, int> here; this build does not.)
    typedef std::vector<std::pair<uint32_t, uint32_t> > PlayerDraftSchematics;

    class Host
    {
    public:
        virtual ~Host() {}
        virtual const void *getPlayerCreature() = 0;                                // Game::getPlayerCreature
        virtual const void *getPlayerObject() = 0;                                  // Game::getPlayerObject
        virtual const PlayerDraftSchematics *getDraftSchematics(const void *playerCreature) = 0;
        virtual void emitChanged(const void *playerCreature) = 0;                   // Messages::Changed transceiver
        virtual void enqueueCommand(uint32_t commandCrc, const std::string &params) = 0;   // ClientCommandQueue::enqueueCommand(crc, NetworkId::cms_invalid, wide params)
    };
    static void setHost(Host *host);

    // The Changed transceiver has a second kind of receiver in the original (SwgCuiContainerProviderDraft's OwnedTransceiver, tag
    // CraftMessages::DraftSchematicsChanged); the host above emits its own tag, so the crafting UI binding forwards through this hook (called after Host::emitChanged
    // with the same player creature pointer).  nullptr removes it.
    typedef void (*ChangedHook)(const void *playerCreature);
    static void setChangedHook(ChangedHook hook);

    static void install();
    static void remove();
    static void reset();
    static void getPlayerDraftSchematics(InfoVector &iv);
    static void refresh();
    static void update(float elapsedTime);

    static const DraftSchematicInfo *cacheDraftSchematic(const std::pair<uint32_t, uint32_t> &crc);
    static void addDraftSchematic(const std::pair<uint32_t, uint32_t> &crc);
    static void removeDraftSchematic(const std::pair<uint32_t, uint32_t> &crc);
    static bool playerHasDraftSchematic(const std::pair<uint32_t, uint32_t> &crc);

    static const DraftSchematicInfo *findDraftSchematicForObject(const ClientObject *clientObject);
    static const DraftSchematicInfo *findDraftSchematic(const std::pair<uint32_t, uint32_t> &crc);

    // MessageQueueDraftSlotsQueryResponse / MessageQueueResourceWeights payloads (the caller unpacks the message classes)
    static void receiveDraftSlotsQueryResponse(const std::pair<uint32_t, uint32_t> &draftSchematicCrc, const DraftSchematicInfo::SlotVector &slots,
                                               int complexity, int manufactureSchematicVolume);
    static void receiveResourceWeights(const std::pair<uint32_t, uint32_t> &draftSchematicCrc,
                                       const DraftSchematicInfo::AttribWeightVector &assemblyWeights,
                                       const DraftSchematicInfo::AttribWeightVector &resourceMaxWeights);

    static void requestDraftSlots(const DraftSchematicInfo *info);
    static void requestResourceWeights(const DraftSchematicInfo *info);

    // the three MessageDispatch callbacks
    static void onPlayerSetup(const void *creature);
    static void onDraftSchematicAdded(const void *player, const std::pair<uint32_t, uint32_t> &crc);
    static void onDraftSchematicRemoved(const void *player, const std::pair<uint32_t, uint32_t> &crc);

    // test support
    static size_t getCachedCount();
    static const DraftSchematicInfo *getCachedInfoAt(size_t index);       // s_slots order (sorted by localized name)
    static bool isReady();
    static size_t getPendingSlotRequests();
    static size_t getPendingWeightRequests();
};

#endif
