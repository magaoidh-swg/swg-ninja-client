// ShipTargetAppearanceManager.cpp -- see ShipTargetAppearanceManager.h.
#include "ShipTargetAppearanceManager.h"

#include "AppearanceTemplate.h"
#include "AppearanceTemplateList.h"
#include "Audio.h"
#include "ClientEffectTemplate.h"
#include "ClientEffectTemplateList.h"
#include "Crc.h"
#include "CrcStrings.h"
#include "DataTable.h"
#include "ExitChain.h"
#include "IffSource.h"
#include "InstallTimer.h"
#include "UtilityDiag.h"

#include <initializer_list>
#include <map>
#include <string>

namespace
{
    using Appearance = AppearanceTemplate const *;
    using Effect = ClientEffectTemplate const *;

    // One row of the table (operator new 0xf8; constructor, destructor).  The names come first, the fetched resources follow.
    struct Entry
    {
        // +0x00 .. +0x30: chassis, the normal / enemy reticle and the normal / enemy component reticle
        std::string chassisType;
        std::string targetAppearanceName, targetAppearanceEnemyName;
        std::string targetComponentAppearanceName, targetComponentAppearanceEnemyName;
        // +0x3c .. +0x48
        float silhouette = 1.0f;
        bool useparentorientation = true;
        float scale = 1.0f;
        CrcLowerString hardpoint;
        // +0x58 .. +0xc4: activation, deactivation, acquiring and acquired
        std::string activateEffectName, activateEffectEnemyName, activateSoundName;
        std::string deactivateEffectName, deactivateEffectEnemyName, deactivateSoundName;
        std::string targetAcquiringName, targetAcquiringSoundName;
        std::string targetAcquiredName, targetAcquiredSoundName;
        // +0xd0 .. +0xf4: the resources fetched for the names above
        Appearance targetAppearance = nullptr, targetAppearanceEnemy = nullptr;
        Appearance targetComponentAppearance = nullptr, targetComponentAppearanceEnemy = nullptr;
        Effect activateEffect = nullptr, activateEffectEnemy = nullptr;
        Effect deactivateEffect = nullptr, deactivateEffectEnemy = nullptr;
        Effect targetAcquiringEffect = nullptr;
        Appearance targetAcquiredAppearance = nullptr;

        Entry() = default;
        Entry(Entry const &) = delete;
        Entry &operator=(Entry const &) = delete;

        // the four reticles, the four (de)activation effects, then the acquired reticle and the acquiring effect
        ~Entry()
        {
            for (Appearance a : { targetAppearance, targetAppearanceEnemy, targetComponentAppearance, targetComponentAppearanceEnemy })
                giveBack(a);
            for (Effect e : { activateEffect, activateEffectEnemy, deactivateEffect, deactivateEffectEnemy })
                giveBack(e);
            giveBack(targetAcquiredAppearance);
            giveBack(targetAcquiringEffect);
        }

    private:
        static void giveBack(Appearance a)
        {
            if (a != nullptr)
                AppearanceTemplateList::release(a);
        }
        static void giveBack(Effect e)
        {
            if (e != nullptr)
                e->release();
        }
    };

    // the string columns of the table in column order (0 .. 18 minus the float / int / hardpoint columns 5, 6, 7 and 8)
    struct TextColumn
    {
        int column;
        std::string Entry::*field;
    };
    TextColumn const cs_textColumns[] = {
        { 0, &Entry::chassisType },
        { 1, &Entry::targetAppearanceName },
        { 2, &Entry::targetAppearanceEnemyName },
        { 3, &Entry::targetComponentAppearanceName },
        { 4, &Entry::targetComponentAppearanceEnemyName },
        { 9, &Entry::activateEffectName },
        { 10, &Entry::activateEffectEnemyName },
        { 11, &Entry::activateSoundName },
        { 12, &Entry::deactivateEffectName },
        { 13, &Entry::deactivateEffectEnemyName },
        { 14, &Entry::deactivateSoundName },
        { 15, &Entry::targetAcquiringName },
        { 16, &Entry::targetAcquiringSoundName },
        { 17, &Entry::targetAcquiredName },
        { 18, &Entry::targetAcquiredSoundName },
    };
    int const cs_silhouetteColumn = 5;
    int const cs_orientationColumn = 6;
    int const cs_scaleColumn = 7;
    int const cs_hardpointColumn = 8;

