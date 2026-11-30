// SwgCuiCoreBindings.cpp -- see SwgCuiCoreBindings.h.
#include "SwgCuiCoreBindings.h"

#include "Audio.h"
#include "AwayFromKeyBoardManager.h"
#include "ChatLogManager.h"
#include "ClientCommandQueue.h"
#include "ClientRegionManager.h"
#include "ClientTextManager.h"
#include "CommunityManager.h"
#include "CuiChatRoomManager.h"
#include "CuiConsoleHelper.h"
#include "CuiIMEIndicator.h"
#include "CuiLoginManager.h"
#include "CuiManager.h"
#include "CuiManagersHost.h"
#include "CuiUtils.h"
#include "CustomerServiceManager.h"
#include "DraftSchematicManager.h"
#include "Game.h"
#include "GroundScene.h"
#include "InputScheme.h"
#include "LocalMachineOptionManager.h"
#include "MatchMakingManager.h"
#include "ResourceIconManager.h"
#include "ShipWeaponGroupManager.h"
#include "SwgCuiCoreHost.h"
#include "SwgCuiCreationSetup.h"
#include "SwgCuiHudFactory.h"
#include "SwgCuiHudServices.h"
#include "SwgCuiLoginHost.h"
#include "UIManager.h"
#include "UnicodeUtils.h"

void SwgCuiCoreBindings::install()
{
    SwgCuiCoreHost::Services &s = SwgCuiCoreHost::services();

    // ---- Game ---------------------------------------------------------------------------------------------------------------------------------------------
    s.isSpaceInterface = []() { return Game::isSpaceInterface(); };
    s.isSceneLoading = []() { return Game::isSceneLoading(); };
    s.isSameCharacterAsLast = []() { return Game::isSameCharacterAsLast(); };
    s.setDone = []() { Game::setDone(); };
    s.cleanupScene = []() { Game::cleanupScene(); };
    s.scheduleSceneCleanup = []() { Game::scheduleSceneCleanup(); };
    s.announceSceneChanged = []() { Game::announceSceneChanged(); };
    s.getHudSceneType = []() { return Game::getHudSceneType(); };
    s.isSpaceSceneId = [](const std::string &sceneId) { return Game::isSpaceSceneId(sceneId); };

    Game::hooks().disconnectFromCluster = []() { CuiLoginManager::disconnectFromCluster(); };    // the scene cleanup timer of Game::runGameLoopOnce

    // three manager updates of CuiManager::update:
    // CuiLoginManager::update (the cluster pings: answers are read, new pings go out every connectionServerPingPeriodMs),
    // CuiConsoleHelper::update (the paused commands of the chat window's console helper count down and run) and ClientRegionManager::update (every five seconds
    // the region the player stands in is checked, which announces entering and leaving a named region)
    CuiManager::setUpdateStep(0x89a4c0, [](float) { CuiLoginManager::update(); });
    CuiManager::setUpdateStep(0x916290, [](float elapsedSeconds) { CuiConsoleHelper::update(elapsedSeconds); });
    CuiManager::setUpdateStep(0x4ad440, [](float elapsedSeconds) { ClientRegionManager::update(elapsedSeconds); });

    // ---- the managers the scene change resets / starts ---------------------------------------------------------------------------------------------------
    // CuiChatRoomManager::reset: the entered rooms and the room tree are forgotten when the connection closes (SwgCuiManager::onConnectionClosed)
    s.resetChatRooms = []() { CuiChatRoomManager::reset(); };
    s.resetResourceIcons = []() { ResourceIconManager::reset(); };
    s.resetDraftSchematics = []() { DraftSchematicManager::reset(); };
    s.clearLastRegion = []() { ClientRegionManager::clearLastRegion(); };
    s.saveUserOptions = []() { CurrentUserOptionManager::save(); };
    s.setUserOptionsFileName = [](const std::string &fileName) { CurrentUserOptionManager::setFileName(fileName.c_str()); };
    s.customerServiceGameStart = []() { CustomerServiceManager::gameStart(); };
    s.communityGameStart = []() {                                                           // aborts without its Host
        if (CommunityManager::getHost())
            CommunityManager::gameStart();
        else
            SwgCuiCoreHost::reportUnimplemented("SwgCuiCoreBindings: CommunityManager::gameStart needs CommunityManager::setHost");
    };
    s.chatLogGameStart = []() {                                                             // needs its Host
        if (ChatLogManager::hasHost())
            ChatLogManager::gameStart();
        else
            SwgCuiCoreHost::reportUnimplemented("SwgCuiCoreBindings: ChatLogManager::gameStart needs ChatLogManager::setHost");
    };
    s.resetShipWeaponGroups = []() { ShipWeaponGroupManager::reset(); };
    s.resetAwayFromKeyboard = []() { AwayFromKeyBoardManager::resetAwayFromKeyBoard(); };
    s.loadClientText = []() { ClientTextManager::loadUserSettings(); };
    s.loadMatchMakingSettings = []() { MatchMakingManager::loadUserSettings(); };
    s.alterAudio = [](float elapsedSeconds) { Audio::alter(elapsedSeconds, nullptr); };
    // SwgCuiAvatarCreationHelper::stopMusic starts with Audio::stopSound(id, fade) over the creation music's SoundId.  Nothing in the
    // original ever writes that static (its only references are construction, destruction and reads), so it is the default SoundId (id 0)
    // and the call stops nothing; SwgCuiManager adds the fade wait (waitFading) itself.
    s.stopSounds = []() { Audio::stopSound(SoundId(), 1.0f); };
    // SwgCuiManager::install / remove call SwgCuiAvatarCreationHelper::install / remove
    s.installAvatarCreationHelper = []() { SwgCuiCreationSetup::installHelper(); };
    s.removeAvatarCreationHelper = []() { SwgCuiCreationSetup::removeHelper(); };

    // ---- the player's input scheme ----------------------------------------------------------------------------------------------------------------
    // GroundScene (SwgCuiHudFactory::createHud): the scene's ground input map is fetched again with the profile of the player (InputScheme::fetchGroundInputMap
    // which reads Game::getPlayerPath through its hook)
    s.resetGroundInputScheme = []() {
        if (GroundScene *const scene = dynamic_cast<GroundScene *>(Game::getScene()))
            scene->resetGroundInputScheme();
    };
    if (!InputScheme::hooks().getPlayerPath)
        InputScheme::hooks().getPlayerPath = [](InputScheme::PlayerPath &path) -> bool {
            Unicode::String playerName;
            return Game::getPlayerPath(path.station, path.cluster, playerName, path.characterId);
        };

    // UIManager::SetCursorSet on the canvas "ui_rebel_final" with the texture of the interface
    // kind, "ui_rebel_final_space" in space else "ui_rebel_final"; the original asks Game itself, the callers pass it
    s.updateHudCursor = [](bool space) {
        UIManager::gUIManager().SetCursorSet("ui_rebel_final", space ? "ui_rebel_final_space" : "ui_rebel_final");
    };

    // CuiIMEManager: the first call names the IME indicator window of the interface kind, the second shows it
    s.setImeIndicator = [](const char *name, bool activate) {
        CuiIMEIndicator::setIndicator(name);
        CuiIMEIndicator::activate(activate);
    };

    // ---- text and commands --------------------------------------------------------------------------------------------------------------------------------
    s.printToChat = [](const std::string &text) { CuiManagersHost::get().printConsole(text); };
    s.enqueueCommand = [](const std::string &command, const NetworkId &target, const Unicode::String &params) {
        ClientCommandQueue::enqueueCommand(command, target, params);
    };
    s.formatCurrentDate = []() {
        Unicode::String date;
        CuiUtils::FormatDate(date, CuiUtils::GetSystemSeconds());
        return Unicode::wideToNarrow(date);
    };

    // ---- the neighbours' hooks about the same originals ----------------------------------------------------------------------------------------------------
    SwgCuiHudServices::Services &hud = SwgCuiHudServices::services();
    if (!hud.getSettingsPath)
        hud.getSettingsPath = []() { return SwgCuiHudFactory::getSettingsPath(); };
    SwgCuiLoginHost::Services &login = SwgCuiLoginHost::services();
    if (!login.getPlayerLoginInfo)
        login.getPlayerLoginInfo = [](std::string &account, std::string &cluster, int64_t &networkId) {
            Unicode::String playerName;
            NetworkId id;
            if (!Game::getPlayerPath(account, cluster, playerName, id))
                return false;
            networkId = id.getValue();
            return true;
        };
}

