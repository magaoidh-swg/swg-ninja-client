// DraftSchematicInfo.h -- client-side record of one draft schematic the player knows: template crcs, ingredient slots, complexity, the
// assembly / resource-max weights and the localized experiment weight cache.
//
#ifndef SWG_CLIENT_GAME_CRAFTING_DRAFTSCHEMATICINFO_H
#define SWG_CLIENT_GAME_CRAFTING_DRAFTSCHEMATICINFO_H

#include "CraftingData.h"
#include "StringId.h"
#include "Unicode.h"

class ClientObject;

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

// Slot payload.  The client's record of sharedNetworkMessages' MessageQueueDraftSlotsData / ...Option; same field order
// and sizes as the original (0x38 / 0x2c bytes).  The wire payload is converted into it by CraftSessionBindings (src/client/cuiGame/hosts).
struct DraftSlotOption
{
    StringId name;
    Unicode::String ingredient;
    Crafting::IngredientType type;
    int amountNeeded;
    DraftSlotOption() : name(), ingredient(), type(Crafting::IT_invalid), amountNeeded(0) {}
};

struct DraftSlot
{
    StringId name;
    bool optional;
    std::vector<DraftSlotOption> options;
    std::string hardpoint;
    DraftSlot() : name(), optional(false), options(), hardpoint() {}
};

class DraftSchematicInfo
{
public:
    friend class DraftSchematicManager;

    typedef DraftSlot Slot;
    typedef DraftSlotOption Option;
    typedef std::vector<Slot> SlotVector;
    typedef std::pair<int, int> Weight;                 // (resource attribute index, weight)
    typedef std::vector<Weight> WeightVector;
    typedef std::vector<WeightVector> AttribWeightVector;   // one entry per schematic attribute

    // reconstruction cache record (original: struct CachedAttribWeights, node value of a map<wstring, ...>)
    struct CachedAttribWeights
    {
        typedef std::pair<int, int> WeightPercentPair;                       // (weight, percent)
        typedef std::map<Unicode::String, WeightPercentPair> LocalWeightMap;
        int attribIndex;
        int attribMin;
        int attribMax;
        int totalWeights;
        LocalWeightMap weights;
        CachedAttribWeights() : attribIndex(0), attribMin(0), attribMax(0), totalWeights(0), weights() {}
    };
    typedef std::map<Unicode::String, CachedAttribWeights> CachedAttribWeightMap;
    typedef std::map<Unicode::String, CachedAttribWeightMap> CachedExpAttribWeightMap;

    // Engine bindings owned by other libraries: Game::getLoopCount and the Changed transceiver.  Game::getSinglePlayer
    // is read from ClientObjectExternals::hooks.getSinglePlayer.
    struct Hooks
    {
        int (*getLoopCount)();
        void (*emitChanged)(const DraftSchematicInfo &info);
        Hooks() : getLoopCount(0), emitChanged(0) {}
    };
    static void setHooks(const Hooks &hooks);

    DraftSchematicInfo();
    DraftSchematicInfo(uint32_t serverCrc, uint32_t sharedCrc);
    explicit DraftSchematicInfo(const std::pair<uint32_t, uint32_t> &crc);
    ~DraftSchematicInfo();                                                      // public here so owners can delete; the original is private + friend

    ClientObject *getClientObject() const;                                      // creates on demand
    const SlotVector &getSlots() const { return *m_slots; }
    const Unicode::String &getLocalizedName() const;
    const std::pair<uint32_t, uint32_t> &getDraftSchematicTemplate() const { return m_draftSchematicTemplate; }
    uint32_t getServerDraftSchematicTemplate() const { return m_draftSchematicTemplate.first; }
    uint32_t getSharedDraftSchematicTemplate() const { return m_draftSchematicTemplate.second; }
    int getLastFrameUpdate() const { return m_lastFrameUpdate; }

    void setSlots(const SlotVector &sv);
    void requestDataIfNeeded() const;
    void setComplexity(int complexity) { m_complexity = complexity; }
    int getComplexity() const { return m_complexity; }
    void setManufactureSchematicVolume(int volume) { m_manufactureSchematicVolume = volume; }
    int getManufactureSchematicVolume() const { return m_manufactureSchematicVolume; }
    void setResourceWeights(const AttribWeightVector &weights, const AttribWeightVector &resourceMaxWeights);

    // static, cdecl: a table ending in "_n" (and longer than 2 chars) gets it replaced by "_d", anything else gets "_d" appended
    static StringId convertNameStringIdToDescription(const StringId &id);

    // state inspection (reconstruction additions; used by the tests)
    bool areSlotsRequested() const { return m_slotsRequested; }
    bool areSlotsReceived() const { return m_slotsReceived; }
    bool areWeightsRequested() const { return m_weightsRequested; }
    bool areWeightsReceived() const { return m_weightsReceived; }
    const AttribWeightVector &getAssemblyWeights() const { return *m_assemblyWeights; }
    const AttribWeightVector &getResourceMaxWeights() const { return *m_resourceMaxWeights; }
    const CachedExpAttribWeightMap &getCachedExpAttribWeights() const { return *m_cachedExpAttribWeightMap; }

    // the magic character the original appends as the experiment name of an attribute without an experiment id (16384)
    static constexpr Unicode::unicode_char_t cms_magicEndingChar = 16384;

private:
    DraftSchematicInfo(const DraftSchematicInfo &);
    DraftSchematicInfo &operator=(const DraftSchematicInfo &);

    void createClientObject() const;

    std::pair<uint32_t, uint32_t> m_draftSchematicTemplate;        // +0x00
    std::string m_craftedSharedTemplate;                           // +0x08
    mutable ClientObject *m_clientObject;                          // +0x14
    SlotVector *m_slots;                                           // +0x18
    mutable int m_lastFrameUpdate;                                 // +0x1c
    mutable bool m_slotsRequested;                                 // +0x20
    mutable bool m_slotsReceived;                                  // +0x21
    int m_complexity;                                              // +0x24
    int m_manufactureSchematicVolume;                              // +0x28
    CachedExpAttribWeightMap *m_cachedExpAttribWeightMap;          // +0x2c
    AttribWeightVector *m_assemblyWeights;                         // +0x30
    AttribWeightVector *m_resourceMaxWeights;                      // +0x34
    mutable bool m_weightsRequested;                               // +0x38
    mutable bool m_weightsReceived;                                // +0x39
};

#endif