    char const *const cs_tablePath = "datatables/space/ship_target_appearance.iff";
    bool s_installed = false;
    std::map<uint32_t, Entry *> s_entries;        // keyed by the crc of the chassis name

    Appearance fetchAppearance(std::string const &name)
    {
        if (name.empty())
            return nullptr;
        return AppearanceTemplateList::fetch(name.c_str());
    }

    Effect fetchEffect(std::string const &name)
    {
        if (name.empty())
            return nullptr;
        return ClientEffectTemplateList::fetch(CrcLowerString(name.c_str()));
    }

    // a lower bound walk of the tree that only accepts the exact crc
    Entry *exactEntry(uint32_t crc)
    {
        auto const hit = s_entries.find(crc);
        if (hit == s_entries.end())
            return nullptr;
        return hit->second;
    }

    // chassis without a row of their own use the "default" row (its crc is)
    Entry const *entryFor(uint32_t chassisCrc)
    {
        if (Entry const *const own = exactEntry(chassisCrc))
            return own;
        return exactEntry(Crc::normalizeAndCalculate("default"));
    }

    // the enemy variant when it is wanted and present, the normal one otherwise
    template <typename T>
    T pick(bool enemy, T enemyVariant, T normal)
    {
        return (enemy && enemyVariant != nullptr) ? enemyVariant : normal;
    }

    // Audio::playSound of one sound name, without a cell
    void playNamedSound(std::string Entry::*field, uint32_t chassisCrc)
    {
        if (Entry const *const entry = entryFor(chassisCrc))
            Audio::playSound((entry->*field).c_str(), static_cast<AudioCell const *>(nullptr));
    }
}

void ShipTargetAppearanceManager::install()
{
    InstallTimer const timer("ShipTargetAppearanceManager::install");
    s_installed = true;

    Iff source;
    if (!IffSource::open(cs_tablePath, source, true))
    {
        UtilityDiag::warning("ShipTargetAppearanceManager no such datatable [%s]", cs_tablePath);
    }
    else
    {
        DataTable table;
        table.load(source);

        int const rows = table.getNumRows();
        for (int row = 0; row < rows; ++row)
        {
            Entry *const entry = new Entry;
            for (TextColumn const &text : cs_textColumns)
                entry->*text.field = table.getStringValue(text.column, row);
            entry->silhouette = table.getFloatValue(cs_silhouetteColumn, row);
            entry->useparentorientation = table.getIntValue(cs_orientationColumn, row) > 0;
            entry->scale = table.getFloatValue(cs_scaleColumn, row);
            entry->hardpoint = CrcLowerString(table.getStringValue(cs_hardpointColumn, row).c_str());

            // deviation: the original inserts (std::map keeps the first row of a chassis), then fetches the resources of a duplicate row anyway and
            // leaks it; a duplicate is dropped here
            uint32_t const crc = Crc::normalizeAndCalculate(entry->chassisType.c_str());
            if (!s_entries.insert(std::make_pair(crc, entry)).second)
            {
                delete entry;
                continue;
            }

            // the fetch order of the original
            entry->targetAppearance = fetchAppearance(entry->targetAppearanceName);
            entry->targetAppearanceEnemy = fetchAppearance(entry->targetAppearanceEnemyName);
            entry->targetComponentAppearance = fetchAppearance(entry->targetComponentAppearanceName);
            entry->targetComponentAppearanceEnemy = fetchAppearance(entry->targetComponentAppearanceEnemyName);
            entry->activateEffect = fetchEffect(entry->activateEffectName);
            entry->activateEffectEnemy = fetchEffect(entry->activateEffectEnemyName);
            entry->deactivateEffect = fetchEffect(entry->deactivateEffectName);
            entry->deactivateEffectEnemy = fetchEffect(entry->deactivateEffectEnemyName);
            entry->targetAcquiredAppearance = fetchAppearance(entry->targetAcquiredName);
            entry->targetAcquiringEffect = fetchEffect(entry->targetAcquiringName);
        }
    }

    ExitChain::add(ShipTargetAppearanceManager::remove, "ShipTargetAppearanceManager::remove");
}

