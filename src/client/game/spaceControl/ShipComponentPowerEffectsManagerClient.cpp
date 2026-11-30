// ShipComponentPowerEffectsManagerClient.cpp -- see ShipComponentPowerEffectsManagerClient.h.
#include "ShipComponentPowerEffectsManagerClient.h"

#include "Audio.h"
#include "AudioServices.h"
#include "Crc.h"
#include "DataTable.h"
#include "DataTableManager.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "ObjectAudioAdapter.h"
#include "ShipChassis.h"
#include "ShipChassisSlotType.h"
#include "ShipComponentType.h"
#include "ShipObject.h"

#include <map>
#include <utility>

namespace
{
    typedef std::pair<std::string, std::string> DisableEnableSounds;               // (disabled, enabled) sound of a component type
    typedef std::map<int, DisableEnableSounds> SoundComponentMap;                  // by ShipComponentType (11 = default)
    typedef std::map<uint32_t, SoundComponentMap> SoundShipComponentMap;           // by the crc of the chassis hit sound group
    SoundShipComponentMap s_soundShipComponentMap;
    bool s_installed = false;
    uint32_t s_defaultSoundGroupCrc = 0;                                           // Crc of "default", written by the static initialiser
    bool s_defaultCrcInitialised = false;
    const std::string s_empty;

    uint32_t defaultSoundGroupCrc()
    {
        if (!s_defaultCrcInitialised)
        {
            s_defaultCrcInitialised = true;
            s_defaultSoundGroupCrc = Crc::normalizeAndCalculate("default");
        }
        return s_defaultSoundGroupCrc;
    }

    // the data table columns
    enum DataTableColumn
    {
        DTC_type,
        DTC_default_disabled,
        DTC_default_enabled,
        DTC_weapon_disabled,
        DTC_weapon_enabled,
        DTC_booster_disabled,
        DTC_booster_enabled,
        DTC_engine_disabled,
        DTC_engine_enabled,
        DTC_reactor_disabled,
        DTC_reactor_enabled
    };

    void checkSoundExists(const std::string &soundName)
    {
        // the original asks TreeFile::exists
        AudioFileSystem *const fileSystem = AudioServices::getFileSystem();
        if (!fileSystem || !fileSystem->exists(soundName.c_str()))
            Warning("ShipComponentPowerEffectsManagerClient invalid sound [%s]", soundName.c_str());
    }
}

void ShipComponentPowerEffectsManagerClient::install()
{
    s_installed = true;
    ExitChain::add(&ShipComponentPowerEffectsManagerClient::remove, "ShipComponentPowerEffectsManager::remove");

    const std::string filename = "datatables/space/ship_power_sounds.iff";
    DataTable *const table = DataTableManager::getTable(filename, true);
    if (!table)
    {
        Warning("ShipComponentPowerEffectsManagerClient no such datatable [%s]", filename.c_str());
        return;
    }
    const int numRows = table->getNumRows();
    for (int row = 0; row < numRows; ++row)
    {
        const uint32_t crc = Crc::normalizeAndCalculate(table->getStringValue(DTC_type, row).c_str());
        SoundComponentMap &components = s_soundShipComponentMap[crc];

        const DisableEnableSounds defaults(table->getStringValue(DTC_default_disabled, row), table->getStringValue(DTC_default_enabled, row));
        const DisableEnableSounds weapon(table->getStringValue(DTC_weapon_disabled, row), table->getStringValue(DTC_weapon_enabled, row));
        const DisableEnableSounds booster(table->getStringValue(DTC_booster_disabled, row), table->getStringValue(DTC_booster_enabled, row));
        const DisableEnableSounds engine(table->getStringValue(DTC_engine_disabled, row), table->getStringValue(DTC_engine_enabled, row));
        const DisableEnableSounds reactor(table->getStringValue(DTC_reactor_disabled, row), table->getStringValue(DTC_reactor_enabled, row));
        components[static_cast<int>(ShipComponentType::SCT_num_types)] = defaults;
        components[static_cast<int>(ShipComponentType::SCT_weapon)] = weapon;
        components[static_cast<int>(ShipComponentType::SCT_booster)] = booster;
        components[static_cast<int>(ShipComponentType::SCT_engine)] = engine;
        components[static_cast<int>(ShipComponentType::SCT_reactor)] = reactor;

        // every sound file has to exist (the order of the binary: default, weapon, booster, engine, reactor; disabled before enabled)
        checkSoundExists(defaults.first);
        checkSoundExists(defaults.second);
        checkSoundExists(weapon.first);
        checkSoundExists(weapon.second);
        checkSoundExists(booster.first);
        checkSoundExists(booster.second);
        checkSoundExists(engine.first);
        checkSoundExists(engine.second);
        checkSoundExists(reactor.first);
        checkSoundExists(reactor.second);
    }
    DataTableManager::close(filename);
}

