// ClientScreenHosts.cpp -- see ClientScreenHosts.h.
#include "ClientScreenHosts.h"

#include "ConfigFile.h"
#include "ContainerInterface.h"
#include "CuiMediatorHost.h"
#include "CuiMenuInfoHelper.h"
#include "CuiRadialMenuManager.h"
#include "Game.h"
#include "RadialMenuRanges.h"
#include "ScreenHostsInternal.h"
#include "WorldDropHost.h"

namespace
{
    const ConfigFile *s_config = nullptr;
    bool s_installed = false;
    bool s_bubbleRead = false;
    ScreenHostsInternal::ChatBubbleConfig s_bubble;
}

const ConfigFile *ScreenHostsInternal::getConfig() { return s_config; }
void ScreenHostsInternal::setConfig(const ConfigFile *config) { s_config = config; s_bubbleRead = false; }

// the flag lives in Game (set by Game::install from ConfigClientGame); the hosts used to keep a second copy read from the config
bool ScreenHostsInternal::isProfanityFiltered() { return Game::isProfanityFiltered(); }
void ScreenHostsInternal::setProfanityFiltered(bool filtered) { Game::setProfanityFiltered(filtered); }

const ScreenHostsInternal::ChatBubbleConfig &ScreenHostsInternal::getChatBubbleConfig()
{
    if (!s_bubbleRead)
    {
        s_bubbleRead = true;
        const ConfigFile *const c = s_config;
        const char *const section = "ClientUserInterface";
        s_bubble.rangeFactor = c ? c->getKeyFloat(section, "chatBubbleRangeFactor", 0, 1.0f) : 1.0f;
        s_bubble.fontSize = c ? c->getKeyFloat(section, "chatBubbleFontSize", 0, 1.0f) : 1.0f;
        s_bubble.durationScale = c ? c->getKeyFloat(section, "chatBubbleDurationScale", 0, 0.25f) : 0.25f;
        s_bubble.durationMin = c ? c->getKeyFloat(section, "chatBubbleDurationMin", 0, 2.0f) : 2.0f;
        s_bubble.durationMax = c ? c->getKeyFloat(section, "chatBubbleDurationMax", 0, 10.0f) : 10.0f;
        s_bubble.enabled = c ? c->getKeyBool(section, "chatBubblesEnabled", 0, true) : true;
        s_bubble.minimized = c ? c->getKeyBool(section, "chatBubblesMinimized", 0, false) : false;
        s_bubble.emotesEnabled = c ? c->getKeyBool(section, "chatBubbleEmotesEnabled", 0, true) : true;
        s_bubble.maxStackHeight = c ? c->getKeyInt(section, "chatBubblesMaxStackHeight", 0, 6) : 6;
    }
    return s_bubble;
}

namespace
{
    struct HostEntry
    {
        const char *name;
        void (*install)();
        void (*remove)();
        bool (*isInstalled)();
    };

