// ScreenHostsInternal.h -- the per-screen production hosts of the client application.  Each install function binds one default
// host of the screen libraries to the reconstructed managers and Game; ClientScreenHosts::installAll runs them all.  Nothing in here answers on its own: every override
// forwards to the reconstructed class named next to it, and a seam whose original is not reconstructed keeps the library default (which logs UNIMPLEMENTED once).
#ifndef SWG_CLIENT_CUIGAME_HOSTS_SCREENHOSTSINTERNAL_H
#define SWG_CLIENT_CUIGAME_HOSTS_SCREENHOSTSINTERNAL_H

#include "NetworkId.h"
#include "Unicode.h"
#include "Vector.h"

#include <cstddef>
#include <string>

class ClientObject;
class ConfigFile;
class Object;
class PlayerObject;
class UICursor;
struct ChatAvatarId;
namespace MessageDispatch { class MessageBase; }

namespace ScreenHostsInternal
{
    const ConfigFile *getConfig();             // the client configuration handed to ClientScreenHosts::installAll (null before)
    void setConfig(const ConfigFile *config);  // test support: what installAll does with its argument, without installing the hosts

    // [ClientGame] profanityFiltered (default true, ConfigClientGame::install -> Game read by Game::isProfanityFiltered)
    // forwards to Game::isProfanityFiltered / setProfanityFiltered (one flag for every host)
    bool isProfanityFiltered();
    void setProfanityFiltered(bool filtered);                     // Game

    // the [ClientUserInterface] chat bubble keys (ConfigClientUserInterface::install)
    struct ChatBubbleConfig
    {
        bool minimized;            // chatBubblesMinimized  false
        bool enabled;              // chatBubblesEnabled  true
        bool emotesEnabled;        // chatBubbleEmotesEnabled  true
        float durationScale;       // chatBubbleDurationScale  0.25
        float durationMin;         // chatBubbleDurationMin  2.0
        float durationMax;         // chatBubbleDurationMax  10.0
        float fontSize;            // chatBubbleFontSize  1.0
        float rangeFactor;         // chatBubbleRangeFactor  1.0
        int maxStackHeight;        // chatBubblesMaxStackHeight  6
    };
    const ChatBubbleConfig &getChatBubbleConfig();