void ShipTargetAppearanceManager::remove()
{
    s_installed = false;
    for (auto &node : s_entries)
        delete node.second;
    s_entries.clear();
}

bool ShipTargetAppearanceManager::isInstalled() { return s_installed; }
int ShipTargetAppearanceManager::getEntryCount() { return static_cast<int>(s_entries.size()); }

AppearanceTemplate const *ShipTargetAppearanceManager::getAppearanceTemplate(uint32_t chassisType, bool isEnemy)
{
    Entry const *const entry = entryFor(chassisType);
    if (entry == nullptr)
        return nullptr;
    return pick(isEnemy, entry->targetAppearanceEnemy, entry->targetAppearance);
}

AppearanceTemplate const *ShipTargetAppearanceManager::getAppearanceTemplateForComponent(uint32_t chassisType, bool isEnemy)
{
    Entry const *const entry = entryFor(chassisType);
    if (entry == nullptr)
        return nullptr;
    return pick(isEnemy, entry->targetComponentAppearanceEnemy, entry->targetComponentAppearance);
}

// the activation pair (+0xe0 / +0xe4) or the deactivation pair (+0xe8 / +0xec)
ClientEffectTemplate const *ShipTargetAppearanceManager::getClientEffectTemplate(uint32_t chassisType, bool isActive, bool isEnemy)
{
    Entry const *const entry = entryFor(chassisType);
    if (entry == nullptr)
        return nullptr;
    if (isActive)
        return pick(isEnemy, entry->activateEffectEnemy, entry->activateEffect);
    return pick(isEnemy, entry->deactivateEffectEnemy, entry->deactivateEffect);
}

// 1 without a row
float ShipTargetAppearanceManager::getScale(uint32_t chassisType)
{
    Entry const *const entry = entryFor(chassisType);
    return (entry != nullptr) ? entry->scale : 1.0f;
}

// 0 without a row
float ShipTargetAppearanceManager::getSilhouetteDistance(uint32_t chassisType)
{
    Entry const *const entry = entryFor(chassisType);
    return (entry != nullptr) ? entry->silhouette : 0.0f;
}

bool ShipTargetAppearanceManager::useParentOrientation(uint32_t chassisType)
{
    Entry const *const entry = entryFor(chassisType);
    return (entry != nullptr) && entry->useparentorientation;
}

// a row whose hardpoint string is null answers the empty name too
CrcLowerString const &ShipTargetAppearanceManager::getHardpointName(uint32_t chassisType)
{
    Entry const *const entry = entryFor(chassisType);
    if (entry == nullptr || entry->hardpoint.getString() == nullptr)
        return CrcLowerString::getEmpty();
    return entry->hardpoint;
}

AppearanceTemplate const *ShipTargetAppearanceManager::getAcquiredAppearanceTemplate(uint32_t chassisType)
{
    Entry const *const entry = entryFor(chassisType);
    return (entry != nullptr) ? entry->targetAcquiredAppearance : nullptr;
}

ClientEffectTemplate const *ShipTargetAppearanceManager::getAcquiringEffectTemplate(uint32_t chassisType)
{
    Entry const *const entry = entryFor(chassisType);
    return (entry != nullptr) ? entry->targetAcquiringEffect : nullptr;
}

void ShipTargetAppearanceManager::playActivateSound(uint32_t chassisType) { playNamedSound(&Entry::activateSoundName, chassisType); }
void ShipTargetAppearanceManager::playDeactivateSoundName(uint32_t chassisType) { playNamedSound(&Entry::deactivateSoundName, chassisType); }
void ShipTargetAppearanceManager::playTargetAcquiringSoundName(uint32_t chassisType) { playNamedSound(&Entry::targetAcquiringSoundName, chassisType); }
void ShipTargetAppearanceManager::playTargetAcquiredSoundName(uint32_t chassisType) { playNamedSound(&Entry::targetAcquiredSoundName, chassisType); }
