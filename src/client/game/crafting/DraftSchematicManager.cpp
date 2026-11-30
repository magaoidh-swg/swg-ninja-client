// DraftSchematicManager.cpp -- see DraftSchematicManager.h.
#include "DraftSchematicManager.h"

#include "Crc.h"
#include "Fatal.h"
#include "StlportSort.h"

#include <cstdio>

namespace
{
    typedef DraftSchematicManager::Info Info;
    typedef DraftSchematicManager::InfoVector InfoVector;

    InfoVector s_slots;
    bool s_ready = false;
    DraftSchematicManager::Host *s_host = 0;
    DraftSchematicManager::ChangedHook s_changedHook = 0;      // the second receiver of the Changed transceiver (the crafting UI's DraftSchematicsChanged)
    InfoVector s_requestDraftSlotsBatch;
    InfoVector s_requestResourceWeightsBatch;

    // comparator: std::basic_string<unsigned short> operator< on the localized names
    bool slotLess(const Info *const &a, const Info *const &b)
    {
        return a->getLocalizedName() < b->getLocalizedName();
    }

    void sortSlots()
    {
        if (!s_slots.empty())
            StlportSort::sort(&s_slots[0], &s_slots[0] + s_slots.size(), slotLess);   // STLport introsort, see StlportSort.h
    }

    const void *playerCreature()
    {
        return s_host ? s_host->getPlayerCreature() : 0;
    }

    void emitChanged(const void *player)
    {
        if (s_host)
            s_host->emitChanged(player);
        if (s_changedHook)
            s_changedHook(player);
    }

    const DraftSchematicManager::PlayerDraftSchematics *playerSchematics(const void *player)
    {
        return s_host ? s_host->getDraftSchematics(player) : 0;
    }
}

void DraftSchematicManager::setHost(Host *host)
{
    s_host = host;
}

void DraftSchematicManager::setChangedHook(ChangedHook hook)
{
    s_changedHook = hook;
}

void DraftSchematicManager::install()
{
    // The three MessageDispatch callbacks (PlayerObject::DraftSchematicAdded / DraftSchematicRemoved, CreatureObject::PlayerSetup) are
    // connected by the host to onDraftSchematicAdded / onDraftSchematicRemoved / onPlayerSetup.
    s_ready = false;
}

void DraftSchematicManager::remove()
{
    reset();
}

void DraftSchematicManager::reset()
{
    for (InfoVector::iterator it = s_slots.begin(); it != s_slots.end(); ++it)
        delete const_cast<Info *>(*it);
    s_slots.clear();
    s_ready = false;
}

void DraftSchematicManager::getPlayerDraftSchematics(InfoVector &iv)
{
    if (!s_ready)
        refresh();

    const void *const player = playerCreature();
    if (player)
    {
        const PlayerDraftSchematics *const sv = playerSchematics(player);
        if (sv)
        {
            for (PlayerDraftSchematics::const_iterator it = sv->begin(); it != sv->end(); ++it)
            {
                const DraftSchematicInfo *const dsi = findDraftSchematic(*it);
                if (dsi)
                    iv.push_back(dsi);
                else
                    Warning("DraftSchematicManager null draft for [%u]", it->first);
            }
        }
    }
}

void DraftSchematicManager::refresh()
{
    reset();
    s_ready = true;

    const void *const player = playerCreature();
    if (!player)
        return;
    const PlayerDraftSchematics *const sv = playerSchematics(player);
    if (sv)
    {
        s_slots.reserve(sv->size());
        for (PlayerDraftSchematics::const_iterator it = sv->begin(); it != sv->end(); ++it)
            s_slots.push_back(new DraftSchematicInfo(*it));
        sortSlots();
    }
    emitChanged(player);
}

const DraftSchematicInfo *DraftSchematicManager::cacheDraftSchematic(const std::pair<uint32_t, uint32_t> &crc)
{
    if (!s_ready)
        refresh();

    const DraftSchematicInfo *dsi = findDraftSchematic(crc);
    if (!dsi)
    {
        dsi = new DraftSchematicInfo(crc);
        s_slots.push_back(dsi);
        sortSlots();
    }
    return dsi;
}

void DraftSchematicManager::addDraftSchematic(const std::pair<uint32_t, uint32_t> &crc)
{
    cacheDraftSchematic(crc);
    const void *const player = playerCreature();
    if (player)
        emitChanged(player);
}

void DraftSchematicManager::removeDraftSchematic(const std::pair<uint32_t, uint32_t> &crc)
{
    if (!s_ready)
        refresh();

    for (InfoVector::iterator it = s_slots.begin(); it != s_slots.end(); ++it)
    {
        const Info *const info = *it;
        if (info->getDraftSchematicTemplate() == crc)
        {
            delete const_cast<Info *>(info);
            s_slots.erase(it);
            break;
        }
    }

    const void *const player = playerCreature();
    if (player)
        emitChanged(player);
}

bool DraftSchematicManager::playerHasDraftSchematic(const std::pair<uint32_t, uint32_t> &crc)
{
    const void *const player = playerCreature();
    if (player)
    {
        const PlayerDraftSchematics *const sv = playerSchematics(player);
        if (sv)
        {
            for (PlayerDraftSchematics::const_iterator it = sv->begin(); it != sv->end(); ++it)    // linear scan, first/second compared
                if (it->first == crc.first && it->second == crc.second)
                    return true;
        }
    }
    return false;
}

