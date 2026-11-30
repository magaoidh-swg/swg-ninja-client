// SetupSharedGame.cpp -- see SetupSharedGame.h.
#include "SetupSharedGame.h"

#include "AppearanceManager.h"
#include "AsteroidGenerationManager.h"
#include "ClientCombatManagerSupport.h"
#include "ConfigSharedGame.h"
#include "ExitChain.h"
#include "GameDataLocalization.h"
#include "GameLanguageManager.h"
#include "GameScheduler.h"
#include "HyperspaceManager.h"
#include "LocalizationManager.h"
#include "MoodManager.h"
#include "MountValidScaleRangeTable.h"
#include "NebulaManager.h"
#include "PlayerFormationManager.h"
#include "ShipChassis.h"
#include "ShipComponentAttachmentManager.h"
#include "ShipComponentDescriptor.h"
#include "ShipComponentWeaponManager.h"
#include "ShipSlotIdManager.h"
#include "ShipTurretManager.h"
#include "SpatialChatManager.h"
#include "StringId.h"
#include "TextManager.h"
#include "TravelManager.h"
#include "TreeFileFactory.h"
#include "UtilityDiag.h"
#include "WearableAppearanceMap.h"

namespace
{
    bool s_installed = false;
    void removeSpatialChat() { SpatialChatManager::remove(); }
    void removeMood() { MoodManager::remove(); }
    void removeAtExit() { SetupSharedGame::remove(); }
    void removeLocalization()
    {
        GameDataLocalization::setLocalizer(0);
        LocalizationManager::remove();
    }

    // the sharedGame managers' localize seam (GameDataLocalization.h) served by the real StringId: StringId(table, name).localize
    // the by-value form the managers call: an unknown id yields what getLocalizedStringValue left in the result)
    bool localizeWithStringId(const std::string &table, const std::string &name, GameDataUnicodeString &out)
    {
        const Unicode::String text = StringId(table, name).localize();
        out.assign(text.begin(), text.end());
        return true;
    }
}

SetupSharedGame::Data::Data() :
    m_debugBadStringsFunc(0),
    m_useGameScheduler(false),
    m_useMountValidScaleRangeTable(false),
    m_useWearableAppearanceMap(true),
    m_useClientCombatManagerSupport(false),
    m_localizationTreeFile(0),
    m_installCustomizationManager(0),
    m_installSharedImageDesignerManager(0),
    m_installAssetCustomizationManager(0)
{
}

void SetupSharedGame::install(const Data &data, const ConfigFile &config)
{
    s_installed = true;

    ConfigSharedGame::install(config);

    SpatialChatManager::install();
    ExitChain::add(removeSpatialChat, "SpatialChatManager::remove");
    MoodManager::install();
    ExitChain::add(removeMood, "MoodManager::remove");

    // LocalizationManager::install(new TreeFileFactory, { ConfigSharedGame::getDefaultLocale }, getDebugStringIds, data +0
    // getDisplayBadStringIds), then the exit chain entry "LocalizationManager::remove"
    if (data.getLocalizationTreeFile())
    {
        Unicode::UnicodeNarrowStringVector locales;
        locales.push_back(ConfigSharedGame::getDefaultLocale());
        LocalizationManager::install(new TreeFileFactory(data.getLocalizationTreeFile()), locales, ConfigSharedGame::getDebugStringIds(),
                                     reinterpret_cast<LocalizationManager::DebugBadStringsFunc>(data.m_debugBadStringsFunc),
                                     ConfigSharedGame::getDisplayBadStringIds());
        ExitChain::add(removeLocalization, "LocalizationManager::remove");
        GameDataLocalization::setLocalizer(&localizeWithStringId);
    }
    else
        UtilityDiag::unimplemented("SetupSharedGame::install: LocalizationManager::install -- no TreeFile given (Data::setLocalizationTreeFile)");

    TravelManager::install();

    if (data.getUseGameScheduler())
        GameScheduler::install();                           // swg_shared_game_packaging; adds its own exit chain entry
    AppearanceManager::install(config);                     // swg_shared_game_player
    if (data.getInstallCustomizationManager())
        data.getInstallCustomizationManager()();
    else
        UtilityDiag::unimplemented("SetupSharedGame::install: CustomizationManager::install -- no install function given (Data::setCustomizationInstallFunctions)");
    if (data.getInstallSharedImageDesignerManager())
        data.getInstallSharedImageDesignerManager()();
    else
        UtilityDiag::unimplemented("SetupSharedGame::install: SharedImageDesignerManager::install -- no install function given (Data::setCustomizationInstallFunctions)");
    TextManager::install();                                 // the profanity filter table; adds its own exit chain entry

    GameLanguageManager::install();

    ShipChassis::install();                                 // swg_shared_game_ship
    ShipComponentDescriptor::install();
    ShipComponentWeaponManager::install();                  // swg_shared_game_space
    ShipComponentAttachmentManager::install();              // also registers the ShipDataHooks CRC update hooks
    ShipSlotIdManager::install();
    ShipTurretManager::install();
    if (data.getInstallAssetCustomizationManager())
        data.getInstallAssetCustomizationManager()();       // AssetCustomizationManager::install ("customization/asset_customization_manager.iff")
    else
        UtilityDiag::unimplemented("SetupSharedGame::install: AssetCustomizationManager::install -- no install function given (Data::setCustomizationInstallFunctions)");

    if (data.getUseMountValidScaleRangeTable())
        MountValidScaleRangeTable::install("datatables/mount/valid_scale_range.iff");
    if (data.getUseWearableAppearanceMap())
        WearableAppearanceMap::install("datatables/appearance/wearable_appearance_map.iff");
    if (data.getUseClientCombatManagerSupport())
        ClientCombatManagerSupport::install("combat/combat_manager.iff");

    AsteroidGenerationManager::install();
    NebulaManager::install();
    HyperspaceManager::install();
    PlayerFormationManager::install();                      // swg_shared_game_player

    ExitChain::add(removeAtExit, "SetupSharedGameNamespace::remove");
}

void SetupSharedGame::remove() { s_installed = false; }
bool SetupSharedGame::isInstalled() { return s_installed; }
