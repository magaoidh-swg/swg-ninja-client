#include "CreationPlayerBindings.h"
#include "ClientObject.h"
#include "ClientObjectExternals.h"
#include "ConfigClientGame.h"
#include "ConfigFile.h"
#include "ContainerInterface.h"
#include "CreatureObject.h"
#include "CuiSkillManager.h"
#include "DataTableManager.h"
#include "NetworkIdManager.h"
#include "PlayerCreationManager.h"
#include "PlayerCreationManagerClient.h"
#include "SkillManager.h"
#include "SkillObject.h"
#include "SpeciesRestrictions.h"
#include "SwgCuiCreationHost.h"
#include "SwgCuiCustomizationHost.h"
#include "SwgCuiLoginHost.h"
#include "PlayerObject.h"

namespace
{
    bool s_installed = false, s_locationsLoaded = false, s_biographyInstalled = false;
    SwgCuiCreationHost::Services s_biographyPrevious;
    SwgCuiCreationHost::Services s_previous;
    SwgCuiCustomizationHost::Services s_customPrevious;
    SwgCuiCreationHost::LocationStatusVector s_locations;
    SwgCuiCreationHost::LocationStatusVector locations()
    {
        // first use reads the eight columns in order and
        // marks the cache loaded even when the file was unavailable.
        if (!s_locationsLoaded)
        {
            DataTable *const table = DataTableManager::getTable("datatables/creation/starting_locations.iff", true);
            if (table) for (int row = 0; row < table->getNumRows(); ++row)
            {
                SwgCuiCreationHost::StartingLocationData d;
                d.name = table->getStringValue(0, row); d.planet = table->getStringValue(1, row);
                d.x = table->getFloatValue(2, row); d.y = table->getFloatValue(3, row); d.z = table->getFloatValue(4, row);
                d.cellId = table->getStringValue(5, row); d.image = table->getStringValue(6, row); d.descriptionId = table->getStringValue(7, row);
                s_locations.push_back(std::make_pair(d, true));
            }
            s_locationsLoaded = true;
        }
        return s_locations;
    }
}

void CreationPlayerBindings::install(const ConfigFile &config)
{
    if (s_installed) return;
    PlayerCreationManagerClient::install(config);
    auto &c = SwgCuiCreationHost::services();
    auto &u = SwgCuiCustomizationHost::services();
    s_previous = c; s_customPrevious = u;
    c.setupPlayer = [](void *o, const std::string &profession) { if (o) PlayerCreationManagerClient::setupPlayer(*static_cast<CreatureObject *>(o), profession); };
    c.getSkillNames = [](const void *o) {
        std::vector<std::string> result;
        if (o) for (const SkillObject *skill : static_cast<const CreatureObject *>(o)->getSkills())
            if (skill) result.push_back(skill->getSkillName());
        return result;
    };
    c.getAttribute = [](const void *o, int attribute) { return o ? static_cast<const CreatureObject *>(o)->getAttribute(attribute) : 0; };
    c.getProfessionNames = []() { std::vector<std::string> names; PlayerCreationManager::getProfessionVector(names, ""); return names; };
    c.professionSkillExists = [](const std::string &name) { return SkillManager::getInstance().getSkill(name) != nullptr; };
    c.localizeSkillName = [](const std::string &name) { Unicode::String result; CuiSkillManager::localizeSkillName(name, result); return result; };
    c.localizeSkillDescription = [](const std::string &name) { Unicode::String result; CuiSkillManager::localizeSkillDescription(name, result); return result; };
    c.getStartingLocations = &locations;
    const std::string defaultLocation = config.getKeyString("ClientGame", "defaultStartLocation", 0, "bestine");
    const std::string playerName = config.getKeyString("ClientGame", "playerName", 0, "player");
    c.getDefaultStartLocation = [defaultLocation]() { return defaultLocation; };
    c.getPlayerName = [playerName]() { return playerName; };
    c.isAdminEnabled = &ConfigClientGame::getAdminEnabled;          // [ClientGame] 0fd345d9, read by ConfigClientGame::install (asked by the biography / creation screens)
    installBiographyEditor();
    u.getCharacterCreationLoadoutsEnabled = &PlayerCreationManagerClient::getLoadoutsEnabled;
    u.getSkillStatisticModifiers = [](const std::string &name, std::vector<std::pair<std::string, int> > &out) {
        const SkillObject *const skill = SkillManager::getInstance().getSkill(name);
        if (!skill) return false;
        out = skill->getStatisticModifiers(); return true;
    };
    u.localizeSkillModName = [](const std::string &name) { Unicode::String result; CuiSkillManager::localizeSkillModName(name, result); return result; };
    u.canCreateCharacter = &SpeciesRestrictions::canCreateCharacter;
    u.getGameFeatureBits = []() { auto &login = SwgCuiLoginHost::services(); return login.getGameFeatureBits ? login.getGameFeatureBits() : 0u; };
    s_installed = true;
}