std::vector<std::string> SwgCuiCoreBindings::getUnboundHooks()
{
    const SwgCuiCoreHost::Services &s = SwgCuiCoreHost::services();
    std::vector<std::string> result;
#define SWG_UNBOUND(field) if (!s.field) result.push_back(#field)
    SWG_UNBOUND(isSpaceInterface); SWG_UNBOUND(isSceneLoading); SWG_UNBOUND(isSameCharacterAsLast); SWG_UNBOUND(setDone); SWG_UNBOUND(cleanupScene);
    SWG_UNBOUND(scheduleSceneCleanup); SWG_UNBOUND(announceSceneChanged); SWG_UNBOUND(getHudSceneType); SWG_UNBOUND(isSpaceSceneId);
    SWG_UNBOUND(resetInventoryState); SWG_UNBOUND(resetChatRooms); SWG_UNBOUND(resetResourceIcons); SWG_UNBOUND(resetDraftSchematics);
    SWG_UNBOUND(clearLastRegion); SWG_UNBOUND(saveUserOptions); SWG_UNBOUND(setUserOptionsFileName); SWG_UNBOUND(customerServiceGameStart);
    SWG_UNBOUND(communityGameStart); SWG_UNBOUND(chatLogGameStart); SWG_UNBOUND(resetShipWeaponGroups); SWG_UNBOUND(setActionManagerSceneType);
    SWG_UNBOUND(resetAwayFromKeyboard); SWG_UNBOUND(loadClientText); SWG_UNBOUND(loadMatchMakingSettings); SWG_UNBOUND(stopSounds); SWG_UNBOUND(alterAudio);
    SWG_UNBOUND(mfdStatusUpdate); SWG_UNBOUND(getSpecialLoadingTable); SWG_UNBOUND(installAvatarCreationHelper); SWG_UNBOUND(removeAvatarCreationHelper);
    SWG_UNBOUND(setCuiSettingsPrefix); SWG_UNBOUND(loadCuiSettings); SWG_UNBOUND(loadCuiPreferences); SWG_UNBOUND(setImeIndicator); SWG_UNBOUND(updateHudCursor);
    SWG_UNBOUND(printToChat); SWG_UNBOUND(enqueueCommand); SWG_UNBOUND(formatCurrentDate); SWG_UNBOUND(getGameInputMap);
    SWG_UNBOUND(getGameMessageQueue); SWG_UNBOUND(getInputMapKeyBinding);
#undef SWG_UNBOUND
    return result;
}