    void installInventoryHost();    void removeInventoryHost();    bool isInventoryHostInstalled();
    void installChatHost();         void removeChatHost();         bool isChatHostInstalled();
    void installOverlayHost();      void removeOverlayHost();      bool isOverlayHostInstalled();
    void installAlarmHost();        void removeAlarmHost();        bool isAlarmHostInstalled();
    void installTradeHost();        void removeTradeHost();        bool isTradeHostInstalled();
    void installCraftManagerHost(); void removeCraftManagerHost(); bool isCraftManagerHostInstalled();
    void installCraftingHosts();    void removeCraftingHosts();    bool isCraftingHostsInstalled();
    void installMissionHost();      void removeMissionHost();      bool isMissionHostInstalled();
    void installCharacterHost();    void removeCharacterHost();    bool isCharacterHostInstalled();
    void installDialogsHost();      void removeDialogsHost();      bool isDialogsHostInstalled();
    void installDatapadHost();      void removeDatapadHost();      bool isDatapadHostInstalled();
    void installSocialHost();       void removeSocialHost();       bool isSocialHostInstalled();
    void installAuctionHost();      void removeAuctionHost();      bool isAuctionHostInstalled();
    void installCommunityHost();    void removeCommunityHost();    bool isCommunityHostInstalled();
    void installStringVariablesHost(); void removeStringVariablesHost(); bool isStringVariablesHostInstalled();
    // DroidCommandScreenHost.cpp: the production SwgCuiDroidCommandHost (the droid programming message); installed by installAll beside the host list (the host count stays 16)
    void installDroidCommandHost(); void removeDroidCommandHost(); bool isDroidCommandHostInstalled();
    // ShipScreenHost.cpp: the production SwgCuiShipManagementHost (the [ClientGame] validateShipParkingLocation key), the ship parking answer of the server (controller message 0x41D)
    // as SwgCuiShipChoose::ShipParkingDataReceived and Game::getPlayerPath for the profile file of ShipWeaponGroupManager; installed by installAll beside the host list (the host count stays 16)
    void installShipScreenHost(); void removeShipScreenHost(); bool isShipScreenHostInstalled();
    // ResourceCommandBindings.cpp: the command table functions of the resource flow that CommandCppFuncs keeps as forwarders -- "split"
    // (CuiInventoryManager::splitContainer), "survey" and "getSample" (CuiActionManager::performAction of the action of the same
    // name); installed by installAll beside the host list (the host count stays 16)
    void installResourceCommands(); void removeResourceCommands(); bool isResourceCommandsInstalled();
    // CommandHandlerBindings.cpp, CommandHandlers*.cpp, GroupInviteManager.cpp: the remaining client command functions of CommandCppFuncs (open, openNewWindow, examine,
    // pickup, equip, unequip, drop, destroyObject, activate, deactivate, conversationStart / Stop, itemMail, join, decline, addMapLocation, getMapLocations, consider, language,
    // the friend and ignore commands, notepad, questJournal, sysgroup, emptyMail, mailSave, chatterSpeech and the CSR / debug commands), bound under their original addresses, and
    // GroupManager's group invitation handler; installed by installAll beside the host list (the host count stays 16)
    void installCommandHandlers();  void removeCommandHandlers();  bool isCommandHandlersInstalled();
    // CommerceFlowBindings.cpp: the links of the commerce flows -- the client command functions trade / tradeAccept / auctionUse (CommandCppFuncs
    // the CuiManagerManager update step of AuctionManagerClient, the item type list request of the world entry (GroundScene) and
    // after the HUD bound its router (installAfterGame), the HUD action routes terminalAuctionUse / vendorUse of SwgCuiHudAction::performAction.  Installed by installAll
    // beside the host list (the host count the tests check stays 16).
    void installCommerceFlow();     void removeCommerceFlow();     bool isCommerceFlowInstalled();
    void installCommerceRoutes();                                  bool isCommerceRoutesInstalled();     // wraps SwgCuiToolbarHost::Services::routeAction; binds ClientWorld's executeClientCommands
    bool isClientCommandExecutionBound();
    bool routeCommerceAction(const std::string &id, const Unicode::String &params);                        // the two routes alone (test support): true when the id is one of them
    void updateCommerceFlow(float elapsedSeconds);                                                         // once per frame (ClientScreenHosts::update)
    void onCommerceWorldEntry();                                                                           // the first frame a ground scene is no longer loading: requestItemTypeList
    // the world entry poll of updateCommerceFlow: `groundScene` is the current GroundScene (null for none / another scene type); true once per scene, on the first poll that
    // sees it no longer loading (the original's per scene +0xa4 flag); a new scene or a loading one starts over
    bool stepCommerceWorldEntry(const void *groundScene, bool sceneLoading);
    // auctionUse: the HUD action the object's game object type asks for ("terminalAuctionUse" for 0x4002, "vendorUse" for 7 and for a tangible with the vendor condition)
    // null for anything else
    const char *getAuctionUseAction(int gameObjectType, bool isTangible, bool vendorCondition);
    // ConsentBindings.cpp: after the HUD bound its router and message hook (installAfterGame) the server's ConsentRequestMessage (SwgCuiHudWindowManager ->
    // CuiConsentManager::showConsentWindow) and the HUD action "askconsent" (-> CuiConsentManager::askLocalConsent) reach the consent windows
    void installConsentRoutes();    void removeConsentRoutes();    bool isConsentRoutesInstalled();
    bool handleConsentRequestMessage(const MessageDispatch::MessageBase &message);                         // the message route alone (test support): true when it is a ConsentRequestMessage
    bool routeConsentAction(const std::string &id);                                                        // the action route alone (test support): true for "askconsent"
    // ImageDesignerRoutes.cpp: after the HUD bound its router (installAfterGame) the HUD actions "imageDesignerDesigner" / "imageDesignerRecipient" (SwgCuiHudAction)
    // that the server's ImageDesignStart message (controller message 0x23a, PlayerCreatureController::handleMessage) performs open the two image designer windows
    void installImageDesignerRoutes();    void removeImageDesignerRoutes();    bool isImageDesignerRoutesInstalled();
    bool routeImageDesignerAction(const std::string &id, const Unicode::String &params);                   // the action route alone (test support): true for the two ids
    // SpaceNavigationBindings.cpp, SpaceCommandHandlers.cpp: the ten space command functions of CommandCppFuncs (manageShipComponents, componentDetail, boosterToggle, throttle,
    // matchSpeed, waypointAutopilot, hyperspaceMap, zoneMap, openCloseWings, weaponGroupAssignment) bound under their original addresses, the "nebula" console parser below the default
    // command parser, and (after the HUD bound its router, installAfterGame) the zone map branches of SwgCuiHudAction::performAction ("planetMap" in a ship, "spaceZoneMap")
    void installSpaceNavigation();  void removeSpaceNavigation();  bool isSpaceNavigationInstalled();
    void installSpaceNavigationRoutes();  void removeSpaceNavigationRoutes();  bool isSpaceNavigationRoutesInstalled();
    // the CuiRadialMenuManager host (RadialMenuHost.cpp) and the HUD's object projection / action object bindings (HudTargeting.cpp)
    // test infrastructure: told of every ObjectMenuSelectMessage the radial menu sends (before GameNetwork::send, which is skipped without a GameNetwork)
    typedef void (*ObjectMenuSelectObserver)(const NetworkId &target, uint8_t selection);
    void setObjectMenuSelectObserver(ObjectMenuSelectObserver observer);
    void installRadialMenuHost();   void removeRadialMenuHost();   bool isRadialMenuHostInstalled();
    bool executeCommandForMenu(int type, const NetworkId &target, int param);        // Cui::MenuInfoTypes::executeCommandForMenu (RadialMenuHost.cpp)
    void installTargetingHost();    void removeTargetingHost();    bool isTargetingHostInstalled();

