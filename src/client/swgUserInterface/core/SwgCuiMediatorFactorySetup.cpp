// SwgCuiMediatorFactorySetup.cpp -- see SwgCuiMediatorFactorySetup.h.
#include "SwgCuiMediatorFactorySetup.h"

#include "CombatHudSetup.h"
#include "CraftingResultSetup.h"
#include "CraftingSetup.h"
#include "CommandHost.h"
#include "CommandSetup.h"
#include "CuiMessageQueueManager.h"
#include "CuiDialogsSetup.h"
#include "CuiMediatorFactory.h"
#include "ExamineSetup.h"
#include "InventorySetup.h"
#include "Log.h"
#include "SocialSetup.h"
#include "SpaceRadarGroupSetup.h"
#include "SwgCuiChatScreensSetup.h"
#include "SwgCuiAuctionSetup.h"
#include "SwgCuiAuctionTransactionsSetup.h"
#include "SwgCuiControlsMenu.h"
#include "SwgCuiCoreHost.h"
#include "SwgCuiCredits.h"
#include "SwgCuiCharacterSetup.h"
#include "SwgCuiCreationSetup.h"
#include "SwgCuiDatapadSetup.h"
#include "SwgCuiDroidCommandSetup.h"
#include "SwgCuiGameMenu.h"
#include "SwgCuiHudGround.h"
#include "SwgCuiImageDesignerSetup.h"
#include "SwgCuiLoginSetup.h"
#include "SwgCuiMiscSetup.h"
#include "SwgCuiMissionSetup.h"
#include "SwgCuiOptSetup.h"
#include "SwgCuiResourceSetup.h"
#include "SwgCuiServiceSetup.h"
#include "SwgCuiShipManagementSetup.h"
#include "SwgCuiSpaceHudSetup.h"
#include "SwgCuiSpaceNavigationSetup.h"
#include "SwgCuiStructureSetup.h"
#include "SwgCuiTradeSetup.h"
#include "SwgCuiTravelSetup.h"

#include <cstring>

namespace
{
    bool s_installed = false;
    std::vector<SwgCuiMediatorFactorySetup::Registrar> s_registrars;
    std::vector<std::string> s_reportedPending;

    // the seams of the command browser and controls menu screens that need this library (the message queue manager and the game's input map)
    void wireCommandScreens()
    {
        if (!CommandHost::services().findInputMapCommandText)
            CommandHost::services().findInputMapCommandText = [](const std::string &commandName, std::string &text) { return CuiMessageQueueManager::findInputMapCommandText(commandName, text, true); };
        if (!SwgCuiControlsHost::services().getGameInputMap)
            SwgCuiControlsHost::services().getGameInputMap = []() -> InputMap * { return SwgCuiCoreHost::services().getGameInputMap ? SwgCuiCoreHost::services().getGameInputMap() : nullptr; };
    }

    // one Constructor<T> exactly as builds it (an existing name keeps its constructor)
    template <typename T> void add(const char *name)
    {
        if (CuiMediatorFactory::findConstructor(name))
            return;
        const SwgCuiMediatorFactorySetup::Registration *const registration = SwgCuiMediatorFactorySetup::findRegistration(name);
        CuiMediatorFactory::addConstructor(name, new CuiMediatorFactory::Constructor<T>(registration->path, registration->duplicateOnly));
    }
}

const SwgCuiMediatorFactorySetup::Registration *SwgCuiMediatorFactorySetup::findRegistration(const char *name)
{
    for (size_t i = 0; i < getRegistrationCount(); ++i)
        if (std::strcmp(getRegistration(i).name, name) == 0)
            return &getRegistration(i);
    return nullptr;
}