// The biography editor (SwgCuiBiographyEdit, opened by the "editBiography" action) talks to the player objects through these eight hooks
void CreationPlayerBindings::installBiographyEditor()
{
    if (s_biographyInstalled) return;
    auto &c = SwgCuiCreationHost::services();
    s_biographyPrevious = c;
    s_biographyInstalled = true;
    c.findPlayerObject = [](int64_t networkId) -> void * {                               // the cached id's object -> ClientObject (vtable +0x44) -> CreatureObject (+0x60) -> PlayerObject
        Object *const object = NetworkIdManager::getObjectById(NetworkId(networkId));
        ClientObject *const client = object ? object->asClientObject() : nullptr;
        CreatureObject *const creature = client ? client->asCreatureObject() : nullptr;
        return creature ? static_cast<void *>(creature->getPlayerObject()) : nullptr;
    };
    c.isNetworkIdValid = [](int64_t networkId) { return networkId != 0; };                // the id is not the invalid (zero) one
    c.getPlayerCreature = [](const void *player) -> void * {                              // ContainerInterface::getContainedByObject
        return player ? static_cast<void *>(const_cast<Object *>(ContainerInterface::getContainedByObject(*static_cast<const PlayerObject *>(player)))) : nullptr;
    };
    c.getCreatureLocalizedName = [](const void *creature) {
        const ClientObject *const client = creature ? static_cast<const Object *>(creature)->asClientObject() : nullptr;
        return client ? client->getLocalizedName() : Unicode::String();
    };
    c.playerHaveBiography = [](const void *player) { return player && static_cast<const PlayerObject *>(player)->isBiographyRetrieved(); };
    c.playerGetBiography = [](const void *player) { return player ? static_cast<const PlayerObject *>(player)->getBiography() : Unicode::String(); };
    c.playerSetHaveBiography = [](const void *player, bool have) { if (player) const_cast<PlayerObject *>(static_cast<const PlayerObject *>(player))->setBiographyRetrieved(have); };
    c.enqueueCommandTarget = [](uint32_t crcHash, int64_t target, const Unicode::String &params) {      // ClientCommandQueue::enqueueCommand (through the object seam)
        ClientObjectExternals::hooks().enqueueCommand(crcHash, NetworkId(target), params);
    };
}

void CreationPlayerBindings::removeBiographyEditor()
{
    if (!s_biographyInstalled) return;
    auto &c = SwgCuiCreationHost::services();
    c.findPlayerObject = s_biographyPrevious.findPlayerObject; c.isNetworkIdValid = s_biographyPrevious.isNetworkIdValid; c.getPlayerCreature = s_biographyPrevious.getPlayerCreature;
    c.getCreatureLocalizedName = s_biographyPrevious.getCreatureLocalizedName; c.playerHaveBiography = s_biographyPrevious.playerHaveBiography;
    c.playerGetBiography = s_biographyPrevious.playerGetBiography; c.playerSetHaveBiography = s_biographyPrevious.playerSetHaveBiography;
    c.enqueueCommandTarget = s_biographyPrevious.enqueueCommandTarget;
    s_biographyPrevious = SwgCuiCreationHost::Services();
    s_biographyInstalled = false;
}

void CreationPlayerBindings::remove()
{
    if (!s_installed) return;
    auto &c = SwgCuiCreationHost::services(); auto &u = SwgCuiCustomizationHost::services();
    // Restore only the services this module owns, preserving other creation tracks.
    c.setupPlayer = s_previous.setupPlayer; c.getSkillNames = s_previous.getSkillNames; c.getAttribute = s_previous.getAttribute;
    c.getProfessionNames = s_previous.getProfessionNames; c.professionSkillExists = s_previous.professionSkillExists;
    c.localizeSkillName = s_previous.localizeSkillName; c.localizeSkillDescription = s_previous.localizeSkillDescription;
    c.getStartingLocations = s_previous.getStartingLocations; c.getDefaultStartLocation = s_previous.getDefaultStartLocation; c.getPlayerName = s_previous.getPlayerName;
    c.isAdminEnabled = s_previous.isAdminEnabled;
    removeBiographyEditor();
    u.getCharacterCreationLoadoutsEnabled = s_customPrevious.getCharacterCreationLoadoutsEnabled;
    u.getSkillStatisticModifiers = s_customPrevious.getSkillStatisticModifiers; u.localizeSkillModName = s_customPrevious.localizeSkillModName;
    u.canCreateCharacter = s_customPrevious.canCreateCharacter; u.getGameFeatureBits = s_customPrevious.getGameFeatureBits;
    s_previous = SwgCuiCreationHost::Services(); s_customPrevious = SwgCuiCustomizationHost::Services();
    s_locations.clear(); s_locationsLoaded = false; SpeciesRestrictions::clear(); s_installed = false;
}
bool CreationPlayerBindings::isInstalled() { return s_installed; }