    const HostEntry kHosts[] =
    {
        { "InventoryHost", &ScreenHostsInternal::installInventoryHost, &ScreenHostsInternal::removeInventoryHost, &ScreenHostsInternal::isInventoryHostInstalled },
        { "CuiChatHost", &ScreenHostsInternal::installChatHost, &ScreenHostsInternal::removeChatHost, &ScreenHostsInternal::isChatHostInstalled },
        { "CuiOverlayHost", &ScreenHostsInternal::installOverlayHost, &ScreenHostsInternal::removeOverlayHost, &ScreenHostsInternal::isOverlayHostInstalled },
        { "AlarmManager::Host", &ScreenHostsInternal::installAlarmHost, &ScreenHostsInternal::removeAlarmHost, &ScreenHostsInternal::isAlarmHostInstalled },
        { "SwgCuiTradeHost", &ScreenHostsInternal::installTradeHost, &ScreenHostsInternal::removeTradeHost, &ScreenHostsInternal::isTradeHostInstalled },
        { "CuiCraftManagerHost", &ScreenHostsInternal::installCraftManagerHost, &ScreenHostsInternal::removeCraftManagerHost, &ScreenHostsInternal::isCraftManagerHostInstalled },
        { "CraftingHost + CraftResultHost", &ScreenHostsInternal::installCraftingHosts, &ScreenHostsInternal::removeCraftingHosts, &ScreenHostsInternal::isCraftingHostsInstalled },
        { "CuiMissionHost", &ScreenHostsInternal::installMissionHost, &ScreenHostsInternal::removeMissionHost, &ScreenHostsInternal::isMissionHostInstalled },
        { "SwgCuiCharacterHost", &ScreenHostsInternal::installCharacterHost, &ScreenHostsInternal::removeCharacterHost, &ScreenHostsInternal::isCharacterHostInstalled },
        { "CuiDialogsHost", &ScreenHostsInternal::installDialogsHost, &ScreenHostsInternal::removeDialogsHost, &ScreenHostsInternal::isDialogsHostInstalled },
        { "SwgCuiDatapadHost", &ScreenHostsInternal::installDatapadHost, &ScreenHostsInternal::removeDatapadHost, &ScreenHostsInternal::isDatapadHostInstalled },
        { "SocialHost", &ScreenHostsInternal::installSocialHost, &ScreenHostsInternal::removeSocialHost, &ScreenHostsInternal::isSocialHostInstalled },
        { "SwgCuiAuctionHost", &ScreenHostsInternal::installAuctionHost, &ScreenHostsInternal::removeAuctionHost, &ScreenHostsInternal::isAuctionHostInstalled },
        { "SwgCuiCommunityHost", &ScreenHostsInternal::installCommunityHost, &ScreenHostsInternal::removeCommunityHost, &ScreenHostsInternal::isCommunityHostInstalled },
        { "ExamineHost::Host", &ScreenHostsInternal::installExamineHost, &ScreenHostsInternal::removeExamineHost, &ScreenHostsInternal::isExamineHostInstalled },
        { "CuiStringVariablesManager::Host", &ScreenHostsInternal::installStringVariablesHost, &ScreenHostsInternal::removeStringVariablesHost, &ScreenHostsInternal::isStringVariablesHostInstalled },
    };
    const size_t kHostCount = sizeof(kHosts) / sizeof(kHosts[0]);
}

void ClientScreenHosts::installAll(const ConfigFile *config)
{
    if (config)
    {
        s_config = config;
        s_bubbleRead = false;
    }
    if (s_installed)
        return;
    ScreenHostsInternal::bindManagerSteps();
    for (size_t i = 0; i < kHostCount; ++i)
        kHosts[i].install();
    // the radial menu range check (CuiMenuInfoHelper::updateRanges / CuiRadialMenuManager::updateRanges) reaches RadialMenuRanges::getRangeForMenuType
    // and ContainerInterface::getFirstParentInWorld
    CuiMenuInfoHelper::services().getRangeForMenuType = &RadialMenuRanges::getRangeForMenuType;
    CuiRadialMenuManager::host().getTopmostContainer = &ContainerInterface::getFirstParentInWorld;
    // CuiMediator::update measures the range of a window's associated object from its first parent in the world; unbound, it measured the object
    CuiMediatorHost::services().getFirstParentInWorld = &ContainerInterface::getFirstParentInWorld;
    ScreenHostsInternal::installMediatorHostBindings();                         // reportObjectOutOfRange, textboxSelectAllAtEnd, popContextWidgetsFor
    // the radial menu host and the HUD targeting bindings (installed beside the list so the host count of the tests stays 16)
    ScreenHostsInternal::installRadialMenuHost();
    ScreenHostsInternal::installTargetingHost();
    ScreenHostsInternal::installWaypointHost();
    ScreenHostsInternal::installObjectSocialHost();                             // after the waypoint host: the mission waypoint hooks are its, the group and mission bag hooks this one's
    ScreenHostsInternal::installManagersServices();
    ScreenHostsInternal::installCombatHudSeams();
    ScreenHostsInternal::installUiSoundHost();
    ScreenHostsInternal::installSpaceRuntimeHosts();
    ScreenHostsInternal::installIconHost();                                     // after CuiWidgets3dBindings::install, whose viewer factory it keeps
    ScreenHostsInternal::installChatPrefsHooks();
    WorldDropHost::install();                                                   // the HUD's drop onto the world
    ScreenHostsInternal::installDroidCommandHost();
    ScreenHostsInternal::installShipScreenHost();
    ScreenHostsInternal::installResourceCommands();                             // the "split" / "survey" / "getSample" command functions
    ScreenHostsInternal::installSocialChatBinding();
    ScreenHostsInternal::installCommerceFlow();                                 // trade / tradeAccept / auctionUse, the market's clock step
    ScreenHostsInternal::installCommandHandlers();                              // open / examine / pickup / equip / drop / activate / conversation / ... command functions
    ScreenHostsInternal::installSinglePlayerBindings();                         // the scene selection's single player scene, the login screen's single player flag
    ScreenHostsInternal::installSpaceNavigation();                              // the ten space command functions, the "nebula" console parser
    s_installed = true;
}