    void installExamineHost();      void removeExamineHost();      bool isExamineHostInstalled();
    // WaypointScreenHost.cpp: ClientWaypointObject / PlayerObject waypoint hooks, the poi manager's host, the mission waypoints, the planet map's poi list
    void installWaypointHost();     void removeWaypointHost();     bool isWaypointHostInstalled();
    // CombatHudSeams.cpp: the target bracket seams of SwgCuiAllTargets and the ground radar's waypoint list
    void installCombatHudSeams();
    // ObjectSocialHost.cpp: the six ObjectSocialExternals hooks the waypoint host leaves open -- the group member join / leave lines, the ship of the player, the mission bag
    // of the player, the container of a mission and the mission type icon.  Installed by installAll beside the host list (the host count stays 16).
    void installObjectSocialHost(); void removeObjectSocialHost(); bool isObjectSocialHostInstalled();
    // ManagersServices.cpp: CuiManagersHost::Services -- the empty mail confirmation, the datapad waypoint check of a mail attachment, the "group" recipient, the
    // confirm-destroy question and box.  Installed by installAll beside the host list.
    void installManagersServices(); void removeManagersServices(); bool isManagersServicesInstalled();
    // UiSoundHost.cpp: the CuiSoundManager::play seams of the other libraries (ShipObject's negative sound)
    void installUiSoundHost();      void removeUiSoundHost();      bool isUiSoundHostInstalled();
    // SpaceRuntimeHosts.cpp: CuiSystemMessageManager::sendFakeSystemMessage for the ship weapon code and the space controllers
    void installSpaceRuntimeHosts(); void removeSpaceRuntimeHosts(); bool isSpaceRuntimeHostsInstalled();
    // IconScreenHost.cpp: the production CuiIconHost of CuiIconManager (player creature, preferences, socials, combat commands, cursors, the
    // object / draft schematic tooltips, sprite test); the viewer factory stays the one of the host it replaces (CuiWidgets3dBindings)
    void installIconHost();         void removeIconHost();         bool isIconHostInstalled();
    // ChatPrefsHooks.cpp: the production ChatLogManager::Host (Game::getPlayerPath, the [ClientGame] enableChatLogging key, CuiUtils, TextIterator, the
    // system message colour, the chat line), the chat window's command line callouts (emoticons, chat room send, the result line, the socials parser),
    // the tangible objects' preference callbacks, the HUD's startChatReply text and trade request inspection line.  Installed by
    // installAll beside the host list (the host count the tests check stays 16); the ChatLogManager host is never removed (its exit chain flush needs it).
    void installChatLogHost();                                   // ChatLogManager::setHost when none is set
    void installChatLogManager();                                // ChatLogManager::install (after Game, ClientScreenHosts::installAfterGame)
    // AwayFromKeyBoardHost.cpp: the production AwayFromKeyBoardManager::Host, CuiIoWin's touch service and AwayFromKeyBoardManager::install (installAfterGame)
    void installAwayFromKeyBoardManager();
    // MediatorHostBindings.cpp: CuiMediatorHost::Services reportObjectOutOfRange, textboxSelectAllAtEnd, popContextWidgetsFor
    void installMediatorHostBindings();   void removeMediatorHostBindings();
    void installChatPrefsHooks();   void removeChatPrefsHooks();   bool isChatPrefsHooksInstalled();
    // SocialChatBinding.cpp: CuiSocialsManager::Messages::SocialReceived -> SwgCuiChatWindow::onSocialReceived of every chat window; installed by installAll beside the host list
    void installSocialChatBinding(); void removeSocialChatBinding(); bool isSocialChatBindingInstalled();
    // SinglePlayerBindings.cpp: SwgCuiLoginHost's startGroundScene (SwgCuiSceneSelection::loadScene -> GroundScene + Game::setScene) and its
    // single player flag (Game's); installed by installAll beside the host list, after the application bound the login host
    void installSinglePlayerBindings(); void removeSinglePlayerBindings(); bool isSinglePlayerBindingsInstalled();
    bool startSinglePlayerScene(const std::string &terrainFile, const std::string &avatarTemplate);   // the body of the startGroundScene hook (tests)
    size_t getTangibleReceiverCount();                            // the receivers attached to the interesting appearance callback (test support)
    // the "ui_trade" "requested_prose" system message with the object's localized name (the HUD's inspection line, SwgCuiHudWindowManager::update)
    void showTradeRequested(ClientObject &object);
    // the text of startChatReply: "/tell <last sender> " ("/tell  " without a last sender); the sender of another cluster is "<game>.<cluster>.<name>"
    Unicode::String buildReplyChatText(const ChatAvatarId &last, const std::string &clusterName);
    // Cui::MenuInfoTypes::findDefaultCursor: the cursor of the object's default radial action (null without one); the HUD and the icon viewers use it
    UICursor *findDefaultCursor(Object &object);

    // PlayerObject::requestBiography (the local player asks once per session, anybody else every time) / requestBadges: the commands go to the creature
    void requestBiography(const PlayerObject &player);
    void requestBadges(const PlayerObject &player);

    // plugs the reconstructed UI managers into CuiManagerManager::install / remove / update at their original addresses; the counts say how many steps were accepted / rejected
    void bindManagerSteps();
    int getBoundManagerStepCount();
    int getRejectedManagerStepCount();
    bool isManagerStepBound(int phase, unsigned int address);    // phase = CuiManagerManager::Phase; true when bindManagerSteps plugged `address` in

    void updateAlarms(float elapsedSeconds);                       // AlarmManager::alter (GroundScene::alter calls it in the original)

    // the network branch: the server command "requestWaypointAtPosition" for a waypoint at `position` of `planet` named `name`
    void requestWaypoint(const Unicode::String &name, const std::string &planet, const Vector &position);
}

#endif