const DraftSchematicInfo *DraftSchematicManager::findDraftSchematicForObject(const ClientObject *clientObject)
{
    if (!s_ready)
        refresh();

    for (InfoVector::iterator it = s_slots.begin(); it != s_slots.end(); ++it)
    {
        const Info *const info = *it;
        if (info->getClientObject() == clientObject)
            return info;
    }
    return 0;
}

const DraftSchematicInfo *DraftSchematicManager::findDraftSchematic(const std::pair<uint32_t, uint32_t> &crc)
{
    if (!s_ready)
        refresh();

    for (InfoVector::iterator it = s_slots.begin(); it != s_slots.end(); ++it)
    {
        const Info *const info = *it;
        if (info->getDraftSchematicTemplate() == crc)
            return info;
    }
    return 0;
}

void DraftSchematicManager::receiveDraftSlotsQueryResponse(const std::pair<uint32_t, uint32_t> &draftSchematicCrc,
                                                           const DraftSchematicInfo::SlotVector &slots, int complexity,
                                                           int manufactureSchematicVolume)
{
    DraftSchematicInfo *const info = const_cast<DraftSchematicInfo *>(findDraftSchematic(draftSchematicCrc));
    if (!info)
    {
        Warning("Received draft slots query response for unknown draft schematic: [%lu]", static_cast<unsigned long>(draftSchematicCrc.first));
        return;
    }
    info->setSlots(slots);
    info->setComplexity(complexity);
    info->setManufactureSchematicVolume(manufactureSchematicVolume);
}

void DraftSchematicManager::receiveResourceWeights(const std::pair<uint32_t, uint32_t> &draftSchematicCrc,
                                                   const DraftSchematicInfo::AttribWeightVector &assemblyWeights,
                                                   const DraftSchematicInfo::AttribWeightVector &resourceMaxWeights)
{
    DraftSchematicInfo *const info = const_cast<DraftSchematicInfo *>(findDraftSchematic(draftSchematicCrc));
    if (!info)
    {
        // same string as the slots response in the original
        Warning("Received draft slots query response for unknown draft schematic: [%lu]", static_cast<unsigned long>(draftSchematicCrc.first));
        return;
    }
    info->setResourceWeights(assemblyWeights, resourceMaxWeights);
}

void DraftSchematicManager::requestDraftSlots(const DraftSchematicInfo *info)
{
    if (!info)
        return;
    s_requestDraftSlotsBatch.push_back(info);
}

void DraftSchematicManager::requestResourceWeights(const DraftSchematicInfo *info)
{
    if (!info)
        return;
    s_requestResourceWeightsBatch.push_back(info);
}

void DraftSchematicManager::update(float)
{
    if (!s_requestDraftSlotsBatch.empty())
    {
        std::string params;
        char buffer[64];
        static const uint32_t hash_reqSlotsBatch = Crc::normalizeAndCalculate("requestDraftSlotsBatch");
        for (InfoVector::iterator i = s_requestDraftSlotsBatch.begin(); i != s_requestDraftSlotsBatch.end(); ++i)
        {
            if (!*i)
                continue;
            std::snprintf(buffer, sizeof(buffer), "%lu %lu", static_cast<unsigned long>((*i)->getServerDraftSchematicTemplate()),
                          static_cast<unsigned long>((*i)->getSharedDraftSchematicTemplate()));
            params += buffer;
            params += " ";
        }
        if (s_host)
            s_host->enqueueCommand(hash_reqSlotsBatch, params);
        s_requestDraftSlotsBatch.clear();
    }

    if (!s_requestResourceWeightsBatch.empty())
    {
        std::string params;
        char buffer[64];
        static const uint32_t hash_reqWeightsBatch = Crc::normalizeAndCalculate("requestResourceWeightsBatch");
        for (InfoVector::iterator i = s_requestResourceWeightsBatch.begin(); i != s_requestResourceWeightsBatch.end(); ++i)
        {
            if (!*i)
                continue;
            // _itoa(int, buf, 10): the crc is printed SIGNED (a crc >= 0x80000000 comes out negative) -- verified against the original
            std::snprintf(buffer, sizeof(buffer), "%d", static_cast<int>((*i)->getServerDraftSchematicTemplate()));
            params += buffer;
            params += " ";
        }
        if (s_host)
            s_host->enqueueCommand(hash_reqWeightsBatch, params);
        s_requestResourceWeightsBatch.clear();
    }
}

void DraftSchematicManager::onPlayerSetup(const void *creature)
{
    if (s_host && creature == s_host->getPlayerObject())
        refresh();
}

void DraftSchematicManager::onDraftSchematicAdded(const void *player, const std::pair<uint32_t, uint32_t> &crc)
{
    if (s_host && player == s_host->getPlayerObject())
        addDraftSchematic(crc);
}

void DraftSchematicManager::onDraftSchematicRemoved(const void *player, const std::pair<uint32_t, uint32_t> &crc)
{
    if (s_host && player == s_host->getPlayerObject())
        removeDraftSchematic(crc);
}

size_t DraftSchematicManager::getCachedCount()
{
    return s_slots.size();
}

const DraftSchematicInfo *DraftSchematicManager::getCachedInfoAt(size_t index)
{
    return index < s_slots.size() ? s_slots[index] : 0;
}

bool DraftSchematicManager::isReady()
{
    return s_ready;
}

size_t DraftSchematicManager::getPendingSlotRequests()
{
    return s_requestDraftSlotsBatch.size();
}

size_t DraftSchematicManager::getPendingWeightRequests()
{
    return s_requestResourceWeightsBatch.size();
}