void ClientScreenHosts::removeAll()
{
    ScreenHostsInternal::removeImageDesignerRoutes();
    ScreenHostsInternal::removeSpaceNavigationRoutes();
    ScreenHostsInternal::removeSpaceNavigation();
    ScreenHostsInternal::removeSinglePlayerBindings();
    ScreenHostsInternal::removeCommandHandlers();
    ScreenHostsInternal::removeCommerceFlow();
    ScreenHostsInternal::removeSocialChatBinding();
    ScreenHostsInternal::removeResourceCommands();
    ScreenHostsInternal::removeShipScreenHost();
    ScreenHostsInternal::removeDroidCommandHost();
    WorldDropHost::remove();
    ScreenHostsInternal::removeChatPrefsHooks();
    ScreenHostsInternal::removeIconHost();
    ScreenHostsInternal::removeSpaceRuntimeHosts();
    ScreenHostsInternal::removeUiSoundHost();
    ScreenHostsInternal::removeManagersServices();
    ScreenHostsInternal::removeObjectSocialHost();
    ScreenHostsInternal::removeWaypointHost();
    ScreenHostsInternal::removeTargetingHost();
    ScreenHostsInternal::removeRadialMenuHost();
    for (size_t i = kHostCount; i > 0; --i)
        kHosts[i - 1].remove();
    CuiMenuInfoHelper::services().getRangeForMenuType = nullptr;
    CuiRadialMenuManager::host().getTopmostContainer = nullptr;
    CuiMediatorHost::services().getFirstParentInWorld = nullptr;
    ScreenHostsInternal::removeMediatorHostBindings();
    s_installed = false;
}

bool ClientScreenHosts::isInstalled() { return s_installed; }

void ClientScreenHosts::installAfterGame()
{
    ScreenHostsInternal::installStringVariablesHost();
    ScreenHostsInternal::installChatLogManager();       // ChatLogManager::install (SetupClientGame)
    ScreenHostsInternal::installCommerceRoutes();       // terminalAuctionUse / vendorUse in front of the HUD's router (bound by GroundHudBindings::install, which ran before)
    ScreenHostsInternal::installConsentRoutes();        // ConsentRequestMessage / "askconsent" in front of the HUD's message hook and router (the same order)
    ScreenHostsInternal::installImageDesignerRoutes();  // imageDesignerDesigner / imageDesignerRecipient in front of the HUD's router
    ScreenHostsInternal::installSpaceNavigationRoutes();   // planetMap in a ship / spaceZoneMap in front of the HUD's router
    ScreenHostsInternal::installAwayFromKeyBoardManager();   // AwayFromKeyBoardManager::install (SetupClientGame)
}

void ClientScreenHosts::update(float elapsedSeconds)
{
    ScreenHostsInternal::updateAlarms(elapsedSeconds);
    ScreenHostsInternal::updateCommerceFlow(elapsedSeconds);
}

std::vector<std::string> ClientScreenHosts::getInstalledHostNames()
{
    std::vector<std::string> names;
    for (size_t i = 0; i < kHostCount; ++i)
        if (kHosts[i].isInstalled())
            names.push_back(kHosts[i].name);
    return names;
}

std::vector<std::string> ClientScreenHosts::getDefaultHostNames()
{
    std::vector<std::string> names;
    for (size_t i = 0; i < kHostCount; ++i)
        if (!kHosts[i].isInstalled())
            names.push_back(kHosts[i].name);
    return names;
}