void SwgCuiMediatorFactorySetup::install()
{
    // the screens of this library: "GameMenu" -> "/GameMenu" (Constructor<SwgCuiGameMenu>, vtable) and "HudGround" -> "/GroundHUD"
    add<SwgCuiGameMenu>("GameMenu");
    add<SwgCuiCredits>("Credits");                              // Constructor<SwgCuiCredits> (the game menu's credits button)
    add<SwgCuiHudGround>("HudGround");
    SwgCuiSpaceHudSetup::installMediators();                    // WS_ShipTargetInfo, WS_ShipSelfInfo, HudSpace -> "/HudSpace"

    // the screens of the other libraries: each library makes its own addConstructor calls
    CuiDialogsSetup::installMediators();                        // Backdrop, ColorPicker, Keypad, HueObject, Transfer, Transition, InputBox, SetName, Notepad
    SwgCuiCharacterSetup::installMediators();                   // DeleteSkillConfirmation, WS_ExpMonitorBox, WS_Skills2
    CombatHudSetup::registerMediators();                        // WS_NetStatus
    SwgCuiDatapadSetup::registerMediators();                    // Locations, WS_DataStorage, WS_WaypointMonitorBox, WS_PlanetMap, WS_QuestJournal
    ExamineSetup::registerMediators();                          // WS_Examine
    InventorySetup::registerMediators();                        // Inventory
    SwgCuiCreationSetup::installMediators();                    // WS_BiographyEdit, AvatarCreation, AvatarCustomize, AvatarLocation2, AvatarSetupProf, AvatarSummary
    SwgCuiLoginSetup::installMediators();                       // LoginScreen, ClusterSelection, AvatarSelection, SceneSelection, ServerDisconnected, Splash, LoadingGround
    SwgCuiMissionSetup::installMediators();                     // MissionBrowser, MissionDetails
    SwgCuiTravelSetup::installMediators();                      // PopupHelp, WS_TicketPurchase
    SocialSetup::installMediators();                            // WS_PersistentMessageBrowser, WS_PersistentMessageComposer
    // The next four reach the game through their hosts (SwgCuiTradeHost, CraftingHost, CraftResultHost, SwgCuiOptExternals); a default host that is
    // left in place logs UNIMPLEMENTED for what it cannot do.
    SwgCuiTradeSetup::installMediators();                       // WS_Trade, ResourceSplitter
    CraftingSetup::registerMediators();                         // WS_CraftAssembly, WS_CraftDraft
    CraftingResultSetup::registerMediators();                   // WS_CraftCustomize, WS_CraftExperiment, WS_CraftOption, WS_CraftSummary
    SwgCuiOptSetup::installMediators();                         // WS_Opt
    SwgCuiAuctionSetup::registerMediators();                    // WS_AuctionList
    SwgCuiAuctionTransactionsSetup::registerMediators();        // WS_AuctionBid, WS_AuctionBuy, WS_AuctionDetails, WS_AuctionSell, WS_Vendor, WS_VendorSetPrice
    SwgCuiStructureSetup::installMediators();                   // StructurePlacement + the EnterStructurePlacementMode / PermissionListCreate follow-ups
    CommandSetup::installMediators();                           // WS_CommandBrowser, WS_ControlsMenu (+ the InputScheme hooks the controls menu relies on)
    SwgCuiImageDesignerSetup::installMediators();               // WS_ImageDesignerDesigner, WS_ImageDesignerRecipient
    SwgCuiServiceSetup::installMediators();                     // WS_Holocron, WS_TicketListAddComment, WS_HarassmentReport
    SwgCuiChatScreensSetup::installMediators();                 // WS_ChatRooms (also the /chatRoom and /ui sub parsers and the hosts of the chat screens)
    SwgCuiResourceSetup::installMediators();                    // WS_ResourceExtraction_SetResource, _Quantity, _Hopper, WS_ResourceExtraction (+ the survey HUD hooks, the "harvester" action)
    SwgCuiMiscSetup::installMediators();                        // News, WS_IMEIndicator
    SwgCuiDroidCommandSetup::installMediators();                // WS_DroidCommand (+ the "droidCommand" window action of the HUD)
    SwgCuiShipManagementSetup::installMediators();              // WS_ShipComponentDetail, WS_WeaponGroupAssignment, WS_ShipComponentManagement, WS_ShipChoose, WS_ShipView (+ the shipChoose / shipView window actions, the manageShipComponents route and the ship parsers)
    SwgCuiSpaceNavigationSetup::installMediators();             // WS_HyperspaceMap, WS_SpaceZoneMap
    SpaceRadarGroupSetup::installMediators();                   // WS_SpaceGroupLaunch, WS_SpaceAssignPlayerFormation, WS_SpaceConversation (+ the launch invitation controller messages 0x437 / 0x439)
    wireCommandScreens();

    for (size_t i = 0; i < s_registrars.size(); ++i)
        s_registrars[i]();

    const std::vector<std::string> pending = getPendingNames();
    for (size_t i = 0; i < pending.size(); ++i)
    {
        bool reported = false;
        for (size_t j = 0; j < s_reportedPending.size(); ++j)
            reported = reported || s_reportedPending[j] == pending[i];
        if (reported)
            continue;
        s_reportedPending.push_back(pending[i]);
        Log::write("UNIMPLEMENTED: SwgCuiMediatorFactorySetup::install: the screen of the registration \"%s\" (%s -> %s) is not reconstructed yet; the factory has no constructor for it",
                   pending[i].c_str(), findRegistration(pending[i].c_str())->mediatorClass, findRegistration(pending[i].c_str())->path);
    }
    s_installed = true;
}

void SwgCuiMediatorFactorySetup::remove() { s_installed = false; }
bool SwgCuiMediatorFactorySetup::isInstalled() { return s_installed; }

void SwgCuiMediatorFactorySetup::addPackageRegistrar(Registrar registrar)
{
    for (size_t i = 0; i < s_registrars.size(); ++i)
        if (s_registrars[i] == registrar)
            return;
    s_registrars.push_back(registrar);
}

void SwgCuiMediatorFactorySetup::clearPackageRegistrars()
{
    s_registrars.clear();
    s_reportedPending.clear();
}

std::vector<std::string> SwgCuiMediatorFactorySetup::getPendingNames()
{
    std::vector<std::string> result;
    for (size_t i = 0; i < getRegistrationCount(); ++i)
        if (!CuiMediatorFactory::findConstructor(getRegistration(i).name))
            result.push_back(getRegistration(i).name);
    return result;
}