void ShipComponentPowerEffectsManagerClient::remove()
{
    s_installed = false;
    s_soundShipComponentMap.clear();
}

bool ShipComponentPowerEffectsManagerClient::isInstalled()
{
    return s_installed;
}

int ShipComponentPowerEffectsManagerClient::getRowCount()
{
    return static_cast<int>(s_soundShipComponentMap.size());
}

const std::string &ShipComponentPowerEffectsManagerClient::findSoundNameForComponent(const ShipObject &ship, int componentType, bool disableEnable)
{
    const ShipChassis *const chassis = ShipChassis::findShipChassisByCrc(ship.getChassisType());
    if (!chassis)
    {
        Warning("ShipComponentPowerEffectsManagerClient invalid ship chassis for ship [%s]", ship.getDebugInformation().c_str());
        return s_empty;
    }

    const uint32_t hitSoundGroupCrc = Crc::normalizeAndCalculate(chassis->getHitSoundGroup().c_str());
    SoundShipComponentMap::const_iterator group = s_soundShipComponentMap.find(hitSoundGroupCrc);
    if (group == s_soundShipComponentMap.end())
    {
        // fall back to the default sound group
        group = s_soundShipComponentMap.find(defaultSoundGroupCrc());
        if (group == s_soundShipComponentMap.end())
        {
            Warning("ShipComponentPowerEffectsManagerClient invalid soundShipSlotMap");
            return s_empty;
        }
    }

    const SoundComponentMap &components = group->second;
    SoundComponentMap::const_iterator component = components.find(componentType);
    if (component == components.end())
    {
        // fall back to the default component type
        component = components.find(static_cast<int>(ShipComponentType::SCT_num_types));
        if (component == components.end())
        {
            Warning("ShipComponentPowerEffectsManagerClient invalid soundShipSlotMap");
            return s_empty;
        }
    }
    return disableEnable ? component->second.first : component->second.second;
}

const std::string &ShipComponentPowerEffectsManagerClient::findSoundNameForSlot(const ShipObject &ship, int chassisSlot, bool disableEnable)
{
    return findSoundNameForComponent(ship, ShipChassisSlotType::getComponentTypeForSlot(static_cast<ShipChassisSlotType::Type>(chassisSlot)), disableEnable);
}

// the enabled sound is the second of the pair (the flag passed to the finder is false)
void ShipComponentPowerEffectsManagerClient::playEnableEffect(ShipObject &ship, int chassisSlot)
{
    const std::string &soundName = findSoundNameForSlot(ship, chassisSlot, false);
    if (soundName.empty())
    {
        Warning("ShipComponentPowerEffectsManagerClient::playEnableEffect() failed");
        return;
    }
    Audio::attachSound(soundName.c_str(), ObjectAudio::adapterFor(&ship), 0);
}

void ShipComponentPowerEffectsManagerClient::playDisableEffect(ShipObject &ship, int chassisSlot)
{
    const std::string &soundName = findSoundNameForSlot(ship, chassisSlot, true);
    if (soundName.empty())
    {
        Warning("ShipComponentPowerEffectsManagerClient::playDisableEffect() failed");
        return;
    }
    Audio::attachSound(soundName.c_str(), ObjectAudio::adapterFor(&ship), 0);
}
